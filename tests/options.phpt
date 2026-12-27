--TEST--
A feasible start can improve, fixed decisions survive and metrics are opt-in
--EXTENSIONS--
highs
--FILE--
<?php
$legacy = highs_allocate([9, 6, 6], [[6, 3, 3]], [6]);
var_dump(array_keys($legacy) === ['status', 'hasSolution', 'objective', 'selected']);
$r = highs_allocate([9, 6, 6], [[6, 3, 3]], [6], warmStart: [0], metrics: true);
$m = $r['metrics'];
var_dump($r['selected'] === [1, 2] && $r['objective'] === 12.0 && !$m['usedFallback']);
var_dump($m['runTime'] >= 0 && is_int($m['nodeCount']) && $m['nodeCount'] >= 0);
var_dump($m['bestBound'] === 12.0 && $m['mipGap'] === 0.0);
$r = highs_allocate([9, 6, 6], [[6, 3, 3]], [6], fixed: [0 => 1], mipRelGap: 0.02);
var_dump($r['selected'] === [0]);
$r = highs_allocate([9, 6, 6], [[6, 3, 3]], [6], warmStart: [1], fixed: [1 => 1, 2 => 0]);
var_dump($r['selected'] === [1]);
$r = highs_allocate([9], [[1]], [1], warmStart: [], fixed: [0], metrics: true);
var_dump($r['selected'] === [] && $r['hasSolution'] && $r['metrics']['mipGap'] === 0.0);
$r = highs_allocate(array_fill(0, 10000, 1), [range(1, 10000)], [10000], 0.000001,
    warmStart: [0, 2, 1], fixed: [1 => 1, 3 => 0], metrics: true);
var_dump($r['hasSolution'] && $r['objective'] >= 3 && in_array(1, $r['selected'], true)
    && !in_array(3, $r['selected'], true) && array_sum($r['selected']) + count($r['selected']) <= 10000);
?>
--EXPECT--
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
