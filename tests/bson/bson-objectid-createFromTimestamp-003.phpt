--TEST--
MongoDB\BSON\ObjectId::createFromTimestamp with DateTimeInterface objects
--FILE--
<?php

$objectid = MongoDB\BSON\ObjectId::createFromTimestamp(new DateTimeImmutable('2024-01-01T00:00:00+00:00'));

echo $objectid, "\n";
echo $objectid->getTimestamp(), "\n";

/* Timezones are normalized to UTC */
var_dump((string) MongoDB\BSON\ObjectId::createFromTimestamp(new DateTimeImmutable('2024-01-01T01:00:00+01:00')) === '659200800000000000000000');

/* Sub-second precision is truncated */
var_dump((string) MongoDB\BSON\ObjectId::createFromTimestamp(new DateTimeImmutable('2024-01-01T00:00:00.5+00:00')) === '659200800000000000000000');

$objectid = MongoDB\BSON\ObjectId::createFromTimestamp(new MongoDB\BSON\UTCDateTime(new MongoDB\BSON\Int64('1704067200000')));

echo $objectid, "\n";
echo $objectid->getTimestamp(), "\n";

/* Sub-second precision is truncated */
var_dump((string) MongoDB\BSON\ObjectId::createFromTimestamp(new MongoDB\BSON\UTCDateTime(new MongoDB\BSON\Int64('1704067200500'))) === '659200800000000000000000');
?>
===DONE===
--EXPECT--
659200800000000000000000
1704067200
bool(true)
bool(true)
659200800000000000000000
1704067200
bool(true)
===DONE===
