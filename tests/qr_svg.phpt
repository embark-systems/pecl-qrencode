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

// Verify RLE SVG path decodes to the exact same matrix as QrCode::getMatrix()
$qrObj = QrCode::encode('test');
$matrix = $qrObj->getMatrix();
$reconstructed = array_fill(0, 21, array_fill(0, 21, 0));
preg_match('/d="([^"]+)"/', $qrObj->toSvg(1, 0), $m);
preg_match_all('/M(\d+) (\d+)h(\d+)v1H\1z/', $m[1], $runs, PREG_SET_ORDER);
foreach ($runs as $run) {
    $x0 = (int)$run[1];
    $y0 = (int)$run[2];
    $w = (int)$run[3];
    for ($x = $x0; $x < $x0 + $w; $x++) {
        $reconstructed[$y0][$x] = 1;
    }
}
var_dump($reconstructed === $matrix);

// Custom foreground and transparent background
$svg3 = qr_svg($q, 2, 1, '#112233', null);
var_dump(!str_contains($svg3, '<rect'));
var_dump(str_contains($svg3, '<path fill="#112233" d="M'));

// Styles and accessible title (XML-escaped)
$dots = qr_svg($q, 4, 1, '#000', '#fff', 'dots', 'Scan <me> & "enjoy"');
var_dump(str_contains($dots, ' role="img"'));
var_dump(!str_contains($dots, 'crispEdges'));
var_dump(str_contains($dots, '<title>Scan &lt;me&gt; &amp; &quot;enjoy&quot;</title>'));
var_dump(str_contains($dots, '<circle cx="'));

$dotsOdd = qr_svg($q, 3, 0, '#000', '#fff', 'dots');
var_dump(str_contains($dotsOdd, 'r="1.5"'));
$dotsLarge = qr_svg($q, 300, 0, '#000', '#fff', 'dots');
var_dump(str_contains($dotsLarge, 'r="150"'));

$rounded = qr_svg($q, 4, 1, '#000', '#fff', 'rounded');
var_dump(!str_contains($rounded, 'crispEdges'));
var_dump(str_contains($rounded, ' rx="1"/>'));

// Invalid dimensions, colors, and style
var_dump(qr_svg($q, 0));
var_dump(qr_svg($q, 3, -1));
var_dump(qr_svg($q, 1000001, 0));
var_dump(qr_svg($q, 3, 4, 'red" onclick="alert(1)'));
var_dump(qr_svg($q, 3, 4, '#000', 'invalid'));
var_dump(qr_svg($q, 3, 4, '#000', '#fff', 'triangle'));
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
bool(true)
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

Warning: qr_svg(): style must be 'square', 'dots', or 'rounded' in %s on line %d
bool(false)
