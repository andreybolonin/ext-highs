#ifdef HAVE_CONFIG_H
#include "config.h"
#endif
#include "php.h"
#include "ext/standard/info.h"
#include "php_highs.h"
#include <math.h>

#if PHP_VERSION_ID < 80400
#error PHP 8.4 or newer is required
#endif

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_highs_allocate, 0, 3, IS_ARRAY, 0)
    ZEND_ARG_TYPE_INFO(0, values, IS_ARRAY, 0)
    ZEND_ARG_TYPE_INFO(0, rows, IS_ARRAY, 0)
    ZEND_ARG_TYPE_INFO(0, capacities, IS_ARRAY, 0)
    ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, timeLimit, IS_DOUBLE, 0, "1.0")
    ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, warmStart, IS_ARRAY, 1, "null")
    ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, fixed, IS_ARRAY, 0, "[]")
    ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, mipRelGap, IS_DOUBLE, 0, "0.0")
    ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, metrics, _IS_BOOL, 0, "false")
ZEND_END_ARG_INFO()

/* Keep each row and the objective exactly representable in a double. */
static bool quantity(zval *v, int64_t *sum)
{
    ZVAL_DEREF(v);
    if (Z_TYPE_P(v) != IS_LONG || Z_LVAL_P(v) < 0 ||
        Z_LVAL_P(v) > INT64_C(9007199254740991) - *sum) {
        return false;
    }
    *sum += Z_LVAL_P(v);
    return true;
}

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_highs_solve, 0, 3, IS_ARRAY, 0)
    ZEND_ARG_TYPE_INFO(0, objective, IS_ARRAY, 0)
    ZEND_ARG_TYPE_INFO(0, variables, IS_ARRAY, 0)
    ZEND_ARG_TYPE_INFO(0, constraints, IS_ARRAY, 0)
    ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, sense, IS_STRING, 0, "\"max\"")
    ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, timeLimit, IS_DOUBLE, 0, "1.0")
    ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, warmStart, IS_ARRAY, 1, "null")
    ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, mipRelGap, IS_DOUBLE, 0, "0.0")
    ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, metrics, _IS_BOOL, 0, "false")
    ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, diagnostics, _IS_BOOL, 0, "false")
ZEND_END_ARG_INFO()

void php_highs_destroy(void *h)
{
    if (!h) return;
    Highs_destroy(h);
    /* Release the scheduler before PHP unloads the library. */
#ifdef HAVE_HIGHS_THREAD_SCHEDULER
    Highs_resetThreadScheduler(1);
#else
    Highs_resetGlobalScheduler(1);
#endif
}

void *php_highs_create(double seconds, double gap)
{
    void *h = Highs_create();
    if (h && (Highs_setBoolOptionValue(h, "output_flag", 0) ||
              Highs_setIntOptionValue(h, "threads", 1) ||
              Highs_setDoubleOptionValue(h, "time_limit", seconds) ||
              Highs_setDoubleOptionValue(h, "mip_rel_gap", gap) ||
              Highs_setDoubleOptionValue(h, "mip_abs_gap", 0))) {
        php_highs_destroy(h);
        return NULL;
    }
    return h;
}

void php_highs_metrics(zval *result, void *h, HighsInt status, HighsInt sense,
                       bool mip, bool feasible, double objective, bool fallback)
{
    zval info;
    array_init(&info);
    add_assoc_double(&info, "runTime", Highs_getRunTime(h));
    add_assoc_bool(&info, "usedFallback", fallback);
    int64_t nodes;
    if (mip && Highs_getInt64InfoValue(h, "mip_node_count", &nodes) == kHighsStatusOk &&
        nodes >= 0 && nodes <= ZEND_LONG_MAX) {
        add_assoc_long(&info, "nodeCount", (zend_long) nodes);
    } else {
        add_assoc_null(&info, "nodeCount");
    }
    double bound = 0;
    bool valid = mip && (status == kHighsModelStatusOptimal || status == kHighsModelStatusTimeLimit) &&
                 Highs_getDoubleInfoValue(h, "mip_dual_bound", &bound) == kHighsStatusOk &&
                 isfinite(bound) && (bound != 0 || status == kHighsModelStatusOptimal) &&
                 (!feasible || (sense == kHighsObjSenseMaximize ? bound >= objective : bound <= objective));
    if (valid) {
        add_assoc_double(&info, "bestBound", bound);
    } else {
        add_assoc_null(&info, "bestBound");
    }
    double gap = objective != 0 ? fabs(bound - objective) / fabs(objective) : 0;
    if (feasible && valid && isfinite(gap) && (objective != 0 || bound == 0)) {
        add_assoc_double(&info, "mipGap", gap);
    } else {
        add_assoc_null(&info, "mipGap");
    }
    add_assoc_zval(result, "metrics", &info);
}

