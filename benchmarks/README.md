# Allocation benchmark

PHP 8.6.1 CLI on Apple Silicon, macOS, HiGHS 1.16.1, one solver thread. Five deterministic seeds per size and stock level. Each order consumes 1–10 units of each of two materials. Available stock is rounded down separately per material. The primary objective maximizes complete kits. A random weight from 0 to 240 breaks ties. The PHP heuristic sorts by objective contribution divided by the sum of normalized resource requirements and accepts orders that fit.

The table reports mean kit counts and median elapsed milliseconds per call with a one-second solver limit. The benchmark checks the selection, resource usage and score independently. Optimal counts refer to the full objective including the tie breaker.

| Orders | Stock | Greedy kits | HiGHS kits | Greedy ms | HiGHS ms | Optimal runs |
|---:|---:|---:|---:|---:|---:|---:|
| 100 | 20% | 31.8 | 32.8 | 0.016 | 34.766 | 5/5 |
| 100 | 40% | 52.8 | 54.0 | 0.017 | 29.392 | 5/5 |
| 100 | 70% | 79.0 | 80.0 | 0.015 | 6.801 | 5/5 |
| 1,000 | 20% | 323.4 | 334.4 | 0.130 | 71.400 | 4/5 |
| 1,000 | 40% | 537.8 | 546.4 | 0.136 | 1000.747 | 1/5 |
| 1,000 | 70% | 796.4 | 801.2 | 0.150 | 1000.787 | 1/5 |
| 10,000 | 20% | 3231.2 | 3366.2 | 1.588 | 1006.750 | 0/5 |
| 10,000 | 40% | 5429.6 | 5487.2 | 1.585 | 1007.576 | 1/5 |
| 10,000 | 70% | 7998.8 | 8027.2 | 1.614 | 1008.765 | 0/5 |

At 10,000 orders the solver returned a feasible solution in all 15 one-second trials. At 100 and 300 ms it returned no incumbent in any of those 15 cases per limit. Zero kits in rows marked no_solution stand for missing results. Keep the greedy plan in that case. Timings and time-limited results vary with hardware and load.

The timer includes building the native model and extracting the solution. Input generation and independent checks run outside the timer. php_peak_bytes measures PHP-managed allocations only and excludes native HiGHS allocations. These numbers cannot establish a total memory comparison.

Run from the repository root with the built module. The first argument selects the number of seeds and the second sets the time limit in seconds.

```sh
php -n -d extension="$PWD/modules/highs.so" benchmarks/allocation.php 5 1
```

Raw CSV files for [1 second](1s.csv), [300 ms](300ms.csv) and [100 ms](100ms.csv).

## Warm start comparison in 0.2.0

The comparison uses 10,000 orders, five seeds and the same three stock levels on PHP 8.6.1 and HiGHS 1.16.1 (Apple Silicon). Each case runs greedy, a cold solve with the original API, and a solve seeded with the greedy selection. Both solves use the default zero relative gap. The warm time excludes the initial greedy pass (median about 1.6 ms). Each column counts 15 cases per budget.

| Budget and raw results | Cold feasible | Warm feasible | Cold more kits than greedy | Warm more kits than greedy | Cold / warm median ms |
|---|---:|---:|---:|---:|---:|
| [100 ms](warm-100.csv) | 0 | 15 | 0 | 0 | 105.7 / 106.8 |
| [300 ms](warm-300.csv) | 0 | 15 | 0 | 0 | 310.8 / 312.8 |
| [1 s](warm-1000.csv) | 15 | 15 | 15 | 15 | 1006.1 / 1008.0 |

The short runs preserved the initial kit counts. At one second both methods produced the same average counts at each stock level. This workload shows a benefit in solution availability only. A status ending in `_fallback` means the wrapper returned the verified initial solution. Timings and outcomes can vary with hardware and system load.

```sh
for limit in 0.1 0.3 1; do
    php -n -d extension="$PWD/modules/highs.so" benchmarks/allocation.php 5 "$limit" compare
done
```

## Reusing a model across 40 scenarios

Run `php -n -d extension="$PWD/modules/highs.so" benchmarks/incremental.php`.
Each model has 800 variables and 40 independent sparse capacity constraints. Each scenario increases one capacity from 80 to 100–139. All other capacities retain their original values. Each strategy constructs its model inside the timed interval. The benchmark alternates execution order, takes the median of five series and checks optimal status and objective agreement within 1e-6 for every scenario.

Local run on Apple M2, PHP 8.6.1 CLI, ext-highs 0.5.0, HiGHS 1.16.1, one solver thread.

| Variables | 40 fresh solves | 40 solves on one model | Speedup |
|---|---:|---:|---:|
| Continuous | 23.69 ms | 6.64 ms | 3.57× |
| Binary | 5008.42 ms | 4993.71 ms | 1.00× |

The binary series showed no material improvement. These synthetic runs measure repeated optimization with a fixed matrix. They do not measure scheduling or application latency.
