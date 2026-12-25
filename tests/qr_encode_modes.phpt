--TEST--
qrencode: qr_encode modes, binary data, and bounds checks
--SKIPIF--
<?php if (!extension_loaded("qrencode")) print "skip"; ?>
--FILE--
<?php
// Invalid arguments and out-of-range values
var_dump(qr_encode(''));
var_dump(qr_encode('test', -1));
var_dump(qr_encode('test', 41));
var_dump(qr_encode('test', 0x100000001));
var_dump(qr_encode('test', 1, -1));
var_dump(qr_encode('test', 1, 4));
var_dump(qr_encode('test', 1, QR_ECLEVEL_L, QR_MODE_NUL));

// Auto version and error correction levels
var_dump(is_resource(qr_encode('test', 0, QR_ECLEVEL_L)));
var_dump(is_resource(qr_encode('test', 0, QR_ECLEVEL_M)));
var_dump(is_resource(qr_encode('test', 0, QR_ECLEVEL_Q)));
var_dump(is_resource(qr_encode('test', 0, QR_ECLEVEL_H)));

// Numeric and alphanumeric modes
var_dump(is_resource(qr_encode('1234567890', 0, QR_ECLEVEL_L, QR_MODE_NUM)));
var_dump(qr_encode('ABC', 0, QR_ECLEVEL_L, QR_MODE_NUM));
var_dump(is_resource(qr_encode('HELLO WORLD', 0, QR_ECLEVEL_L, QR_MODE_AN)));
var_dump(qr_encode('hello', 0, QR_ECLEVEL_L, QR_MODE_AN));

// Binary-safe 8-bit mode with embedded NUL byte
var_dump(is_resource(qr_encode("a\0b", 0, QR_ECLEVEL_L, QR_MODE_8)));

// Kanji mode (Shift-JIS "日本語")
var_dump(is_resource(qr_encode("\x93\xFA\x96\x7B\x8C\xEA", 0, QR_ECLEVEL_L, QR_MODE_KANJI)));
?>
--EXPECT--
bool(false)
bool(false)
bool(false)
bool(false)
bool(false)
bool(false)
bool(false)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(false)
bool(true)
bool(false)
bool(true)
bool(true)
