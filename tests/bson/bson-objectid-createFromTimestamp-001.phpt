--TEST--
MongoDB\BSON\ObjectId::createFromTimestamp
--FILE--
<?php

// Spec test 2: https://github.com/GromNaN/mongodb-specifications/blob/drivers-3768-objectid-timestamp-factory/source/bson-objectid/tests/README.md#2-boundary-for-a-known-timestamp
$objectid = MongoDB\BSON\ObjectId::createFromTimestamp(1704067200);

echo $objectid, "\n";
echo $objectid->getTimestamp(), "\n";
?>
===DONE===
--EXPECT--
659200800000000000000000
1704067200
===DONE===
