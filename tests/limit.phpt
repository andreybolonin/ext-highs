--TEST--
A short time budget never exposes an unverified allocation
--EXTENSIONS--
highs
--FILE--
<?php
$r = highs_allocate(array_fill(0, 1000, 1), [range(1, 1000)], [500], 0.000001);
if (!in_array($r['status'], ['time_limit', 'optimal'], true)
    || (!$r['hasSolution'] && ($r['status'] !== 'time_limit' || $r['selected'] !== []))
    || count($r['selected']) !== (int) $r['objective']
    || array_sum($r['selected']) + count($r['selected']) > 500) {
    throw new LogicException('Invalid result');
}
echo "ok\n";
?>
--EXPECT--
ok
