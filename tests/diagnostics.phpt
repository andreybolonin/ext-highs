--TEST--
Optional diagnostics use original row order, correct slack signs and optimal LP duals only
--EXTENSIONS--
highs
--FILE--
<?php
$real = ['type'=>'continuous'];
$rows = [
    ['coefficients'=>[1, 1], 'sense'=>'<=', 'rhs'=>4],
    ['coefficients'=>[0=>1], 'sense'=>'>=', 'rhs'=>1],
    ['coefficients'=>[1=>1], 'sense'=>'<=', 'rhs'=>3],
];
var_dump(!isset(highs_solve([3,1], [$real,$real], $rows, metrics:true)['diagnostics']));
$d = highs_solve([3,1], [$real,$real], $rows, diagnostics:true)['diagnostics'];
var_dump(array_column($d['rows'],'activity') === [4.0,4.0,0.0]);
var_dump(array_column($d['rows'],'slack') === [0.0,3.0,3.0]);
var_dump(array_column($d['rows'],'binding') === [true,false,false]);
var_dump(array_column($d['rows'],'shadowPrice') === [3.0,0.0,0.0]);
var_dump($d['reducedCosts'] === [0.0,-2.0] && $d['conflict'] === null);
$d = highs_solve([5], [$real], [['coefficients'=>[1], 'sense'=>'>=', 'rhs'=>2]], 'min', diagnostics:true)['diagnostics'];
var_dump($d['rows'][0]['shadowPrice'] === 5.0 && $d['rows'][0]['binding']);
$r = highs_solve([2], [['type'=>'integer']], [['coefficients'=>[2], 'sense'=>'=', 'rhs'=>6]], metrics:true, diagnostics:true);
$d = $r['diagnostics'];
var_dump(isset($r['metrics']) && $d['reducedCosts'] === null && $d['rows'] === [
    ['activity'=>6.0,'slack'=>0.0,'binding'=>true,'shadowPrice'=>null],
]);
$d = highs_solve([1], [$real], [], diagnostics:true)['diagnostics'];
var_dump($d === ['rows'=>[], 'reducedCosts'=>null, 'conflict'=>null]);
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
bool(true)
