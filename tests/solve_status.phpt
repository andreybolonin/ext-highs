--TEST--
Infeasible and unbounded models do not expose a solution, time limits preserve feasible starts
--EXTENSIONS--
highs
--FILE--
<?php
$real = ['type'=>'continuous'];
$int = ['type'=>'integer'];
foreach ([
    ['unbounded', highs_solve([1], [$real], [], metrics:true)],
    ['infeasible', highs_solve([1], [$int], [['coefficients'=>[2], 'sense'=>'=', 'rhs'=>3]], metrics:true)],
    ['infeasible', highs_solve([1], [$real], [['coefficients'=>[], 'sense'=>'>=', 'rhs'=>1]], metrics:true)],
] as [$status,$r]) {
    if ($r['status'] !== $status || $r['hasSolution'] || $r['objective'] !== null || $r['values'] !== [] ||
        $r['metrics']['bestBound'] !== null || $r['metrics']['mipGap'] !== null) {
        throw new LogicException($status);
    }
}
$n = 2000;
$seed = array_fill(0,$n,0);
$seed[0] = 2;
foreach (['max','min'] as $sense) {
    $sign = $sense === 'max' ? 1 : -1;
    $r = highs_solve(array_fill(0,$n,$sign), array_fill(0,$n,['type'=>'integer','upper'=>2]),
        [['coefficients'=>range(1,$n),'sense'=>'<=','rhs'=>3000]], $sense, 0.000001, $seed, metrics:true, diagnostics:true);
    if ($r['diagnostics']['rows'][0]['activity'] !== (float)array_sum(array_map(fn($i,$x)=>$i*$x,range(1,$n),$r['values']))) throw new LogicException("Wrong activity");
    if (!in_array($r['status'], ['time_limit','optimal'],true) || !$r['hasSolution'] ||
        $sign*$r['objective'] < 2 || $sign*$r['objective'] !== (float)array_sum($r['values'])) {
        throw new LogicException('Lost start');
    }
}
echo "ok\n";
?>
--EXPECT--
ok
