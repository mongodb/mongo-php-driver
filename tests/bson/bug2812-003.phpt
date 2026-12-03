--TEST--
PHPC-2812: Unsetting the last dynamic property completes when its destructor drops the BSON object reference
--INI--
; Suppress the PHP 8.2+ deprecation for creating dynamic properties on BSON objects.
error_reporting=E_ALL & ~E_DEPRECATED
--FILE--
<?php

$oid = new MongoDB\BSON\ObjectId('507f1f77bcf86cd799439011');
$weakOid = WeakReference::create($oid);
$oid->foo = new class {
    public function __destruct()
    {
        unset($GLOBALS['oid']);
        var_dump($GLOBALS['weakOid']->get() instanceof MongoDB\BSON\ObjectId);
    }
};

unset($oid->foo);
var_dump(isset($oid), $weakOid->get());

?>
===DONE===
<?php exit(0); ?>
--EXPECT--
bool(true)
bool(false)
NULL
===DONE===
