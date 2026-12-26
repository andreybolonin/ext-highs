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
