<?php

// One large order or two smaller orders competing for steel and copper.
$result = highs_allocate(
    values: [9, 6, 6],
    rows: [[6, 3, 3], [4, 2, 2]],
    capacities: [6, 4],
    timeLimit: 1.0,
);

if ($result['hasSolution']) {
    print_r($result);
}