PHP_FUNCTION(highs_allocate)
{
    HashTable *values, *rows, *caps;
    HashTable *warm = NULL, *fixed = NULL;
    double seconds = 1.0, gap = 0.0;
    bool metrics = false;
    ZEND_PARSE_PARAMETERS_START(3, 8)
        Z_PARAM_ARRAY_HT(values)
        Z_PARAM_ARRAY_HT(rows)
        Z_PARAM_ARRAY_HT(caps)
        Z_PARAM_OPTIONAL
        Z_PARAM_DOUBLE(seconds)
        Z_PARAM_ARRAY_HT_OR_NULL(warm)
        Z_PARAM_ARRAY_HT(fixed)
        Z_PARAM_DOUBLE(gap)
        Z_PARAM_BOOL(metrics)
    ZEND_PARSE_PARAMETERS_END();

    uint32_t n = zend_hash_num_elements(values), m = zend_hash_num_elements(rows);
    if (!n || !m || n >= INT_MAX || m >= INT_MAX || zend_hash_num_elements(caps) != m ||
        !zend_array_is_list(values) || !zend_array_is_list(rows) || !zend_array_is_list(caps)) {
        zend_value_error("Expected non-empty lists with one capacity per resource row");
        RETURN_THROWS();
    }
    if (!isfinite(seconds) || seconds <= 0) {
        zend_argument_value_error(4, "must be finite and positive");
        RETURN_THROWS();
    }

    if (warm && !zend_array_is_list(warm)) {
        zend_argument_value_error(5, "must be a list of selected order indices");
        RETURN_THROWS();
    }
    if (!isfinite(gap) || gap < 0 || gap > 1) {
        zend_argument_value_error(7, "must be a finite fraction between 0 and 1");
        RETURN_THROWS();
    }

    zval *v, *row;
    zend_ulong col;
    zend_string *key;
    int64_t sum = 0, nnz = 0;
    ZEND_HASH_FOREACH_VAL(values, v) {
        if (!quantity(v, &sum)) {
            zend_argument_value_error(1, "must contain non-negative integers totalling at most 2^53 - 1");
            RETURN_THROWS();
        }
    } ZEND_HASH_FOREACH_END();
    ZEND_HASH_FOREACH_VAL(caps, v) {
        sum = 0;
        if (!quantity(v, &sum)) {
            zend_argument_value_error(3, "must contain integers between 0 and 2^53 - 1");
            RETURN_THROWS();
        }
    } ZEND_HASH_FOREACH_END();
    ZEND_HASH_FOREACH_VAL(rows, row) {
        ZVAL_DEREF(row);
        if (Z_TYPE_P(row) != IS_ARRAY) {
            zend_argument_value_error(2, "must contain arrays");
            RETURN_THROWS();
        }
        sum = 0;
        ZEND_HASH_FOREACH_KEY_VAL(Z_ARRVAL_P(row), col, key, v) {
            if (key || col >= n || !quantity(v, &sum)) {
                zend_argument_value_error(2, "contains an invalid column, quantity or row sum");
                RETURN_THROWS();
            }
            ZVAL_DEREF(v);
            if (Z_LVAL_P(v) && ++nnz >= INT_MAX) {
                zend_value_error("Too many coefficients");
                RETURN_THROWS();
            }
        } ZEND_HASH_FOREACH_END();
    } ZEND_HASH_FOREACH_END();

    double *cost = safe_emalloc(n, sizeof(double), 0);
    double *lower = ecalloc(n, sizeof(double));
    double *upper = safe_emalloc(n, sizeof(double), 0);
    double *solution = ecalloc(n, sizeof(double));
    double *limits = safe_emalloc(m, sizeof(double), 0);
    double *zero = ecalloc(m, sizeof(double));
    double *coef = safe_emalloc(nnz + 1, sizeof(double), 0);
    HighsInt *index = safe_emalloc(nnz + 1, sizeof(HighsInt), 0);
    HighsInt *start = safe_emalloc(m + 1, sizeof(HighsInt), 0);
    HighsInt *types = safe_emalloc(n, sizeof(HighsInt), 0);
    HighsInt i = 0, k = 0;
    ZEND_HASH_FOREACH_VAL(values, v) {
        ZVAL_DEREF(v);
        cost[i] = (double) Z_LVAL_P(v);
        upper[i] = 1;
        types[i++] = kHighsVarTypeInteger;
    } ZEND_HASH_FOREACH_END();
    i = 0;
    ZEND_HASH_FOREACH_VAL(caps, v) {
        ZVAL_DEREF(v);
        limits[i++] = (double) Z_LVAL_P(v);
    } ZEND_HASH_FOREACH_END();
    i = 0;
    ZEND_HASH_FOREACH_VAL(rows, row) {
        ZVAL_DEREF(row);
        start[i++] = k;
        ZEND_HASH_FOREACH_NUM_KEY_VAL(Z_ARRVAL_P(row), col, v) {
            ZVAL_DEREF(v);
            if (Z_LVAL_P(v)) {
                index[k] = (HighsInt) col;
                coef[k++] = (double) Z_LVAL_P(v);
            }
        } ZEND_HASH_FOREACH_END();
    } ZEND_HASH_FOREACH_END();
    start[m] = k;

    void *h = NULL;
    double *seed = warm ? ecalloc(n, sizeof(double)) : NULL;
    double seed_value = 0;
    if (warm) {
        ZEND_HASH_FOREACH_VAL(warm, v) {
            ZVAL_DEREF(v);
            if (Z_TYPE_P(v) != IS_LONG || (zend_ulong) Z_LVAL_P(v) >= n || seed[Z_LVAL_P(v)]) {
                zend_argument_value_error(5, "must contain distinct valid order indices");
                goto cleanup;
            }
            seed[Z_LVAL_P(v)] = 1;
            seed_value += cost[Z_LVAL_P(v)];
        } ZEND_HASH_FOREACH_END();
    }
    if (fixed) {
        ZEND_HASH_FOREACH_KEY_VAL(fixed, col, key, v) {
            ZVAL_DEREF(v);
            if (key || col >= n || Z_TYPE_P(v) != IS_LONG || (Z_LVAL_P(v) != 0 && Z_LVAL_P(v) != 1)) {
                zend_argument_value_error(6, "must map valid order indices to integer 0 or 1");
                goto cleanup;
            }
            lower[col] = upper[col] = (double) Z_LVAL_P(v);
            if (seed && seed[col] != lower[col]) {
                zend_argument_value_error(5, "must respect every fixed decision");
                goto cleanup;
            }
        } ZEND_HASH_FOREACH_END();
    }
    /* A complete start includes all forced orders. Otherwise the lower bounds
       alone must fit, since all resource coefficients are non-negative. */
    if (seed || fixed) {
        const double *initial = seed ? seed : lower;
        for (i = 0; i < m; ++i) {
            double used = 0;
            for (k = start[i]; k < start[i + 1]; ++k) {
                if (initial[index[k]]) used += coef[k];
            }
            if (used > limits[i]) {
                zend_argument_value_error(seed ? 5 : 6, "exceeds capacity of resource %d", (int) i);
                goto cleanup;
            }
        }
    }

    h = php_highs_create(seconds, gap);
    HighsInt primal = 0;
    if (!h ||
        Highs_passMip(h, n, m, k, kHighsMatrixFormatRowwise, kHighsObjSenseMaximize,
            0, cost, lower, upper, zero, limits, start, index, coef, types) ||
        (seed && Highs_setSolution(h, seed, NULL, NULL, NULL) != kHighsStatusOk) ||
        Highs_run(h) == kHighsStatusError) {
        zend_throw_error(NULL, "HiGHS could not solve this model");
        goto cleanup;
    }
    HighsInt status = Highs_getModelStatus(h);
    if ((status != kHighsModelStatusOptimal && status != kHighsModelStatusTimeLimit) ||
        Highs_getIntInfoValue(h, "primal_solution_status", &primal)) {
        zend_throw_error(NULL, "Unexpected HiGHS status %d", (int) status);
        goto cleanup;
    }
    bool feasible = primal == kHighsSolutionStatusFeasible;
    if ((!feasible && status == kHighsModelStatusOptimal) ||
        (feasible && Highs_getSolution(h, solution, NULL, NULL, NULL))) {
        zend_throw_error(NULL, "Unable to retrieve a feasible solution");
        goto cleanup;
    }
    double objective = 0;
    for (i = 0; i < n; ++i) {
        if (!isfinite(solution[i]) || (fabs(solution[i]) > 1e-6 && fabs(solution[i] - 1) > 1e-6)) {
            zend_throw_error(NULL, "Expected a binary solution");
            goto cleanup;
        }
        if (feasible && lower[i] == upper[i] && (solution[i] > 0.5) != (lower[i] == 1)) {
            zend_throw_error(NULL, "Solution violates a fixed decision");
            goto cleanup;
        }
        if (solution[i] > 0.5) objective += cost[i];
    }
    for (i = 0; i < m; ++i) {
        double used = 0;
        for (k = start[i]; k < start[i + 1]; ++k) {
            if (solution[index[k]] > 0.5) used += coef[k];
        }
        if (used > limits[i]) {
            zend_throw_error(NULL, "Solution exceeds resource capacity");
            goto cleanup;
        }
    }
    /* Preserve a verified start even if the time budget expired in presolve. */
    bool fallback = seed && (!feasible || objective < seed_value);
    if (fallback) {
        if (status == kHighsModelStatusOptimal && gap == 0) {
            zend_throw_error(NULL, "Optimal result worse than supplied start");
            goto cleanup;
        }
        memcpy(solution, seed, n * sizeof(double));
        objective = seed_value;
        feasible = true;
    }
    array_init(return_value);
    add_assoc_string(return_value, "status", status == kHighsModelStatusOptimal ? "optimal" : "time_limit");
    add_assoc_bool(return_value, "hasSolution", feasible);
    add_assoc_double(return_value, "objective", objective);
    zval selected;
    array_init(&selected);
    for (i = 0; i < n; ++i) {
        if (solution[i] > 0.5) add_next_index_long(&selected, i);
    }
    add_assoc_zval(return_value, "selected", &selected);
    if (metrics) {
        php_highs_metrics(return_value, h, status, kHighsObjSenseMaximize, true, feasible, objective, fallback);
    }

cleanup:
    php_highs_destroy(h);
    if (seed) efree(seed);
    efree(cost);
    efree(lower);
    efree(upper);
    efree(solution);
    efree(limits);
    efree(zero);
    efree(coef);
    efree(index);
    efree(start);
    efree(types);
}

PHP_MINIT_FUNCTION(highs)
{
    php_highs_register_model();
    return SUCCESS;
}

PHP_MINFO_FUNCTION(highs)
{
    php_info_print_table_start();
    php_info_print_table_row(2, "HiGHS library", Highs_version());
    php_info_print_table_end();
}

static const zend_function_entry highs_functions[] = {
    PHP_FE(highs_allocate, arginfo_highs_allocate)
    PHP_FE(highs_solve, arginfo_highs_solve)
    PHP_FE_END
};

zend_module_entry highs_module_entry = {
    STANDARD_MODULE_HEADER, "highs", highs_functions,
    PHP_MINIT(highs), NULL, NULL, NULL, PHP_MINFO(highs), "0.5.0", STANDARD_MODULE_PROPERTIES
};

#ifdef COMPILE_DL_HIGHS
#ifdef ZTS
ZEND_TSRMLS_CACHE_DEFINE()
#endif
ZEND_GET_MODULE(highs)
#endif
