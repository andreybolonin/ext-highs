# ext-highs

A PHP 8.4+ extension for picking a subset of orders that fits available resources. Each order is either fully funded or skipped. The extension calls the [HiGHS C API](https://github.com/ERGO-Code/HiGHS/blob/v1.16.1/highs/interfaces/highs_c_api.h) to maximize the total value of selected orders.

## Example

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

## Optional controls in 0.2.0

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
```

## Benchmarks

[Resource allocation results and raw data](benchmarks/README.md) cover 100 to 10,000 synthetic orders. The benchmark measures complete kits and solve time. Production scheduling and late deliveries require a separate simulation.

MIT license. HiGHS is installed separately under its [own license](https://github.com/ERGO-Code/HiGHS/blob/v1.16.1/LICENSE.txt).
