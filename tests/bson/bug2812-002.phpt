--TEST--
PHPC-2812: Unsetting the last dynamic property preserves a property added by its destructor
--INI--
; Suppress the PHP 8.2+ deprecation for creating dynamic properties on BSON objects.
error_reporting=E_ALL & ~E_DEPRECATED
--FILE--
<?php

$oid = new MongoDB\BSON\ObjectId('507f1f77bcf86cd799439011');
$oid->foo = new class {
    public function __destruct()
    {
        $oid = $GLOBALS['oid'];
        $oid->temporary = true;
        unset($oid->temporary);
        $oid->bar = 'survives';
    }
};

unset($oid->foo);
var_dump(isset($oid->foo), $oid->bar);

?>
===DONE===
<?php exit(0); ?>
--EXPECT--
bool(false)
string(8) "survives"
===DONE===
