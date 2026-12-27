--TEST--
Compare 240 changed LP and mixed-integer scenarios against independent cold solves
--EXTENSIONS--
highs
--FILE--
<?php
declare(strict_types=1);

mt_srand(507);
foreach (['max', 'min'] as $sense) {
    foreach (['continuous', 'integer', 'binary'] as $type) {
        $costs = [4, -3, 5, 2];
        $vars = array_fill(0, 4, ['type'=>$type, 'upper'=> $type === 'binary' ? 1 : 8]);
        $vars[1] = ['type'=>'continuous','upper'=>4];
        $rows = [
            ['coefficients'=>[2, 1, 3, 5], 'sense'=>'<=', 'rhs'=>9],
            ['coefficients'=>[0=>1, 2=>2], 'sense'=>'>=', 'rhs'=>1],
            ['coefficients'=>[1, 1, 1, 1], 'sense'=>'<=', 'rhs'=>5],
        ];
        $model = new Highs\Model($costs, $vars, $rows, $sense);
        for ($i=0; $i<40; ++$i) {
            $rhs = $i % 5 ? [mt_rand(0, 2)=>mt_rand(0, 12)] : [];
            $changes = $i % 4 ? [mt_rand(0, 3)=>mt_rand(-8, 8)] : [];
            $fresh = $rows;
            foreach ($rhs as $row=>$value) $fresh[$row]['rhs'] = $value;
            $result = $model->solve($rhs, $changes);
            $cold = highs_solve(array_replace($costs, $changes), $vars, $fresh, $sense);
            if ($result['status'] !== $cold['status'] || $result['hasSolution'] !== $cold['hasSolution']
                || abs(($result['objective'] ?? 0) - ($cold['objective'] ?? 0)) > 1e-6) {
                throw new LogicException("$sense $type $i: ".json_encode([$result,$cold]));
            }
        }
    }
}
echo "ok\n";
?>
--EXPECT--
ok
