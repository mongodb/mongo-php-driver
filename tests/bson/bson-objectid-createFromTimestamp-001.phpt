--TEST--
MongoDB\BSON\ObjectId::createFromTimestamp
--FILE--
<?php

$objectid = MongoDB\BSON\ObjectId::createFromTimestamp(1704067200);

echo $objectid, "\n";
echo $objectid->getTimestamp(), "\n";
?>
===DONE===
--EXPECT--
659200800000000000000000
1704067200
===DONE===
