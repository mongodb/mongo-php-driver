--TEST--
MongoDB\BSON\ObjectId::createFromTimestamp rejects invalid input
--FILE--
<?php

require_once __DIR__ . '/../utils/basic.inc';

echo throws(function() {
    MongoDB\BSON\ObjectId::createFromTimestamp(-1);
}, MongoDB\Driver\Exception\InvalidArgumentException::class), "\n";

echo throws(function() {
    MongoDB\BSON\ObjectId::createFromTimestamp('1704067200');
}, TypeError::class), "\n";

/* Non-finite floats are not in the accepted input types */
echo throws(function() {
    MongoDB\BSON\ObjectId::createFromTimestamp(NAN);
}, TypeError::class), "\n";

echo throws(function() {
    MongoDB\BSON\ObjectId::createFromTimestamp(INF);
}, TypeError::class), "\n";

echo throws(function() {
    MongoDB\BSON\ObjectId::createFromTimestamp(-INF);
}, TypeError::class), "\n";

echo throws(function() {
    MongoDB\BSON\ObjectId::createFromTimestamp(new stdClass());
}, TypeError::class), "\n";

echo throws(function() {
    MongoDB\BSON\ObjectId::createFromTimestamp(new MongoDB\BSON\UTCDateTime(-1));
}, MongoDB\Driver\Exception\InvalidArgumentException::class), "\n";

echo throws(function() {
    MongoDB\BSON\ObjectId::createFromTimestamp(new DateTimeImmutable('1900-01-01T00:00:00+00:00'));
}, MongoDB\Driver\Exception\InvalidArgumentException::class), "\n";

/* Dates before the epoch round to a negative seconds value, which is rejected */
echo throws(function() {
    MongoDB\BSON\ObjectId::createFromTimestamp(new DateTimeImmutable('1969-12-31T23:59:59+00:00'));
}, MongoDB\Driver\Exception\InvalidArgumentException::class), "\n";

echo throws(function() {
    MongoDB\BSON\ObjectId::createFromTimestamp(new DateTimeImmutable('1969-12-31T23:59:59.500+00:00'));
}, MongoDB\Driver\Exception\InvalidArgumentException::class), "\n";

?>
===DONE===
--EXPECTF--
OK: Got MongoDB\Driver\Exception\InvalidArgumentException
Expected timestamp to be between 0 and 4294967295, -1 given
OK: Got TypeError
%AMongoDB\BSON\ObjectId::createFromTimestamp(): Argument #1 ($timestamp) must be of type int|DateTimeInterface|MongoDB\BSON\UTCDateTime, string given
OK: Got TypeError
%AMongoDB\BSON\ObjectId::createFromTimestamp(): Argument #1 ($timestamp) must be of type int|DateTimeInterface|MongoDB\BSON\UTCDateTime, float given
OK: Got TypeError
%AMongoDB\BSON\ObjectId::createFromTimestamp(): Argument #1 ($timestamp) must be of type int|DateTimeInterface|MongoDB\BSON\UTCDateTime, float given
OK: Got TypeError
%AMongoDB\BSON\ObjectId::createFromTimestamp(): Argument #1 ($timestamp) must be of type int|DateTimeInterface|MongoDB\BSON\UTCDateTime, float given
OK: Got TypeError
%AMongoDB\BSON\ObjectId::createFromTimestamp(): Argument #1 ($timestamp) must be of type int|DateTimeInterface|MongoDB\BSON\UTCDateTime, stdClass given
OK: Got MongoDB\Driver\Exception\InvalidArgumentException
Expected timestamp to be between 0 and 4294967295, -1 given
OK: Got MongoDB\Driver\Exception\InvalidArgumentException
Expected timestamp to be between 0 and 4294967295, -2208988800 given
OK: Got MongoDB\Driver\Exception\InvalidArgumentException
Expected timestamp to be between 0 and 4294967295, -1 given
OK: Got MongoDB\Driver\Exception\InvalidArgumentException
Expected timestamp to be between 0 and 4294967295, -1 given
===DONE===
