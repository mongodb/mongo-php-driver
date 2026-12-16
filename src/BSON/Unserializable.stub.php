<?php

/**
 * @generate-class-entries
 * @generate-legacy-arginfo 80200
 */

namespace MongoDB\BSON;

interface Unserializable
{
    public function bsonUnserialize(array $data): void;
}
