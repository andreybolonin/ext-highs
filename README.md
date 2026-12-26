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

## Installation

Install PHP development tools, pkg-config and a shared HiGHS library with its headers and highs.pc. The build checks for HiGHS 1.10 or later. Tests use 1.16.1. On macOS run `brew install highs pkgconf`. For a custom prefix, add its lib/pkgconfig directory to PKG_CONFIG_PATH. Check with `pkg-config --modversion highs`.

PIE can use the Git repository directly before Packagist registration.

```sh
pie repository:add vcs https://github.com/andreybolonin/ext-highs
pie install andreybolonin/ext-highs:dev-main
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
