--TEST--
qrencode: qr_svg output, colors, and validation
--SKIPIF--
<?php if (!extension_loaded("qrencode")) print "skip"; ?>
--FILE--
<?php
$q = qr_encode('test');
$svg = qr_svg($q);
var_dump(is_string($svg));
var_dump(str_starts_with($svg, '<svg xmlns="http://www.w3.org/2000/svg" width="87" height="87" viewBox="0 0 87 87"'));
var_dump(str_contains($svg, '<rect width="100%" height="100%" fill="#fff"/>'));
var_dump(str_contains($svg, '<path fill="#000" d="M'));
var_dump(str_ends_with($svg, '"/></svg>'));

$svg2 = qr_svg($q, 4, 0);
var_dump(str_starts_with($svg2, '<svg xmlns="http://www.w3.org/2000/svg" width="84" height="84" viewBox="0 0 84 84"'));

// Custom foreground and transparent background
$svg3 = qr_svg($q, 2, 1, '#112233', null);
var_dump(!str_contains($svg3, '<rect'));
var_dump(str_contains($svg3, '<path fill="#112233" d="M'));

// Invalid dimensions and colors
var_dump(qr_svg($q, 0));
var_dump(qr_svg($q, 3, -1));
var_dump(qr_svg($q, 1000001, 0));
var_dump(qr_svg($q, 3, 4, 'red" onclick="alert(1)'));
var_dump(qr_svg($q, 3, 4, '#000', 'invalid'));
?>
--EXPECTF--
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)

Warning: qr_svg(): size must be greater than 0 in %s on line %d
bool(false)

Warning: qr_svg(): margin must not be negative in %s on line %d
bool(false)

Warning: qr_svg(): image width must not exceed 1000000 pixels in %s on line %d
bool(false)

Warning: qr_svg(): foreground color must be a hex color (e.g. #000 or #000000) in %s on line %d
bool(false)

Warning: qr_svg(): background color must be a hex color or null in %s on line %d
bool(false)
