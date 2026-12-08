--TEST--
PHPC-2812: foreach over BSON values after unsetting a directly assigned dynamic property
--INI--
; Suppress the PHP 8.2+ deprecation for creating dynamic properties on BSON objects.
error_reporting=E_ALL & ~E_DEPRECATED
--FILE--
<?php

function iterationKeys(object $object): array
{
    $keys = [];
    foreach ($object as $key => $value) {
        $keys[] = $key;
    }
    return $keys;
}

$oid = new MongoDB\BSON\ObjectId('507f1f77bcf86cd799439011');
echo json_encode(iterationKeys($oid)), "\n";

$oid->foo = 'x';
$oid->bar = 'y';
unset($oid->foo);
var_dump(isset($oid->foo), $oid->bar);

unset($oid->bar);
echo json_encode(iterationKeys($oid)), "\n";
echo (string) $oid, "\n";

?>
===DONE===
<?php exit(0); ?>
--EXPECT--
["oid"]
bool(false)
string(1) "y"
["oid"]
507f1f77bcf86cd799439011
===DONE===
