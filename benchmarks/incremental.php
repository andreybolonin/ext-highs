<?php

declare(strict_types=1);

// Independent scenarios on one sparse production model. Include model construction in both timings.
function series(array $costs, array $vars, array $rows, array $scenarios, bool $reuse): array
{
    $scores = [];
    $start = hrtime(true);
    $model = $reuse ? new Highs\Model($costs, $vars, $rows) : null;
    foreach ($scenarios as $rhs) {
        if ($model) {
            $r = $model->solve(rhs: $rhs);
        } else {
            $trial = $rows;
            foreach ($rhs as $row => $limit) {
                $trial[$row]['rhs'] = $limit;
            }
            $r = highs_solve($costs, $vars, $trial);
        }
        if ($r['status'] !== 'optimal' || !$r['hasSolution']) {
            throw new RuntimeException('An optimum was not established');
        }
        $scores[] = $r['objective'];
    }
    unset($model);

    return [(hrtime(true) - $start) / 1e6, $scores];
}

foreach (['continuous', 'binary'] as $type) {
    $costs = $scenarios = [];
    $rows = array_fill(0, 40, ['sense' => '<=', 'rhs' => 80, 'coefficients' => []]);
    $vars = array_fill(0, 800, ['type' => $type, 'upper' => 1]);
    for ($i = 0; $i < count($vars); ++$i) {
        $costs[] = 1 + ($i * 97) % 523;
        $rows[$i % 40]['coefficients'][$i] = 4 + ($i * 7) % 11;
    }
    for ($i = 0; $i < 40; ++$i) {
        $scenarios[] = [$i => 100 + $i];
    }
    $cold = $hot = [];
    for ($round = 0; $round < 5; ++$round) {
        foreach ([$round % 2 === 0, $round % 2 !== 0] as $reuse) {
            [$ms, $values] = series($costs, $vars, $rows, $scenarios, $reuse);
            if ($reuse) {
                $hot[] = $ms;
                $expected = $values;
            } else {
                $cold[] = $ms;
                $actual = $values;
            }
        }
        foreach ($expected as $i => $value) {
            if (abs($actual[$i] - $value) > 1e-6) {
                throw new LogicException("Objective mismatch in scenario $i");
            }
        }
    }
    sort($cold);
    sort($hot);
    printf("%s: cold %.2f ms, reuse %.2f ms, %.2fx\n", $type, $cold[2], $hot[2], $cold[2] / $hot[2]);
}
