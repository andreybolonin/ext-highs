# ext-highs

A PHP 8.4+ extension for linear and mixed-integer optimization using the [HiGHS C API](https://github.com/ERGO-Code/HiGHS/blob/v1.16.1/highs/interfaces/highs_c_api.h). Use `highs_solve()` for production quantities, continuous flows and binary decisions. Use `highs_allocate()` for selecting whole orders against limited stock.

## Incremental optimization with Highs\Model (0.5.0)

Create one model for a family of scenarios with a fixed constraint matrix. See [the complete shift example](examples/shifts.php) and [the benchmark](benchmarks/incremental.php).

~~~php
$model = new Highs\Model(
    objective: [5000, 4000],
    variables: [['type' => 'integer'], ['type' => 'integer']],
    constraints: [
        ['coefficients' => [10, 15], 'sense' => '<=', 'rhs' => 1000],
        ['coefficients' => [2, 1], 'sense' => '<=', 'rhs' => 120],
    ],
);
$base = $model->solve();                              // 120 hours, margin 360000
$shift = $model->solve(rhs: [1 => 144]);             // 144 hours, margin 402000
$price = $model->solve(costs: [0 => 5200]);          // 120 hours, new unit margin
$original = $model->solve();                         // 120 hours, original margins
~~~

* The constructor accepts the same objective, variables, constraints, sense, timeLimit and mipRelGap as highs_solve(). The first solve loads HiGHS. Later calls update the same native model and can reuse the LP basis.
* solve(rhs: [], costs: [], warmStart: null, metrics: false, diagnostics: false) returns the same result format as highs_solve(). Use sparse zero-based row indices for rhs and column indices for costs. Each value replaces the original number for that call only. Equality rows update both bounds. Create a new model to change the matrix, variable definitions or row senses.
* Each solve gets a separate time budget. Supply a complete feasible warm start for the current scenario if desired. MIP search trees are not guaranteed to carry over. Tied optima may return different vectors.
* A failed solve or infeasibility diagnostics can discard the native handle. The next call reloads the original matrix automatically. The PHP object owns its data and cannot be cloned or serialized. Release it with unset() when done.

## Production planning with highs_solve() (0.3.0)

Two products share 1,000 kg of steel and 120 machine hours. A unit of A uses 10 kg and two hours, B uses 15 kg and one hour. The objective maximizes contribution margin.

```php
$plan = highs_solve(
    objective: [5000, 4000],
    variables: [['type' => 'integer'], ['type' => 'integer']],
    constraints: [
        ['coefficients' => [10, 15], 'sense' => '<=', 'rhs' => 1000],
        ['coefficients' => [2, 1], 'sense' => '<=', 'rhs' => 120],
    ],
    sense: 'max',
    timeLimit: 1.0,
    warmStart: [60, 0],
    mipRelGap: 0.0,
    metrics: true,
);

if ($plan['hasSolution']) {
    [$a, $b] = $plan['values'];
}
// Optimum: 40 units of each product, margin 360000.0
```

### Model contract

* `objective` is a nonempty list of signed unit costs or profits. `variables` lists the corresponding columns in the same order. Each variable requires a `type`. The optional `lower` and `upper` bounds are inclusive. Equal bounds fix a variable.
* `continuous` and `integer` default to a lower bound of zero and no upper bound. Explicit null removes that bound. Integer bounds must be integral. `binary` defaults to [0, 1] and accepts only zero or one for either bound.
* `constraints` is a list, possibly empty. Each row has exactly three fields. Use a dense or sparse `coefficients` array with zero-based column indices, a `sense` of `<=`, `>=` or `=`, and a numeric `rhs`. Omitted coefficients are zero. Specify two rows to impose a range.
* Numeric model entries must be finite PHP integers or floats with absolute value at most 2^53 − 1. Nonzero matrix coefficients must have absolute value strictly between 1e-9 and 1e15. Scale units to avoid large magnitudes. HiGHS uses floating-point arithmetic.
* The objective `sense` is `max` (default) or `min`. The optional `timeLimit` defaults to one second. A `warmStart` is a complete feasible vector in column order, including zeros. Integer entries must be integral. The default is null. A positive `mipRelGap` up to 1 permits approximate MIP optimality. Zero is the default.
* Returned values are in column order. Continuous values are floats. Integer and binary values are rounded and returned as PHP integers where representable. The wrapper checks integrality, bounds and rows with absolute tolerance 1e-6 and recomputes the objective.
* Check `status` and `hasSolution`. An `optimal` solution meets the configured tolerance. A `time_limit` result can include a verified solution. A feasible start is retained if the limit expires without a better solution. For `infeasible`, `unbounded`, `unbounded_or_infeasible` or a timeout without a solution, `hasSolution` is false, `objective` is null and `values` is empty.
* Enable `metrics: true` to obtain the fields described below. For minimization, `bestBound` is a lower bound. The relative gap uses absolute differences divided by the absolute objective. The MIP fields `nodeCount`, `bestBound` and `mipGap` are null for pure LP models.
* Invalid arguments raise `ValueError` or `TypeError`. Solver and result-verification failures raise `Error`.

### Mixed model

Make up to three whole batches, pay a fixed setup cost when production runs, and buy the remaining fractional quantity. A sparse row enforces the minimum purchase.

```php
$plan = highs_solve(
    objective: [3, 1, 5.5],
    variables: [
        ['type' => 'integer', 'upper' => 3],
        ['type' => 'binary'],
        ['type' => 'continuous'],
    ],
    constraints: [
        ['coefficients' => [0 => 1, 2 => 1], 'sense' => '=', 'rhs' => 3.5],
        ['coefficients' => [1, -3], 'sense' => '<=', 'rhs' => 0],
        ['coefficients' => [2 => 1], 'sense' => '>=', 'rhs' => 0.25],
    ],
    sense: 'min',
    warmStart: [0, 0, 3.5],
);
// Optimal values [3, 1, 0.5], cost 12.75
```

## Optional diagnostics (0.4.0)

Pass `diagnostics: true` as the last option of `highs_solve()`. It works independently of `metrics`. Omitting it preserves the original response. The separate `highs_allocate()` API is unchanged.

```php
$result = highs_solve(
    objective: [3, 1],
    variables: [['type' => 'continuous'], ['type' => 'continuous']],
    constraints: [
        ['coefficients' => [1, 1], 'sense' => '<=', 'rhs' => 4],
        ['coefficients' => [1], 'sense' => '>=', 'rhs' => 1],
    ],
    diagnostics: true,
);
$info = $result['diagnostics'];
// x = [4, 0]. The first resource is fully used. The minimum is exceeded by 3.
// $info['rows'][0] = ['activity' => 4.0, 'slack' => 0.0, 'binding' => true, 'shadowPrice' => 3.0]
// $info['reducedCosts'] = [0.0, -2.0]
```

* `rows` preserves constraint order. It is empty without a feasible solution. Activity is the dot product evaluated on the returned vector, including rounded integers and restored warm starts. Slack is RHS minus activity for `<=`, activity minus RHS for `>=`, and zero for equality. Tiny violations within tolerance are clamped to zero. A row is binding at slack up to 1e-6. A tight row can still have zero marginal value.
* `shadowPrice` is the row dual in the original objective direction, a local marginal value for increasing the RHS. `reducedCosts` lists column duals in variable order. Both require an optimal continuous LP with a valid dual solution. Otherwise these fields are null. For discrete decisions, change capacity and solve again to measure the effect.
* `conflict` is null unless the original status is `infeasible`. With HiGHS 1.16.1 or later the extension requests one irreducible infeasible subsystem (IIS). This extra analysis may extend wall time beyond the initial solve budget. Solver metrics describe the original run.
* A conflict with status `found` has `rows` and `variables` maps keyed by original zero-based indices. Each entry identifies a bound (`lower`, `upper`, or `both`). For example, a variable capped at 2 and a row requiring at least 4 conflict on the variable upper bound and the row lower bound. Other conflicts may also exist.
* Scope is `lp` or `lp_relaxation`. For MIP the extension first checks feasibility without integrality. Status `relaxation_feasible` means the relaxed problem has a solution (for example 2x = 3 with integer x). No conflicting linear bounds are reported in that case. Other diagnostics statuses are `not_found` (empty IIS), `unavailable` (analysis did not complete), and `unsupported` (built against an older HiGHS). These statuses preserve the original infeasibility result.

## Selecting complete orders with highs_allocate()

Two smaller orders together deliver 12 points. The larger one delivers 9 and consumes the entire stock.

```php
$result = highs_allocate(
    values: [9, 6, 6],
    rows: [
        [6, 3, 3], // steel consumed by orders 0, 1 and 2
        [4, 2, 2], // copper
    ],
    capacities: [6, 4],
    timeLimit: 1.0,
);

// ['status' => 'optimal', 'hasSolution' => true, 'objective' => 12.0, 'selected' => [1, 2]]
```

Pass a nonempty list of values, a nonempty list of resource rows and one capacity per row. Rows can be sparse arrays keyed by zero-based order index. Omitted entries consume zero. Use nonnegative integers in consistent units. Each capacity, row sum and the sum of all values must fit within 2^53 − 1. Use smaller units and well-scaled coefficients where possible. HiGHS uses floating-point tolerances.

The solver runs synchronously on one thread. The optional time limit is a positive finite number of seconds and defaults to one. Model conversion and cleanup can increase wall time beyond this limit.

* `optimal` means HiGHS reported optimality. `time_limit` can include a feasible incumbent.
* Always check `hasSolution`. When false, the empty selection and zero objective are placeholders. Keep a feasible fallback and compare objectives before replacing it.
* The extension checks binary decisions and capacities after rounding. Invalid inputs raise `ValueError` or `TypeError`. Solver errors raise `Error`.
* Deduct existing reservations first. Validate delivery commitments and machine schedules separately before committing a proposed allocation.

### Optional allocation controls since 0.2.0

Existing calls keep the four original result keys. The new parameters follow `timeLimit` and may be passed by name.

```php
$result = highs_allocate(
    values: [9, 6, 6, 20],
    rows: [[6, 3, 3, 1], [4, 2, 2, 1]],
    capacities: [6, 4],
    timeLimit: 0.3,
    warmStart: [1],
    fixed: [1 => 1, 3 => 0],
    mipRelGap: 0.01,
    metrics: true,
);
```

* `warmStart` defaults to null. Pass a list of distinct selected indices from a feasible allocation. All omitted orders start unselected. An empty list supplies the all-zero solution. The solver can change these decisions. The returned objective is at least the supplied value even if the solver reaches its time limit during presolve.
* `fixed` defaults to an empty map. Map order indices to integer 1 (required) or 0 (excluded). Required orders consume capacity. Include them in the warm start and supply capacity before their consumption. Deduct unrelated reservations only once. If required orders exceed capacity, the start violates a fixed decision or the start exceeds capacity, the call raises `ValueError` before solving.
* `mipRelGap` defaults to 0.0. Use a finite fraction in [0, 1]. At 0.01 HiGHS may report `optimal` within 1% of the objective bound. This applies to the combined score, so keep zero when a strict lexicographic priority matters.
* `metrics` defaults to false. Enable it to add a nested `metrics` array. `runTime` is HiGHS time in seconds. `nodeCount` counts MIP search nodes. `bestBound` is an upper bound on the maximization objective. `mipGap` is the relative difference between this bound and the returned objective (zero when both are zero). Missing bounds, unavailable counts and undefined gaps are null. `usedFallback` indicates that the wrapper had to restore the validated start. HiGHS can also return the original start itself, so compare scores to detect improvement.

## Installation

Install PHP development tools, pkg-config and a shared HiGHS library with its headers and highs.pc. The build checks for HiGHS 1.10 or later. Tests use 1.16.1. On macOS run `brew install highs pkgconf`. For a custom prefix, add its lib/pkgconfig directory to PKG_CONFIG_PATH. Check with `pkg-config --modversion highs`.

Install the release from [Packagist](https://packagist.org/packages/andreybolonin/ext-highs) with PIE.

```sh
pie install andreybolonin/ext-highs
php --ri highs
```

To build from a checkout on macOS or Linux:

```sh
phpize
./configure
make -j2
NO_INTERACTION=1 REPORT_EXIT_STATUS=1 make test TESTS=tests
php -n -d extension="$PWD/modules/highs.so" examples/allocate.php
php -n -d extension="$PWD/modules/highs.so" examples/production.php
```

## Benchmarks

[Resource allocation results and raw data](benchmarks/README.md) cover 100 to 10,000 synthetic orders. The benchmark measures complete kits and solve time. Production scheduling and late deliveries require a separate simulation.

MIT license. HiGHS is installed separately under its [own license](https://github.com/ERGO-Code/HiGHS/blob/v1.16.1/LICENSE.txt).
