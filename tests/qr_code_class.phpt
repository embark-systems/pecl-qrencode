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

// Save to file and stream to output
$file = __DIR__ . '/qr_code_class_test.png';
var_dump($qr->save($file, 3, 4));
var_dump(getimagesize($file)[0]);

ob_start();
$ok = $qr->save(null, 3, 4);
$png = ob_get_clean();
var_dump($ok);
var_dump(strlen($png) > 0);
var_dump(str_starts_with($png, "\x89PNG\r\n\x1a\n"));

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
bool(false)
bool(true)
PASS
