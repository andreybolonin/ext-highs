--TEST--
Rejected overrides, invalid starts and object lifecycle leave the base model intact
--EXTENSIONS--
highs
--FILE--
<?php
declare(strict_types=1);

$args = [[3], [['type'=>'binary']], [['coefficients'=>[1], 'sense'=>'<=', 'rhs'=>1]]];
$model = new Highs\Model(...$args);
foreach ([[[1=>2]], [[-1=>1]], [['row'=>1]], [[NAN]], [[0], [1=>1]], [[], [INF]],
          [[], ['3']], [[0], [4], [1]], [[0], [], []], [[0], [], [0.5]]] as $bad) {
    try {
        $model->solve(...$bad);
        throw new LogicException('Invalid override accepted');
    } catch (ValueError $e) {}
    if ($model->solve()['objective'] !== 3.0) throw new LogicException('State leaked');
}
foreach ([fn() => clone $model, fn() => serialize($model), fn() => $model->__construct(...$args),
          fn() => new Highs\Model([], [], []), fn() => new Highs\Model(...[...$args,'max',1,2])] as $bad) {
    try {
        $bad();
        echo "accepted invalid operation\n";
    } catch (Throwable $e) {}
}
echo $model->solve()['objective'], "\n";
?>
--EXPECT--
3
