--TEST--
PHPC-2812: foreach over BSON values after unsetting the last dynamic property during iteration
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
$oid->foo = 'x';
foreach ($oid as $key => $value) {
    echo $key, "\n";
    unset($oid->foo);
}
var_dump(isset($oid->foo));
echo json_encode(iterationKeys($oid)), "\n";

foreach ($oid as &$value) {
    $value = new class {
        public function __destruct()
        {
            echo "Unsetting during fetch\n";
            unset($GLOBALS['oid']->foo);
        }
    };
    break;
}
unset($value);

$oid->foo = 'x';
echo json_encode(iterationKeys($oid)), "\n";
var_dump(isset($oid->foo));
echo json_encode(iterationKeys($oid)), "\n";
echo (string) $oid, "\n";

?>
===DONE===
<?php exit(0); ?>
--EXPECT--
oid
bool(false)
["oid"]
Unsetting during fetch
["oid"]
bool(false)
["oid"]
507f1f77bcf86cd799439011
===DONE===
