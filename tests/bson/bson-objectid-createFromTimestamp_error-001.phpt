--TEST--
MongoDB\BSON\ObjectId::createFromTimestamp rejects invalid input
--FILE--
<?php

require_once __DIR__ . '/../utils/basic.inc';

// Spec test 5: https://github.com/GromNaN/mongodb-specifications/blob/drivers-3768-objectid-timestamp-factory/source/bson-objectid/tests/README.md#5-rejection-of-negative-seconds
echo throws(function() {
    MongoDB\BSON\ObjectId::createFromTimestamp(-1);
}, MongoDB\Driver\Exception\InvalidArgumentException::class), "\n";

// Spec test 10: https://github.com/GromNaN/mongodb-specifications/blob/drivers-3768-objectid-timestamp-factory/source/bson-objectid/tests/README.md#10-rejection-of-unsupported-input-types
echo throws(function() {
    MongoDB\BSON\ObjectId::createFromTimestamp('1704067200');
}, TypeError::class), "\n";

/* Non-finite floats are not in the accepted input types */
// Spec test 11: https://github.com/GromNaN/mongodb-specifications/blob/drivers-3768-objectid-timestamp-factory/source/bson-objectid/tests/README.md#11-rejection-of-non-finite-numeric-values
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

// Spec test 9: https://github.com/GromNaN/mongodb-specifications/blob/drivers-3768-objectid-timestamp-factory/source/bson-objectid/tests/README.md#9-rejection-of-pre-epoch-inputs-that-round-to-a-negative-value
echo throws(function() {
    MongoDB\BSON\ObjectId::createFromTimestamp(new MongoDB\BSON\UTCDateTime(-1));
}, MongoDB\Driver\Exception\InvalidArgumentException::class), "\n";

echo throws(function() {
    MongoDB\BSON\ObjectId::createFromTimestamp(new DateTimeImmutable('1900-01-01T00:00:00+00:00'));
}, MongoDB\Driver\Exception\InvalidArgumentException::class), "\n";

/* Dates before the epoch round to a negative seconds value, which is rejected */
// Spec test 8: https://github.com/GromNaN/mongodb-specifications/blob/drivers-3768-objectid-timestamp-factory/source/bson-objectid/tests/README.md#8-rejection-of-dates-before-the-epoch
echo throws(function() {
    MongoDB\BSON\ObjectId::createFromTimestamp(new DateTimeImmutable('1969-12-31T23:59:59+00:00'));
}, MongoDB\Driver\Exception\InvalidArgumentException::class), "\n";

// Spec test 9: https://github.com/GromNaN/mongodb-specifications/blob/drivers-3768-objectid-timestamp-factory/source/bson-objectid/tests/README.md#9-rejection-of-pre-epoch-inputs-that-round-to-a-negative-value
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
