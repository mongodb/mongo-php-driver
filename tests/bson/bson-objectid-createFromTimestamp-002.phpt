--TEST--
MongoDB\BSON\ObjectId::createFromTimestamp with boundary values
--SKIPIF--
<?php if (8 !== PHP_INT_SIZE) { die('skip Only for 64-bit platform'); } ?>
--FILE--
<?php

// Spec test 1: https://github.com/GromNaN/mongodb-specifications/blob/drivers-3768-objectid-timestamp-factory/source/bson-objectid/tests/README.md#1-boundary-for-second-zero
echo MongoDB\BSON\ObjectId::createFromTimestamp(0), "\n";

// Spec test 3: https://github.com/GromNaN/mongodb-specifications/blob/drivers-3768-objectid-timestamp-factory/source/bson-objectid/tests/README.md#3-boundary-for-the-maximum-timestamp
echo MongoDB\BSON\ObjectId::createFromTimestamp(4294967295), "\n";
?>
===DONE===
--EXPECT--
000000000000000000000000
ffffffff0000000000000000
===DONE===
