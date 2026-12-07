--TEST--
MongoDB\BSON\ObjectId::createFromTimestamp
--FILE--
<?php

$objectid = MongoDB\BSON\ObjectId::createFromTimestamp(1704067200);

echo $objectid, "\n";
echo $objectid->getTimestamp(), "\n";
var_dump((string) $objectid === '659200800000000000000000');
var_dump((string) $objectid === (string) new MongoDB\BSON\ObjectId('659200800000000000000000'));
?>
===DONE===
--EXPECT--
659200800000000000000000
1704067200
bool(true)
bool(true)
===DONE===
