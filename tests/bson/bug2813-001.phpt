--TEST--
PHPC-2813: foreach over BSON values after unsetting a dynamic property created through a reference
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

$ref = &$oid->foo;
$ref = 'x';
unset($oid->foo);
var_dump($ref);
$ref = 'y';
var_dump(isset($oid->foo));
echo json_encode(iterationKeys($oid)), "\n";

unset($ref);
echo (string) $oid, "\n";

?>
===DONE===
<?php exit(0); ?>
--EXPECT--
["oid"]
string(1) "x"
bool(false)
["oid"]
507f1f77bcf86cd799439011
===DONE===
