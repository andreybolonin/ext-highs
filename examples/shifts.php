<?php

declare(strict_types=1);

$model = new Highs\Model(
    objective: [5000, 4000],
    variables: [['type' => 'integer'], ['type' => 'integer']],
    constraints: [
        ['coefficients' => [10, 15], 'sense' => '<=', 'rhs' => 1000],
        ['coefficients' => [2, 1], 'sense' => '<=', 'rhs' => 120],
    ],
);

$base = $model->solve();
$extra = $model->solve(rhs: [1 => 144], warmStart: $base['values']);
$normal = $model->solve();
if ($base['status'] !== 'optimal' || $extra['status'] !== 'optimal'
    || $base['objective'] !== 360000.0 || $extra['objective'] !== 402000.0
    || $normal['objective'] !== $base['objective']) {
    throw new RuntimeException('Unexpected production plan');
}

printf("Additional margin after a 24000 shift cost: %.0f\n", $extra['objective'] - $base['objective'] - 24000);
