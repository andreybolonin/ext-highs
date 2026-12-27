--TEST--
Reject invalid starts, impossible commitments and invalid gap fractions before solving
--EXTENSIONS--
highs
--FILE--
<?php
foreach ([
    [[0, 0]], [[-1]], [[2]], [['0']], [[1 => 0]], [[0, 1]],
    [null, [2 => 1]], [null, [-1 => 0]], [null, ['a' => 1]],
    [null, [0 => true]], [null, [1 => -1]], [null, [0 => 2]], [null, [1, 1]],
    [[0], [0 => 0]], [[], [0 => 1]],
    [null, [], -0.01], [null, [], 1.1], [null, [], INF], [null, [], NAN],
] as $i => $args) {
    try {
        highs_allocate([5, 6], [[3, 3]], [4], 1.0, ...$args);
        echo "accepted invalid case $i\n";
    } catch (ValueError $e) {
    }
}
echo "ok\n";
?>
--EXPECT--
ok
