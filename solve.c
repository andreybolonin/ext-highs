#ifdef HAVE_CONFIG_H
#include "config.h"
#endif
#include "php_highs.h"
#include <math.h>

typedef struct {
    HighsInt n, m, nnz;
    bool mip;
    double *cost, *lower, *upper, *row_lower, *row_upper, *coef;
    HighsInt *type, *start, *index;
} linear_model;

static zval *field(HashTable *ht, const char *name)
{
    zval *v = zend_hash_str_find(ht, name, strlen(name));
    if (v) ZVAL_DEREF(v);
    return v;
}

static bool number(zval *v, double *out)
{
    ZVAL_DEREF(v);
    if (Z_TYPE_P(v) == IS_LONG) {
        *out = (double) Z_LVAL_P(v);
    } else if (Z_TYPE_P(v) == IS_DOUBLE) {
        *out = Z_DVAL_P(v);
    } else {
        return false;
    }
    return isfinite(*out) && fabs(*out) <= 9007199254740991.0;
}

static bool columns(linear_model *a, HashTable *objective, HashTable *variables)
{
    zval *v;
    HighsInt i = 0;
    ZEND_HASH_FOREACH_VAL(objective, v) {
        if (!number(v, &a->cost[i])) {
            zend_argument_value_error(1, "invalid objective coefficient at column %d", (int) i);
            return false;
        }
        ++i;
    } ZEND_HASH_FOREACH_END();
    i = 0;
    ZEND_HASH_FOREACH_VAL(variables, v) {
        ZVAL_DEREF(v);
        if (Z_TYPE_P(v) != IS_ARRAY) goto invalid;
        HashTable *spec = Z_ARRVAL_P(v);
        zval *type = field(spec, "type"), *lo = field(spec, "lower"), *hi = field(spec, "upper");
        if (!type || Z_TYPE_P(type) != IS_STRING ||
            zend_hash_num_elements(spec) != 1u + (lo != NULL) + (hi != NULL)) goto invalid;
        bool binary = zend_string_equals_literal(Z_STR_P(type), "binary");
        if (binary || zend_string_equals_literal(Z_STR_P(type), "integer")) {
            a->type[i] = kHighsVarTypeInteger;
            a->mip = true;
        } else if (zend_string_equals_literal(Z_STR_P(type), "continuous")) {
            a->type[i] = kHighsVarTypeContinuous;
        } else {
            goto invalid;
        }

        double lower = 0, upper = binary ? 1 : INFINITY;
        if (lo && Z_TYPE_P(lo) == IS_NULL && !binary) lower = -INFINITY;
        else if (lo && !number(lo, &lower)) goto invalid;
        if (hi && Z_TYPE_P(hi) == IS_NULL && !binary) upper = INFINITY;
        else if (hi && !number(hi, &upper)) goto invalid;
        if (lower > upper || (binary && (lower < 0 || upper > 1))) goto invalid;
        if (a->type[i] == kHighsVarTypeInteger &&
            (trunc(lower) != lower || trunc(upper) != upper)) goto invalid;
        a->lower[i] = lower;
        a->upper[i] = upper;
        ++i;
    } ZEND_HASH_FOREACH_END();
    return true;

invalid:
    zend_argument_value_error(2, "invalid variable type, fields or bounds at column %d", (int) i);
    return false;
}

