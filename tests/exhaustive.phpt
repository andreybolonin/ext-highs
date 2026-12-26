--TEST--
HiGHS agrees with exhaustive search for 50 deterministic binary models
--EXTENSIONS--
highs
--FILE--
<?php
$random = new Random\Randomizer(new Random\Engine\Mt19937(42));
for ($case = 0; $case < 50; ++$case) {
    $cost = $a = $b = [];
    for ($i = 0; $i < 9; ++$i) {
        $cost[] = $random->getInt(1, 50);
        $a[] = $random->getInt(0, 9);
        $b[] = $random->getInt(0, 9);
    }
    $best = 0;
    for ($mask = 0; $mask < 512; ++$mask) {
        $v = $x = $y = 0;
        for ($i = 0; $i < 9; ++$i) {
            if ($mask & (1 << $i)) {
                $v += $cost[$i];
                $x += $a[$i];
                $y += $b[$i];
            }
        }
        if ($x <= 15 && $y <= 12) {
            $best = max($best, $v);
        }
    }
    $r = highs_allocate($cost, [$a, $b], [15, 12], 10);
    if ($r['status'] !== 'optimal' || $r['objective'] !== (float) $best) {
        echo "mismatch $case\n";
    }
}
echo "done\n";
?>
--EXPECT--
done
