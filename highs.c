#ifdef HAVE_CONFIG_H
#include "config.h"
#endif
#include "php.h"
#include "ext/standard/info.h"
#include <interfaces/highs_c_api.h>
#include <math.h>

#if PHP_VERSION_ID < 80400
#error PHP 8.4 or newer is required
#endif

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_highs_allocate, 0, 3, IS_ARRAY, 0)
    ZEND_ARG_TYPE_INFO(0, values, IS_ARRAY, 0)
    ZEND_ARG_TYPE_INFO(0, rows, IS_ARRAY, 0)
    ZEND_ARG_TYPE_INFO(0, capacities, IS_ARRAY, 0)
    ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, timeLimit, IS_DOUBLE, 0, "1.0")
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

PHP_FUNCTION(highs_allocate)
{
    HashTable *values, *rows, *caps;
    double seconds = 1.0;
    ZEND_PARSE_PARAMETERS_START(3, 4)
        Z_PARAM_ARRAY_HT(values)
        Z_PARAM_ARRAY_HT(rows)
        Z_PARAM_ARRAY_HT(caps)
        Z_PARAM_OPTIONAL
        Z_PARAM_DOUBLE(seconds)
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

    void *h = Highs_create();
    HighsInt primal = 0;
    if (!h || Highs_setBoolOptionValue(h, "output_flag", 0) ||
        Highs_setIntOptionValue(h, "threads", 1) ||
        Highs_setDoubleOptionValue(h, "time_limit", seconds) ||
        Highs_setDoubleOptionValue(h, "mip_rel_gap", 0) ||
        Highs_setDoubleOptionValue(h, "mip_abs_gap", 0) ||
        Highs_passMip(h, n, m, k, kHighsMatrixFormatRowwise, kHighsObjSenseMaximize,
            0, cost, lower, upper, zero, limits, start, index, coef, types) ||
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

cleanup:
    if (h) {
        Highs_destroy(h);
        /* The thread scheduler outlives the model. Release it before PHP unloads the library. */
#ifdef HAVE_HIGHS_THREAD_SCHEDULER
        Highs_resetThreadScheduler(1);
#else
        Highs_resetGlobalScheduler(1);
#endif
    }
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

PHP_MINFO_FUNCTION(highs)
{
    php_info_print_table_start();
    php_info_print_table_row(2, "HiGHS library", Highs_version());
    php_info_print_table_end();
}

static const zend_function_entry highs_functions[] = {
    PHP_FE(highs_allocate, arginfo_highs_allocate)
    PHP_FE_END
};

zend_module_entry highs_module_entry = {
    STANDARD_MODULE_HEADER, "highs", highs_functions,
    NULL, NULL, NULL, NULL, PHP_MINFO(highs), "0.1.0", STANDARD_MODULE_PROPERTIES
};

#ifdef COMPILE_DL_HIGHS
#ifdef ZTS
ZEND_TSRMLS_CACHE_DEFINE()
#endif
ZEND_GET_MODULE(highs)
#endif