static bool rows(linear_model *a, HashTable *constraints)
{
    zval *v, *entry;
    zend_ulong col;
    zend_string *key;
    HighsInt i = 0;
    size_t count = 0;

    ZEND_HASH_FOREACH_VAL(constraints, v) {
        ZVAL_DEREF(v);
        if (Z_TYPE_P(v) != IS_ARRAY || zend_hash_num_elements(Z_ARRVAL_P(v)) != 3) goto invalid;
        HashTable *spec = Z_ARRVAL_P(v);
        zval *terms = field(spec, "coefficients"), *op = field(spec, "sense"), *rhs = field(spec, "rhs");
        double value;
        if (!terms || Z_TYPE_P(terms) != IS_ARRAY || !op || Z_TYPE_P(op) != IS_STRING ||
            !rhs || !number(rhs, &value)) goto invalid;
        bool le = zend_string_equals_literal(Z_STR_P(op), "<=");
        bool ge = zend_string_equals_literal(Z_STR_P(op), ">=");
        if (!le && !ge && !zend_string_equals_literal(Z_STR_P(op), "=")) goto invalid;
        a->row_lower[i] = le ? -INFINITY : value;
        a->row_upper[i] = ge ? INFINITY : value;
        count += zend_hash_num_elements(Z_ARRVAL_P(terms));
        if (count >= INT_MAX) goto invalid;
        ++i;
    } ZEND_HASH_FOREACH_END();

    a->coef = safe_emalloc(count + 1, sizeof(double), 0);
    a->index = safe_emalloc(count + 1, sizeof(HighsInt), 0);
    i = 0;
    ZEND_HASH_FOREACH_VAL(constraints, v) {
        ZVAL_DEREF(v);
        zval *terms = field(Z_ARRVAL_P(v), "coefficients");
        a->start[i] = a->nnz;
        ZEND_HASH_FOREACH_KEY_VAL(Z_ARRVAL_P(terms), col, key, entry) {
            double value;
            if (key || col >= (zend_ulong) a->n || !number(entry, &value) ||
                fabs(value) >= 1e15 || (value != 0 && fabs(value) <= 1e-9)) {
                zend_argument_value_error(3, "invalid column or coefficient in row %d", (int) i);
                return false;
            }
            if (value != 0) {
                a->coef[a->nnz] = value;
                a->index[a->nnz++] = (HighsInt) col;
            }
        } ZEND_HASH_FOREACH_END();
        ++i;
    } ZEND_HASH_FOREACH_END();
    a->start[i] = a->nnz;
    return true;

invalid:
    zend_argument_value_error(3, "invalid constraint at row %d", (int) i);
    return false;
}

#define MODEL_TOLERANCE 1e-6

static long double row_activity(const linear_model *a, const double *x, HighsInt i)
{
    long double total = 0;
    for (HighsInt k = a->start[i]; k < a->start[i + 1]; ++k) {
        total += (long double) a->coef[k] * x[a->index[k]];
    }
    return total;
}

/* Recheck the actual vector returned to PHP after integer normalization. */
static bool verify(const linear_model *a, double *x, double *objective, bool seed)
{
    const double tolerance = MODEL_TOLERANCE;
    long double score = 0;
    for (HighsInt i = 0; i < a->n; ++i) {
        if (!isfinite(x[i])) return false;
        if (a->type[i] == kHighsVarTypeInteger) {
            double rounded = round(x[i]);
            if (fabs(x[i] - rounded) > (seed ? 0 : tolerance) ||
                fabs(rounded) > 9007199254740991.0) return false;
            x[i] = rounded;
        }
        if (x[i] < a->lower[i] - tolerance || x[i] > a->upper[i] + tolerance) return false;
        score += (long double) x[i] * a->cost[i];
    }
    for (HighsInt i = 0; i < a->m; ++i) {
        long double total = row_activity(a, x, i);
        if (!isfinite(total) || total < a->row_lower[i] - tolerance ||
            total > a->row_upper[i] + tolerance) return false;
    }
    *objective = (double) score;
    return isfinite(*objective);
}

#ifdef HAVE_HIGHS_IIS
/* The IIS API requires a proven infeasible LP. An integer-only conflict
 * may have a feasible relaxation. Reuse the handle after recording metrics. */
static const char *check_relaxation(void *h, const linear_model *a)
{
    double *zero = ecalloc(a->n, sizeof(double));
    HighsInt rc = Highs_passLp(h, a->n, a->m, a->nnz, kHighsMatrixFormatRowwise,
                               kHighsObjSenseMinimize, 0, zero, a->lower, a->upper,
                               a->row_lower, a->row_upper, a->start, a->index, a->coef);
    efree(zero);
    if (rc != kHighsStatusOk || Highs_run(h) == kHighsStatusError) return "unavailable";
    HighsInt status = Highs_getModelStatus(h);
    if (status == kHighsModelStatusOptimal) return "relaxation_feasible";
    return status == kHighsModelStatusInfeasible ? NULL : "unavailable";
}

