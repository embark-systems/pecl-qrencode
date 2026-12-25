--TEST--
qrencode: QrCode::encodeMicro()
--SKIPIF--
<?php if (!extension_loaded("qrencode")) print "skip"; ?>
--FILE--
<?php
// Numeric Micro QR (auto version)
$mqr = QrCode::encodeMicro('12345', 0, QR_ECLEVEL_L, QR_MODE_NUM);
var_dump($mqr instanceof QrCode);
var_dump($mqr->getVersion() >= 1 && $mqr->getVersion() <= 4);
var_dump($mqr->getWidth() >= 11 && $mqr->getWidth() <= 17);
var_dump(is_string($mqr->toSvg(2, 1)));
var_dump(str_starts_with($mqr->toPng(2, 1), "\x89PNG\r\n\x1a\n"));

// Alphanumeric and 8-bit Micro QR
var_dump(QrCode::encodeMicro('HELLO', 0, QR_ECLEVEL_L, QR_MODE_AN) instanceof QrCode);
var_dump(QrCode::encodeMicro('hi', 4, QR_ECLEVEL_L, QR_MODE_8) instanceof QrCode);

// Invalid inputs
var_dump(QrCode::encodeMicro(''));
var_dump(QrCode::encodeMicro('123', -1));
var_dump(QrCode::encodeMicro('123', 5));
var_dump(QrCode::encodeMicro('123', 0, QR_ECLEVEL_H));
?>
--EXPECT--
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(false)
bool(false)
bool(false)
bool(false)
