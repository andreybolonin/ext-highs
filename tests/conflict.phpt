--TEST--
IIS diagnostics preserve original indices and distinguish integrality-only conflicts
--EXTENSIONS--
highs
--FILE--
<?php
$real = ['type'=>'continuous'];
$rows = [
    ['coefficients'=>[1], 'sense'=>'<=', 'rhs'=>12],
    ['coefficients'=>[1=>1], 'sense'=>'<=', 'rhs'=>3],
    ['coefficients'=>[1=>1], 'sense'=>'>=', 'rhs'=>4],
];
$r = highs_solve([1,1], [$real,$real], $rows, diagnostics:true);
$c = $r['diagnostics']['conflict'];
if ($c['status'] === 'unsupported') {
    echo "unsupported\n";
    exit;
}
var_dump(!$r['hasSolution'] && $r['diagnostics']['rows'] === [] && $c['scope'] === 'lp');
var_dump($c['status'] === 'found' && $c['rows'] == [1=>'upper',2=>'lower'] && !$c['variables']);
$r = highs_solve([1], [['type'=>'integer','upper'=>2]], [
    ['coefficients'=>[1], 'sense'=>'>=', 'rhs'=>4],
], metrics:true, diagnostics:true);
$c = $r['diagnostics']['conflict'];
var_dump($r['status'] === 'infeasible' && $c['scope'] === 'lp_relaxation' && $c['status'] === 'found');
var_dump($c['rows'] === ['lower'] && $c['variables'] === ['upper']);
$r = highs_solve([1], [['type'=>'integer']], [
    ['coefficients'=>[2], 'sense'=>'=', 'rhs'=>3],
], diagnostics:true);
var_dump($r['status'] === 'infeasible' && $r['diagnostics']['conflict'] === [
    'scope'=>'lp_relaxation', 'status'=>'relaxation_feasible',
]);
?>
--EXPECTREGEX--
(unsupported|bool\(true\)(\nbool\(true\)){4})
