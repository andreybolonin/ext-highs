--TEST--
Warm starts and fixed decisions agree with full enumeration on sparse models
--EXTENSIONS--
highs
--FILE--
<?php
$rng = new Random\Randomizer(new Random\Engine\Mt19937(45));
for ($case = 0; $case < 50; ++$case) {
    $values = $rows = [];
    for ($i = 0; $i < 9; ++$i) {
        $values[] = $rng->getInt(1, 100);
        foreach ([0, 1] as $j) {
            $rows[$j][$i] = $rng->getInt(0, 8);
        }
    }
    $rows = array_map('array_filter', $rows);
    $best = 0;
    for ($mask = 1; $mask < 512; $mask += 4) {
        $v = $x = $y = 0;
        foreach ($values as $i => $value) {
            if ($mask & (1 << $i)) {
                $v += $value;
                $x += $rows[0][$i] ?? 0;
                $y += $rows[1][$i] ?? 0;
            }
        }
        if ($x <= 15 && $y <= 12) {
            $best = max($best, $v);
        }
    }
    $r = highs_allocate($values, $rows, [15, 12], 10, [0], [1, 0], metrics: true);
    if ($r['status'] !== 'optimal' || $r['objective'] !== (float) $best
        || !in_array(0, $r['selected'], true) || in_array(1, $r['selected'], true)
        || $r['metrics']['bestBound'] !== (float) $best) {
        echo "mismatch $case\n";
    }
}
echo "ok\n";
?>
--EXPECT--
ok
