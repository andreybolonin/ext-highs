--TEST--
Reusable LP and MIP models apply independent bounds and costs, including after IIS
--EXTENSIONS--
highs
--FILE--
<?php
declare(strict_types=1);

use Highs\Model;

function check(bool $ok): void {
    if (!$ok) throw new LogicException('Unexpected scenario result');
}
foreach (['continuous', 'integer'] as $type) {
    $objective = [5, 3];
    $variables = array_fill(0, 2, ['type' => $type]);
    $rows = [
        ['coefficients' => [1, 1], 'sense' => '<=', 'rhs' => 5],
        ['coefficients' => [0 => 1], 'sense' => '>=', 'rhs' => 1],
        ['coefficients' => [1 => 1], 'sense' => '=', 'rhs' => 2],
    ];
    $m = new Model($objective, $variables, $rows);
    $rows[0]['rhs'] = 999;
    $objective[0] = 100;
    check($m->solve()['objective'] === 21.0);
    $trial = $m->solve(rhs: [0 => 8, 2 => 3], costs: [1 => 2],
        warmStart: [5, 3], metrics: true, diagnostics: true);
    check($trial['objective'] === 31.0 && $trial['metrics']['runTime'] >= 0);
    check($trial['diagnostics']['rows'][0]['activity'] === 8.0);
    check($m->solve([1 => 2], [0 => -1])['objective'] === 4.0);
    check($m->solve([0 => 1], diagnostics: true)['status'] === 'infeasible');
    check($m->solve()['objective'] === 21.0);
    $r = $m->solve([2 => 1.5], diagnostics: true);
    check($r['status'] === ($type === 'integer' ? 'infeasible' : 'optimal'));
    check($m->solve()['objective'] === 21.0);
}
$min = new Model([1], [['type'=>'continuous']], [], sense: 'min');
check($min->solve(costs: [-1])['status'] === 'unbounded');
check($min->solve()['objective'] === 0.0);
echo "ok\n";
?>
--EXPECT--
ok
