--TEST--
MongoDB\BSON\ObjectId::createFromTimestamp rejects seconds above the unsigned 32-bit maximum
--SKIPIF--
<?php if (8 !== PHP_INT_SIZE) { die('skip Only for 64-bit platform'); } ?>
--FILE--
<?php

require_once __DIR__ . '/../utils/basic.inc';

echo throws(function() {
    MongoDB\BSON\ObjectId::createFromTimestamp(4294967296);
}, MongoDB\Driver\Exception\InvalidArgumentException::class), "\n";

?>
===DONE===
--EXPECT--
OK: Got MongoDB\Driver\Exception\InvalidArgumentException
Expected timestamp to be between 0 and 4294967295, 4294967296 given
===DONE===
