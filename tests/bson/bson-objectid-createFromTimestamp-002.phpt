--TEST--
MongoDB\BSON\ObjectId::createFromTimestamp with boundary values
--SKIPIF--
<?php if (8 !== PHP_INT_SIZE) { die('skip Only for 64-bit platform'); } ?>
--FILE--
<?php

echo MongoDB\BSON\ObjectId::createFromTimestamp(0), "\n";
echo MongoDB\BSON\ObjectId::createFromTimestamp(4294967295), "\n";
?>
===DONE===
--EXPECT--
000000000000000000000000
ffffffff0000000000000000
===DONE===
