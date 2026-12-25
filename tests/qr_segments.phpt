--TEST--
qrencode: QrCode::encodeSegments()
--SKIPIF--
<?php if (!extension_loaded("qrencode")) print "skip"; ?>
--FILE--
<?php
// Mixed alphanumeric + numeric segments
$qr = QrCode::encodeSegments([
    ['mode' => QR_MODE_AN, 'data' => 'HTTPS://EXAMPLE.COM/'],
    ['mode' => QR_MODE_NUM, 'data' => '1234567890'],
]);
var_dump($qr instanceof QrCode);
var_dump($qr->getVersion() >= 1);
var_dump(is_string($qr->toSvg(2, 1)));

// Binary-safe 8-bit segment mixed with numeric
$qr2 = QrCode::encodeSegments([
    ['mode' => QR_MODE_8, 'data' => "a\0b"],
    ['mode' => QR_MODE_NUM, 'data' => '42'],
], 0, QR_ECLEVEL_M);
var_dump($qr2 instanceof QrCode);

// Invalid inputs
var_dump(QrCode::encodeSegments([]));
var_dump(QrCode::encodeSegments([['mode' => QR_MODE_NUM, 'data' => 'ABC']]));
var_dump(QrCode::encodeSegments([['mode' => QR_MODE_NUL, 'data' => '123']]));
var_dump(QrCode::encodeSegments(['not-an-array']));
var_dump(QrCode::encodeSegments([['mode' => QR_MODE_NUM]]));
?>
--EXPECTF--
bool(true)
bool(true)
bool(true)
bool(true)
bool(false)
bool(false)
bool(false)

Warning: QrCode::encodeSegments(): each segment must be an array with 'mode' and 'data' keys in %s on line %d
bool(false)

Warning: QrCode::encodeSegments(): each segment must contain integer 'mode' and string 'data' in %s on line %d
bool(false)
