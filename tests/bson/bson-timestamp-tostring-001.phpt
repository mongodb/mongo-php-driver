--TEST--
MongoDB\BSON\Timestamp::__toString() formats unsigned components
--FILE--
<?php
foreach (['0', '4294967295'] as $increment) {
    foreach (['0', '4294967295'] as $timestamp) {
        echo new MongoDB\BSON\Timestamp($increment, $timestamp), "\n";
    }
}
?>
===DONE===
<?php exit(0); ?>
--EXPECT--
[0:0]
[0:4294967295]
[4294967295:0]
[4294967295:4294967295]
===DONE===
