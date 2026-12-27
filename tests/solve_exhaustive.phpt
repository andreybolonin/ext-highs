--TEST--
Compare mixed integer optimization with 100 independently enumerated bounded models
--EXTENSIONS--
highs
--FILE--
<?php
$rng = new Random\Randomizer(new Random\Engine\Mt19937(43));
$vars = [['type'=>'integer','lower'=>-2,'upper'=>4], ['type'=>'integer','upper'=>5], ['type'=>'binary']];
for ($i=0; $i<100; ++$i) {
    $sense = $i%2 ? 'max' : 'min';
    [$a,$b,$c,$p,$q] = array_map(fn()=>$rng->getInt(-5,5), range(1,5));
    $best = 0;
    for ($x=-2; $x<=4; ++$x) {
        for ($y=0; $y<=5; ++$y) {
            for ($z=0; $z<=1; ++$z) {
                if ($p*$x+$q*$y-$z > 7 || $x+2*$y-4*$z < -1) continue;
                $score = $a*$x+$b*$y+$c*$z;
                $best = $sense === 'max' ? max($best,$score) : min($best,$score);
            }
        }
    }
    $r = highs_solve([$a,$b,$c],$vars,[
        ['coefficients'=>[$p,$q,-1],'sense'=>'<=','rhs'=>7],
        ['coefficients'=>[1,2,-4],'sense'=>'>=','rhs'=>-1],
    ],$sense,10,[0,0,0],metrics:true);
    [$x,$y,$z] = $r['values'];
    if ($r['status'] !== 'optimal' || $r['objective'] !== (float)$best || $a*$x+$b*$y+$c*$z !== $best ||
        $p*$x+$q*$y-$z > 7 || $x+2*$y-4*$z < -1) {
        throw new LogicException("mismatch $i");
    }
}
echo "ok\n";
?>
--EXPECT--
ok
