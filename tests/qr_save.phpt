--TEST--
qrencode: qr_save test
--SKIPIF--
<?php if (!extension_loaded("qrencode")) print "skip"; ?>
--FILE--
<?php
$q = qr_encode('test');

qr_save($q, 2);

$file1 = __DIR__ . '/qr_save_test.png';
$file2 = __DIR__ . '/qr_save_test2.png';

qr_save($q, $file1, 3);

ob_start();
qr_save($q);
$content = ob_get_contents();
ob_end_clean();
echo base64_encode($content) . "\n";

ob_start();
qr_save($q, 4, 5);
$content = ob_get_contents();
ob_end_clean();
echo base64_encode($content) . "\n";

qr_save($q, $file1);
$size = filesize($file1);
if ($size == 237) {
    echo "PASS\n";
} else {
    echo "FAIL\n";
}

qr_save($q, $file2, 4, 5);
$size = filesize($file2);
if ($size == 211) {
    echo "PASS\n";
} else {
    echo "FAIL\n";
}
--CLEAN--
<?php
@unlink(__DIR__ . '/qr_save_test.png');
@unlink(__DIR__ . '/qr_save_test2.png');
unset($q);
?>
--EXPECTF--
Warning: qr_save(): should use type string as argument 2 in %s on line %d

Warning: qr_save(): should use type long as argument 2 when pass 3 arguments in %s on line %d
iVBORw0KGgoAAAANSUhEUgAAAFcAAABXAQAAAABZs+TBAAAAtElEQVQ4jc3TsQ3CMBAF0EMU6WABS7fGdVnJWSCGCVjJndeIxAJOl+KU40JBKKyfEq56xS++v2Sy/egvXIlSCUQMPJsmC8mgcxiKxu7Anj/0KEc2HUk/HZr2/sPXW5r2m8u+SdO1o1PxKZBXYcvPx8LAVjQt04WQ53K+yfm+GPAqOnheGNivdjr2yO8duAqy7xl7r2fIOcQ+RGHstO1g2FGma2Fk0yH7FAbs/bd8ZuBf/bW2XweNtloIoiLrAAAAAElFTkSuQmCC
iVBORw0KGgoAAAANSUhEUgAAAHwAAAB8AQAAAACDZekTAAAAmklEQVRIie3UMQ7FIAwDUN/A97+lb8CPw1/KhtOxCAnxhog4arGOhQ9eAAFYUh8x7L2PFIQq2ccIVr9sCMQMvMGj20uodHWmfglejvgx/UuoplwV/a4QKpxSkgs5yOUIIofKxrcqzRgWKU+bRA5+m+OhYvgPuzJCDu6PHVIO/gjZMY1gD5sjqDso5bD/BJ5UDg65iyKG5/pgDD+c+VFPQmXXuAAAAABJRU5ErkJggg==
PASS
PASS
