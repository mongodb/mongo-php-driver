<?php

/**
 * @generate-class-entries static
 * @generate-legacy-arginfo 80200
 */

namespace MongoDB\BSON;

final class ObjectId implements ObjectIdInterface, \JsonSerializable, Type, \Stringable
{
    final public function __construct(?string $id = null) {}

    final public static function createFromTimestamp(int|\DateTimeInterface|UTCDateTime $timestamp): ObjectId {}

    final public function getTimestamp(): int {}

    final public function __toString(): string {}

    final public static function __set_state(array $properties): ObjectId {}

    final public function __unserialize(array $data): void {}

    final public function __serialize(): array {}

    final public function jsonSerialize(): mixed {}
}
