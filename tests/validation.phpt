--TEST--
HiGHS rejects invalid dimensions, coefficients, keys and time limits
--EXTENSIONS--
highs
--FILE--
<?php
$bad = [
    [[], [[]], [1]],
    [[2], [], []],
    [[2], [[1]], []],
    [[2], [1], [1]],
    [[2], [[1 => 1]], [1]],
    [[2], [['a' => 1]], [1]],
    [[2], [[-1]], [1]],
    [[2], [[1.1]], [1]],
    [[2], [[1]], [-1]],
    [[2], [[1]], [1], NAN],
    [[2], [[1]], [1], 0],
    [[-1], [[1]], [1]],
    [[2], [[1]], [1], INF],
];
foreach ($bad as $args) {
    try {
        highs_allocate(...$args);
        echo "accepted invalid input\n";
    } catch (ValueError $e) {
    }
}
echo "done\n";
?>
--EXPECT--
done
