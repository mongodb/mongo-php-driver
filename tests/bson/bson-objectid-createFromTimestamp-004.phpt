--TEST--
MongoDB\BSON\ObjectId::createFromTimestamp ordering with generated ObjectIds
--FILE--
<?php

/* A boundary for second s compares lower than or equal to an ObjectID generated in
   the same second, and a boundary for s + 1 compares greater than it */
$objectid = new MongoDB\BSON\ObjectId();
$s = $objectid->getTimestamp();

var_dump(MongoDB\BSON\ObjectId::createFromTimestamp($s) <= $objectid);
var_dump(MongoDB\BSON\ObjectId::createFromTimestamp($s + 1) > $objectid);
?>
===DONE===
--EXPECT--
bool(true)
bool(true)
===DONE===
