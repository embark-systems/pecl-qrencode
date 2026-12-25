--TEST--
qrencode: QrCode::toStream(), toDataUri(), encodeOrFail(), __debugInfo(), and responsive SVG
--SKIPIF--
<?php if (!extension_loaded("qrencode")) print "skip"; ?>
--FILE--
<?php
$qr = QrCode::encodeOrFail('test', 1, QR_ECLEVEL_L, QR_MODE_8);
var_dump($qr);

// encodeOrFail throws ValueError on invalid inputs
foreach ([
    ['', 1, QR_ECLEVEL_L, QR_MODE_8],
    ['test', 41, QR_ECLEVEL_L, QR_MODE_8],
    ['test', 1, 99, QR_MODE_8],
    ['test', 1, QR_ECLEVEL_L, QR_MODE_NUL],
    ['ABC', 1, QR_ECLEVEL_L, QR_MODE_NUM],
    [str_repeat('a', 5000), 1, QR_ECLEVEL_L, QR_MODE_8],
] as $args) {
    try {
        QrCode::encodeOrFail(...$args);
        echo "FAIL\n";
    } catch (ValueError $e) {
        echo "ValueError: OK\n";
    }
}

// toStream() with php://memory
$stream = fopen('php://memory', 'wb+');
var_dump($qr->toStream($stream, 3, 4));
rewind($stream);
$fromStream = stream_get_contents($stream);
fclose($stream);
var_dump($fromStream === $qr->toPng(3, 4));

// toDataUri() for PNG and SVG
$pngUri = $qr->toDataUri('png', 3, 4);
var_dump(str_starts_with($pngUri, 'data:image/png;base64,'));
var_dump(base64_decode(substr($pngUri, strlen('data:image/png;base64,'))) === $qr->toPng(3, 4));

$svgUri = $qr->toDataUri('svg', 3, 4, '#000', null);
var_dump(str_starts_with($svgUri, 'data:image/svg+xml;base64,'));
var_dump(base64_decode(substr($svgUri, strlen('data:image/svg+xml;base64,'))) === $qr->toSvg(3, 4, '#000', null));

var_dump($qr->toDataUri('gif'));

// Responsive SVG omits width and height attributes on <svg>
$respSvg = $qr->toSvg(3, 4, '#000', '#fff', 'square', null, true);
$svgTag = substr($respSvg, 0, strpos($respSvg, '>') + 1);
var_dump(!str_contains($svgTag, ' width="'));
var_dump(!str_contains($svgTag, ' height="'));
var_dump(str_contains($svgTag, ' viewBox="0 0 87 87"'));
?>
--EXPECTF--
object(QrCode)#%d (2) {
  ["version"]=>
  int(1)
  ["width"]=>
  int(21)
}
ValueError: OK
ValueError: OK
ValueError: OK
ValueError: OK
ValueError: OK
ValueError: OK
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)

Warning: QrCode::toDataUri(): format must be 'png' or 'svg' in %s on line %d
bool(false)
bool(true)
bool(true)
bool(true)
