--TEST--
MongoDB\Driver\Manager::__construct(): username and password cannot contain NUL characters
--DESCRIPTION--
Authentication spec prose test #1: Driver rejects a PLAIN authentication credential with NUL character
https://github.com/mongodb/specifications/blob/master/source/auth/tests/README.md#1-driver-rejects-a-plain-authentication-credential-with-nul-character
--FILE--
<?php

require_once __DIR__ . '/../utils/basic.inc';

echo throws(function() {
    create_test_manager('mongodb://localhost:27017/', ['username' => "user\0name", 'password' => 'password', 'authMechanism' => 'PLAIN']);
}, "MongoDB\Driver\Exception\InvalidArgumentException"), "\n";

echo throws(function() {
    create_test_manager('mongodb://localhost:27017/', ['username' => 'username', 'password' => "pass\0word", 'authMechanism' => 'PLAIN']);
}, "MongoDB\Driver\Exception\InvalidArgumentException"), "\n";

?>
===DONE===
<?php exit(0); ?>
--EXPECT--
OK: Got MongoDB\Driver\Exception\InvalidArgumentException
Value for URI option "username" cannot contain NUL characters.
OK: Got MongoDB\Driver\Exception\InvalidArgumentException
Value for URI option "password" cannot contain NUL characters.
===DONE===
