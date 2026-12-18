--TEST--
MongoDB\BSON\ObjectId::createFromTimestamp requires an initialized DateTimeInterface
--FILE--
<?php

require_once __DIR__ . '/../utils/basic.inc';

class MyDateTime extends DateTime
{
    public function __construct() {}
}

class MyDateTimeImmutable extends DateTimeImmutable
{
    public function __construct() {}
}

echo throws(
    fn () => MongoDB\BSON\ObjectId::createFromTimestamp(new MyDateTime()),
    MongoDB\Driver\Exception\InvalidArgumentException::class,
), PHP_EOL;

echo throws(
    fn () => MongoDB\BSON\ObjectId::createFromTimestamp(new MyDateTimeImmutable()),
    MongoDB\Driver\Exception\InvalidArgumentException::class,
), PHP_EOL;

$reflectionClass = new ReflectionClass(MyDateTime::class);

echo throws(
    fn () => MongoDB\BSON\ObjectId::createFromTimestamp($reflectionClass->newInstanceWithoutConstructor()),
    MongoDB\Driver\Exception\InvalidArgumentException::class,
), PHP_EOL;

?>
===DONE===
--EXPECT--
OK: Got MongoDB\Driver\Exception\InvalidArgumentException
The MyDateTime object has not been correctly initialized by its constructor
OK: Got MongoDB\Driver\Exception\InvalidArgumentException
The MyDateTimeImmutable object has not been correctly initialized by its constructor
OK: Got MongoDB\Driver\Exception\InvalidArgumentException
The MyDateTime object has not been correctly initialized by its constructor
===DONE===
