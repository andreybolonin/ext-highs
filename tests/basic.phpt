--TEST--
HiGHS chooses complete kits and accepts sparse resource rows
--EXTENSIONS--
highs
--FILE--
<?php
$r = highs_allocate([9, 6, 6], [[6, 3, 3], [1 => 2, 2 => 2]], [6, 4]);
var_dump($r['status'], $r['hasSolution'], $r['objective'], $r['selected']);
$qty = 1;
var_dump(highs_allocate([2, 1], [[&$qty, 1]], [0])['selected']);
var_dump(highs_allocate([2, 1], [[]], [0])['objective']);
?>
--EXPECT--
string(7) "optimal"
bool(true)
float(12)
array(2) {
  [0]=>
  int(1)
  [1]=>
  int(2)
}
array(0) {
}
float(3)
