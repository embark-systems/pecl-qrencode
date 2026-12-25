--TEST--
qrencode: QrCode::getVersion() and QrCode::toAscii()
--SKIPIF--
<?php if (!extension_loaded("qrencode")) print "skip"; ?>
--FILE--
<?php
$qr = QrCode::encode('test', 1);
var_dump($qr->getVersion());
var_dump($qr->getWidth());

$ascii = $qr->toAscii();
$lines = explode("\n", rtrim($ascii, "\n"));
// width 21 + margin 1*2 = 23 -> ceil(23 / 2) = 12 rows
var_dump(count($lines));
// Each row has 23 characters (UTF-8)
var_dump(preg_match_all('/./u', $lines[0]) === 23);
// Contains half-block characters
var_dump(str_contains($ascii, "\xe2\x96\x88") || str_contains($ascii, "\xe2\x96\x80") || str_contains($ascii, "\xe2\x96\x84"));

$inverted = $qr->toAscii(0, true);
$invLines = explode("\n", rtrim($inverted, "\n"));
// width 21 + margin 0 = 21 -> ceil(21 / 2) = 11 rows
var_dump(count($invLines));
var_dump($invLines !== $lines);

// Invalid margin
var_dump($qr->toAscii(-1));
var_dump($qr->toAscii(101));
?>
--EXPECTF--
int(1)
int(21)
int(12)
bool(true)
bool(true)
int(11)
bool(true)

Warning: QrCode::toAscii(): margin must be between 0 and 100 in %s on line %d
bool(false)

Warning: QrCode::toAscii(): margin must be between 0 and 100 in %s on line %d
bool(false)