static void conflict_bounds(zval *result, const char *key, HighsInt count,
                            const HighsInt *indices, const HighsInt *bounds)
{
    zval list;
    array_init(&list);
    for (HighsInt i = 0; i < count; ++i) {
        const char *side;
        if (bounds[i] == kHighsIisBoundLower) side = "lower";
        else if (bounds[i] == kHighsIisBoundUpper) side = "upper";
        else if (bounds[i] == kHighsIisBoundBoxed) side = "both";
        else continue; /* A free column participates without contributing a bound. */
        add_index_string(&list, indices[i], side);
    }
    add_assoc_zval(result, key, &list);
}
#endif

static void conflict(zval *info, void *h, const linear_model *a)
{
    zval report;
    array_init(&report);
    add_assoc_string(&report, "scope", a->mip ? "lp_relaxation" : "lp");
    const char *state = "unsupported";
#ifdef HAVE_HIGHS_IIS
    if (a->mip) {
        state = check_relaxation(h, a);
        if (state) goto done;
    }
    HighsInt n = 0, m = 0;
    HighsInt *cols = safe_emalloc(a->n, 3 * sizeof(HighsInt), 0);
    HighsInt *rows = safe_emalloc(a->m + 1, 3 * sizeof(HighsInt), 0);
    state = "unavailable";
    if (Highs_setIntOptionValue(h, "iis_strategy", kHighsIisStrategyFromLpRowPriority) == kHighsStatusOk &&
        Highs_getIis(h, &n, &m, cols, rows, cols + a->n, rows + a->m,
                     cols + 2 * (size_t) a->n, rows + 2 * (size_t) a->m) == kHighsStatusOk) {
        state = "not_found";
        if (m > 0 && m <= a->m && n >= 0 && n <= a->n) {
            state = "found";
            conflict_bounds(&report, "rows", m, rows, rows + a->m);
            conflict_bounds(&report, "variables", n, cols, cols + a->n);
        }
    }
    efree(rows);
    efree(cols);
done:
#endif
    add_assoc_string(&report, "status", state);
    add_assoc_zval(info, "conflict", &report);
}

static void diagnostics(zval *result, void *h, const linear_model *a, HighsInt status,
                        const double *x, bool fallback)
{
    zval info, rows;
    array_init(&info);
    array_init(&rows);
    double *costs = NULL, *prices = NULL;
    HighsInt dual;
    bool valid = x && !fallback && !a->mip && status == kHighsModelStatusOptimal &&
        Highs_getIntInfoValue(h, "dual_solution_status", &dual) == kHighsStatusOk &&
        dual == kHighsSolutionStatusFeasible;
    if (valid) {
        costs = safe_emalloc(a->n, sizeof(double), 0);
        prices = safe_emalloc(a->m + 1, sizeof(double), 0);
        valid = Highs_getSolution(h, NULL, costs, NULL, prices) == kHighsStatusOk;
        for (HighsInt i = 0; valid && i < a->n; ++i) valid = isfinite(costs[i]);
        for (HighsInt i = 0; valid && i < a->m; ++i) valid = isfinite(prices[i]);
    }
    for (HighsInt i = 0; x && i < a->m; ++i) {
        long double activity = row_activity(a, x, i);
        long double slack = isfinite(a->row_upper[i]) ? a->row_upper[i] - activity
                                                     : activity - a->row_lower[i];
        if (a->row_upper[i] == a->row_lower[i]) slack = 0;
        zval row;
        array_init(&row);
        add_assoc_double(&row, "activity", (double) activity);
        add_assoc_double(&row, "slack", (double) fmaxl(0, slack));
        add_assoc_bool(&row, "binding", slack <= MODEL_TOLERANCE);
        if (valid) add_assoc_double(&row, "shadowPrice", prices[i]);
        else add_assoc_null(&row, "shadowPrice");
        add_next_index_zval(&rows, &row);
    }
    add_assoc_zval(&info, "rows", &rows);
    if (valid) {
        zval reduced;
        array_init_size(&reduced, a->n);
        for (HighsInt i = 0; i < a->n; ++i) add_next_index_double(&reduced, costs[i]);
        add_assoc_zval(&info, "reducedCosts", &reduced);
    } else {
        add_assoc_null(&info, "reducedCosts");
    }
    if (costs) efree(costs);
    if (prices) efree(prices);
    if (status == kHighsModelStatusInfeasible) conflict(&info, h, a);
    else add_assoc_null(&info, "conflict");
    add_assoc_zval(result, "diagnostics", &info);
}

