--TEST--
qrencode: qr_save respects open_basedir
--SKIPIF--
<?php if (!extension_loaded("qrencode")) print "skip"; ?>
--FILE--
<?php
$q = qr_encode('test');
$dir = __DIR__ . '/qr_open_basedir_test';
@mkdir($dir);
$allowed = $dir . '/allowed.png';
$outside = __DIR__ . '/qr_open_basedir_outside.png';

ini_set('open_basedir', $dir);

var_dump(qr_save($q, $outside));
var_dump(file_exists($outside));
var_dump(qr_save($q, $allowed));
var_dump(file_exists($allowed));
?>
--CLEAN--
<?php
@unlink(__DIR__ . '/qr_open_basedir_test/allowed.png');
@unlink(__DIR__ . '/qr_open_basedir_outside.png');
@rmdir(__DIR__ . '/qr_open_basedir_test');
?>
--EXPECTF--
Warning: qr_save(): open_basedir restriction in effect. File(%s/qr_open_basedir_outside.png) is not within the allowed path(s): (%s/qr_open_basedir_test) in %s on line %d
bool(false)

Warning: file_exists(): open_basedir restriction in effect. File(%s/qr_open_basedir_outside.png) is not within the allowed path(s): (%s/qr_open_basedir_test) in %s on line %d
bool(false)
bool(true)
bool(true)
