--TEST--
qrencode: QrCode OOP API
--SKIPIF--
<?php if (!extension_loaded("qrencode")) print "skip"; ?>
--FILE--
<?php
$qr = QrCode::encode('test');
var_dump($qr instanceof QrCode);
var_dump($qr->getWidth());

$matrix = $qr->getMatrix();
var_dump(count($matrix));
var_dump(count($matrix[0]));
var_dump($matrix[0][0]); // top-left finder pattern corner is dark

$svg = $qr->toSvg(3, 4, '#000', null);
var_dump(is_string($svg));
var_dump(!str_contains($svg, '<rect'));
var_dump(str_contains($svg, '<path fill="#000" d="M'));

// Compare SVG output with procedural qr_svg()
$res = qr_encode('test');
var_dump($svg === qr_svg($res, 3, 4, '#000', null));

// Save to file and compare with toPng()
$file = __DIR__ . '/qr_code_class_test.png';
var_dump($qr->save($file, 3, 4));
var_dump(getimagesize($file)[0]);

$png = $qr->toPng(3, 4);
var_dump(is_string($png));
var_dump(str_starts_with($png, "\x89PNG\r\n\x1a\n"));
var_dump($png === file_get_contents($file));

// Custom PNG palette colors and transparent background
$colorPng = $qr->toPng(3, 4, '#112233', null);
var_dump(is_string($colorPng));
var_dump(str_starts_with($colorPng, "\x89PNG\r\n\x1a\n"));
var_dump($colorPng !== $png);
// IHDR color type byte is at offset 25 (3 = palette)
var_dump(ord($colorPng[25]) === 3);
var_dump(str_contains($colorPng, 'PLTE'));
var_dump(str_contains($colorPng, 'tRNS'));
var_dump(qr_save($res, $file, 3, 4, '#112233', '#ffeeaa'));
var_dump(strlen(file_get_contents($file)) > 0);
var_dump($qr->toPng(3, 4, 'not-a-color'));
var_dump($qr->toPng(3, 4, '#000', 'not-a-color'));

// PNG DPI (pHYs chunk)
$dpiPng = $qr->toPng(3, 4, '#000', '#fff', 300);
var_dump(is_string($dpiPng));
var_dump(str_contains($dpiPng, 'pHYs'));
var_dump($qr->toPng(3, 4, '#000', '#fff', 0));

// Stream to output
ob_start();
$ok = $qr->save(null, 3, 4);
$streamed = ob_get_clean();
var_dump($ok);
var_dump($streamed === $png);

// Invalid encode
var_dump(QrCode::encode(''));
var_dump(QrCode::encode('12345', 0, QR_ECLEVEL_L, QR_MODE_NUM) instanceof QrCode);

// Direct instantiation is disallowed
try {
    new QrCode();
    echo "FAIL\n";
} catch (Error $e) {
    echo "PASS\n";
}

// Serialization is disallowed
try {
    serialize($qr);
    echo "FAIL\n";
} catch (Exception $e) {
    echo "PASS\n";
}
?>
--CLEAN--
<?php
@unlink(__DIR__ . '/qr_code_class_test.png');
?>
--EXPECTF--
bool(true)
int(21)
int(21)
int(21)
int(1)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
int(87)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)

Warning: QrCode::toPng(): foreground color must be a hex color (e.g. #000 or #000000) in %s on line %d
bool(false)

Warning: QrCode::toPng(): background color must be a hex color or null in %s on line %d
bool(false)
bool(true)
bool(true)

Warning: QrCode::toPng(): dpi must be between 1 and 100000 in %s on line %d
bool(false)
bool(true)
bool(true)
bool(false)
bool(true)
PASS
PASS
