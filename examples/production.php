<?php

declare(strict_types=1);

// Integer production quantities for two products, with steel and machine-hour limits.
$plan = highs_solve(
    objective: [5000, 4000],
    variables: [['type' => 'integer'], ['type' => 'integer']],
    constraints: [
        ['coefficients' => [10, 15], 'sense' => '<=', 'rhs' => 1000],
        ['coefficients' => [2, 1], 'sense' => '<=', 'rhs' => 120],
    ],
    sense: 'max',
    warmStart: [60, 0],
    metrics: true,
);

if ($plan['status'] !== 'optimal' || $plan['values'] !== [40, 40] || $plan['objective'] !== 360000.0) {
    throw new RuntimeException('Unexpected production plan');
}
print_r($plan);
