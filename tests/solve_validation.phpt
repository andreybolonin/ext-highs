--TEST--
Reject malformed models, unsupported numeric ranges and infeasible warm starts
--EXTENSIONS--
highs
--FILE--
<?php
$v = [['type'=>'integer', 'lower'=>-1, 'upper'=>3]];
$row = ['coefficients'=>[1], 'sense'=>'>=', 'rhs'=>1];
foreach ([
    [[],[],[]], [[INF],$v,[]], [['1'],$v,[]], [[true],$v,[]], [[1],[],[]],
    [[1],[['type'=>'int']],[]], [[1],[['type'=>'continuous','uppper'=>1]],[]],
    [[1],[['type'=>'binary','upper'=>2]],[]], [[1],[['type'=>'integer','lower'=>0.5]],[]],
    [[1],[['type'=>'continuous','lower'=>4,'upper'=>3]],[]], [[1],$v,[$row + ['extra'=>0]]],
    [[1],$v,[['sense'=>'<']+$row]], [[1],$v,[['rhs'=>NAN]+$row]],
    [[1],$v,[['coefficients'=>[1=>1]]+$row]], [[1],$v,[['coefficients'=>['key'=>1]]+$row]],
    [[1],$v,[['coefficients'=>[1e-10]]+$row]], [[1],$v,[['coefficients'=>[INF]]+$row]],
    [[1],$v,[],'other'], [[1],$v,[],'max',0], [[1],$v,[],'min',INF],
    [[1],$v,[],'max',1,[]], [[1],$v,[],'max',1,[1.5]], [[1],$v,[],'max',1,[4]],
    [[1],$v,[$row],'max',1,[0]], [[1],$v,[],'max',1,[NAN]], [[1],$v,[],'max',1,null,1.1],
] as $i=>$args) {
    try {
        highs_solve(...$args);
        echo "accepted invalid case $i\n";
    } catch (ValueError $e) {
    }
}
echo "ok\n";
?>
--EXPECT--
ok