PHP_FUNCTION(highs_solve)
{
    HashTable *objective, *variables, *constraints, *warm = NULL;
    zend_string *direction = NULL;
    double seconds = 1.0, gap = 0;
    bool metrics = false, diagnose = false;
    ZEND_PARSE_PARAMETERS_START(3, 9)
        Z_PARAM_ARRAY_HT(objective)
        Z_PARAM_ARRAY_HT(variables)
        Z_PARAM_ARRAY_HT(constraints)
        Z_PARAM_OPTIONAL
        Z_PARAM_STR(direction)
        Z_PARAM_DOUBLE(seconds)
        Z_PARAM_ARRAY_HT_OR_NULL(warm)
        Z_PARAM_DOUBLE(gap)
        Z_PARAM_BOOL(metrics)
        Z_PARAM_BOOL(diagnose)
    ZEND_PARSE_PARAMETERS_END();

    uint32_t n = zend_hash_num_elements(objective), m = zend_hash_num_elements(constraints);
    if (!n || n >= INT_MAX || !zend_array_is_list(objective)) {
        zend_argument_value_error(1, "must be a non-empty list of objective coefficients");
        RETURN_THROWS();
    }
    if (!zend_array_is_list(variables) || zend_hash_num_elements(variables) != n) {
        zend_argument_value_error(2, "must list one variable per objective coefficient");
        RETURN_THROWS();
    }
    if (m >= INT_MAX || !zend_array_is_list(constraints)) {
        zend_argument_value_error(3, "must be a list of constraints");
        RETURN_THROWS();
    }
    bool maximize = !direction || zend_string_equals_literal(direction, "max");
    if (!maximize && !zend_string_equals_literal(direction, "min")) {
        zend_argument_value_error(4, "must be 'min' or 'max'");
        RETURN_THROWS();
    }
    if (!isfinite(seconds) || seconds <= 0) {
        zend_argument_value_error(5, "must be finite and positive");
        RETURN_THROWS();
    }
    if (warm && (!zend_array_is_list(warm) || zend_hash_num_elements(warm) != n)) {
        zend_argument_value_error(6, "must list one value per variable");
        RETURN_THROWS();
    }
    if (!isfinite(gap) || gap < 0 || gap > 1) {
        zend_argument_value_error(7, "must be a finite fraction between 0 and 1");
        RETURN_THROWS();
    }

    linear_model a = {.n = n, .m = m};
    a.cost = safe_emalloc(n, sizeof(double), 0);
    a.lower = safe_emalloc(n, sizeof(double), 0);
    a.upper = safe_emalloc(n, sizeof(double), 0);
    a.type = safe_emalloc(n, sizeof(HighsInt), 0);
    a.row_lower = safe_emalloc(m + 1, sizeof(double), 0);
    a.row_upper = safe_emalloc(m + 1, sizeof(double), 0);
    a.start = safe_emalloc(m + 1, sizeof(HighsInt), 0);
    void *h = NULL;
    double *seed = NULL, *x = ecalloc(n, sizeof(double));
    double seed_score = 0, score = 0;
    if (!columns(&a, objective, variables) || !rows(&a, constraints)) goto cleanup;
    if (warm) {
        seed = safe_emalloc(n, sizeof(double), 0);
        HighsInt i = 0;
        zval *v;
        ZEND_HASH_FOREACH_VAL(warm, v) {
            if (!number(v, &seed[i++])) {
                zend_argument_value_error(6, "invalid numeric value in warm start");
                goto cleanup;
            }
        } ZEND_HASH_FOREACH_END();
        if (!verify(&a, seed, &seed_score, true)) {
            zend_argument_value_error(6, "violates bounds, integrality or constraints");
            goto cleanup;
        }
    }

    HighsInt sense = maximize ? kHighsObjSenseMaximize : kHighsObjSenseMinimize;
    h = php_highs_create(seconds, gap);
    if (!h) goto error;
    HighsInt rc = a.mip
        ? Highs_passMip(h, n, m, a.nnz, kHighsMatrixFormatRowwise, sense, 0,
                        a.cost, a.lower, a.upper, a.row_lower, a.row_upper, a.start, a.index, a.coef, a.type)
        : Highs_passLp(h, n, m, a.nnz, kHighsMatrixFormatRowwise, sense, 0,
                       a.cost, a.lower, a.upper, a.row_lower, a.row_upper, a.start, a.index, a.coef);
    if (rc != kHighsStatusOk ||
        (seed && Highs_setSolution(h, seed, NULL, NULL, NULL) != kHighsStatusOk) ||
        Highs_run(h) == kHighsStatusError) goto error;

    HighsInt status = Highs_getModelStatus(h);
    const char *label;
    if (status == kHighsModelStatusOptimal) label = "optimal";
    else if (status == kHighsModelStatusTimeLimit) label = "time_limit";
    else if (status == kHighsModelStatusInfeasible) label = "infeasible";
    else if (status == kHighsModelStatusUnbounded) label = "unbounded";
    else if (status == kHighsModelStatusUnboundedOrInfeasible) label = "unbounded_or_infeasible";
    else {
        zend_throw_error(NULL, "Unexpected HiGHS status %d", (int) status);
        goto cleanup;
    }

    bool feasible = false, fallback = false;
    if (status == kHighsModelStatusOptimal || status == kHighsModelStatusTimeLimit) {
        HighsInt primal;
        if (Highs_getIntInfoValue(h, "primal_solution_status", &primal)) goto error;
        feasible = primal == kHighsSolutionStatusFeasible;
        if (feasible && (Highs_getSolution(h, x, NULL, NULL, NULL) || !verify(&a, x, &score, false))) {
            zend_throw_error(NULL, "Could not verify the HiGHS solution");
            goto cleanup;
        }
        if (!feasible && status == kHighsModelStatusOptimal) goto error;
        fallback = seed && (!feasible || (maximize ? score < seed_score : score > seed_score));
        if (fallback) {
            if (status == kHighsModelStatusOptimal && gap == 0 &&
                fabs(score - seed_score) > 1e-6) goto error;
            memcpy(x, seed, n * sizeof(double));
            score = seed_score;
            feasible = true;
        }
    }
    array_init(return_value);
    add_assoc_string(return_value, "status", label);
    add_assoc_bool(return_value, "hasSolution", feasible);
    zval values;
    array_init_size(&values, feasible ? n : 0);
    if (feasible) {
        add_assoc_double(return_value, "objective", score);
        for (HighsInt i = 0; i < a.n; ++i) {
            if (a.type[i] == kHighsVarTypeInteger && x[i] >= ZEND_LONG_MIN && x[i] <= (double) ZEND_LONG_MAX) {
                add_next_index_long(&values, (zend_long) x[i]);
            } else {
                add_next_index_double(&values, x[i]);
            }
        }
    } else {
        add_assoc_null(return_value, "objective");
    }
    add_assoc_zval(return_value, "values", &values);
    if (metrics) php_highs_metrics(return_value, h, status, sense, a.mip, feasible, score, fallback);
    if (diagnose) diagnostics(return_value, h, &a, status, feasible ? x : NULL, fallback);
    goto cleanup;

error:
    zend_throw_error(NULL, "HiGHS could not solve this model");
cleanup:
    php_highs_destroy(h);
    if (seed) efree(seed);
    if (a.index) efree(a.index);
    if (a.coef) efree(a.coef);
    efree(x);
    efree(a.start);
    efree(a.row_lower);
    efree(a.row_upper);
    efree(a.cost);
    efree(a.lower);
    efree(a.upper);
    efree(a.type);
}
