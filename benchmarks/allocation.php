<?php

declare(strict_types=1);

function checkSelection(array $selected, array $rows, array $caps, array $values): int
{
    if (count($selected) !== count(array_unique($selected))) {
        throw new LogicException('Duplicate order');
    }
    $score = 0;
    foreach ($selected as $i) {
        if (!isset($values[$i])) {
            throw new LogicException('Unknown order');
        }
        $score += $values[$i];
        foreach ($rows as $j => $row) {
            if (($caps[$j] -= $row[$i]) < 0) {
                throw new LogicException('Capacity exceeded');
            }
        }
    }

    return $score;
}

function greedy(array $rows, array $caps, array $values): array
{
    $ratios = [];
    foreach ($values as $i => $value) {
        $ratios[$i] = $value / ($rows[0][$i] / $caps[0] + $rows[1][$i] / $caps[1]);
    }
    arsort($ratios, SORT_NUMERIC);
    $selected = [];
    foreach ($ratios as $i => $_) {
        if ($rows[0][$i] <= $caps[0] && $rows[1][$i] <= $caps[1]) {
            $selected[] = $i;
            $caps[0] -= $rows[0][$i];
            $caps[1] -= $rows[1][$i];
        }
    }

    return $selected;
}

$compare = ($argv[3] ?? '') === 'compare';
$methods = $compare ? ['greedy', 'highs', 'warm'] : ['greedy', 'highs'];
echo "orders,stock_pct,seed,method,kits,secondary_score,ms,php_peak_bytes,status\n";
foreach ($compare ? [10000] : [100, 1000, 10000] as $n) {
    foreach ([20, 40, 70] as $pct) {
        for ($seed = 0; $seed < (int) ($argv[1] ?? 5); ++$seed) {
            $rng = new Random\Randomizer(new Random\Engine\Mt19937(82731 + $seed));
            $rows = [[], []];
            $weights = [];
            for ($i = 0; $i < $n; ++$i) {
                $rows[0][] = $rng->getInt(1, 10);
                $rows[1][] = $rng->getInt(1, 10);
                $weights[] = $rng->getInt(0, 240);
            }
            $caps = array_map(fn ($r) => intdiv(array_sum($r) * $pct, 100), $rows);
            $base = 1 + array_sum($weights);
            $values = array_map(fn ($w) => $base + $w, $weights);
            foreach ($methods as $method) {
                memory_reset_peak_usage();
                $start = hrtime(true);
                $limit = (float) ($argv[2] ?? 1.0);
                $result = match ($method) {
                    'greedy' => ['selected' => greedy($rows, $caps, $values), 'hasSolution' => true, 'status' => 'heuristic'],
                    'highs' => highs_allocate($values, $rows, $caps, $limit),
                    'warm' => highs_allocate($values, $rows, $caps, $limit, warmStart: $initial, metrics: true),
                };
                $ms = (hrtime(true) - $start) / 1e6;
                $peak = memory_get_peak_usage();
                $score = checkSelection($result['selected'], $rows, $caps, $values);
                if ('greedy' === $method) {
                    $initial = $result['selected'];
                    $initialScore = $score;
                } elseif ('warm' === $method && (!$result['hasSolution'] || $score < $initialScore)) {
                    throw new LogicException('Lost initial solution');
                }
                if ('greedy' !== $method && $score !== (int) $result['objective']) {
                    throw new LogicException('Objective mismatch');
                }
                $status = $result['hasSolution'] ? $result['status'] : 'no_solution';
                if ($result['metrics']['usedFallback'] ?? false) {
                    $status .= '_fallback';
                }
                printf("%d,%d,%d,%s,%d,%d,%.3f,%d,%s\n", $n, $pct, $seed, $method,
                    count($result['selected']), $score % $base, $ms, $peak, $status);
                fflush(STDOUT);
            }
        }
    }
}
