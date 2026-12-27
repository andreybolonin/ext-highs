--TEST--
Integer production, mixed models, sparse equalities, signed costs and continuous bounds
--EXTENSIONS--
highs
--FILE--
<?php
$int = ['type' => 'integer'];
$bin = ['type' => 'binary'];
$real = ['type' => 'continuous'];
$r = highs_solve([5000, 4000], [$int, $int], [
    ['coefficients' => [10, 15], 'sense' => '<=', 'rhs' => 1000],
    ['coefficients' => [2, 1], 'sense' => '<=', 'rhs' => 120],
], warmStart: [60, 0], metrics: true);
var_dump($r['status'] === 'optimal' && $r['hasSolution'] && $r['values'] === [40, 40]);
var_dump($r['objective'] === 360000.0 && $r['metrics']['bestBound'] === 360000.0 && $r['metrics']['mipGap'] === 0.0);

// Purchase a fractional shortfall after making the maximum permitted number of batches.
$r = highs_solve([3, 1, 5.5], [$int + ['upper'=>3], $bin, $real], [
    ['coefficients'=>[0=>1, 2=>1], 'sense'=>'=', 'rhs'=>3.5],
    ['coefficients'=>[1, -3], 'sense'=>'<=', 'rhs'=>0],
    ['coefficients'=>[2=>1], 'sense'=>'>=', 'rhs'=>0.25],
], sense:'min', warmStart:[0,0,3.5], mipRelGap:0.001, metrics:true);
var_dump($r['values'] === [3, 1, 0.5] && $r['objective'] === 12.75);
var_dump($r['metrics']['bestBound'] === 12.75 && $r['metrics']['mipGap'] === 0.0);
$r = highs_solve([-1], [$int + ['lower'=>-3, 'upper'=>4]], [], 'min', metrics:true);
var_dump($r['values'] === [4] && $r['objective'] === -4.0 && $r['metrics']['mipGap'] === 0.0);
$r = highs_solve([1.5], [$real + ['lower'=>null]], [
    ['coefficients'=>[2.0], 'sense'=>'>=', 'rhs'=>-5],
], sense:'min', warmStart:[0], metrics:true);
var_dump($r['values'] === [-2.5] && $r['objective'] === -3.75);
var_dump($r['metrics']['nodeCount'] === null && $r['metrics']['mipGap'] === null && $r['metrics']['bestBound'] === null);
$r = highs_solve([1, -1], [$bin + ['upper'=>0], $bin + ['lower'=>1]], []);
var_dump($r['values'] === [0,1] && !isset($r['metrics']));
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
