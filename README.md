# php-qrencode

A PHP extension that generates QR codes as PNG and SVG images, using
[libqrencode](https://fukuchi.org/works/qrencode/).

[繁體中文](#繁體中文)

## Requirements

- PHP 8.1+. CI tests versions 8.1 to 8.6 (NTS and ZTS).
- libqrencode and libpng, including their development headers

On Debian or Ubuntu:

```bash
sudo apt-get install libqrencode-dev libpng-dev
```

## Installation

With [PIE](https://github.com/php/pie):

```bash
pie install embark-systems/qrencode
```

Or build from source:

```bash
phpize
./configure
make
sudo make install
```

Then enable the extension in `php.ini`:

```ini
extension=qrencode
```

If libqrencode is not in a default location, use
`./configure --with-qrencode=/path/to/prefix`.

## Usage

Object-oriented API (`QrCode`):

```php
<?php
$qr = QrCode::encode('https://example.com/', 0, QR_ECLEVEL_M);
if ($qr !== false) {
    // Save as PNG (supports custom hex colors and null for transparent background)
    $qr->save('qrcode.png', 4, 2, '#111827', '#ffffff');

    // Get PNG or SVG directly as a string
    $png = $qr->toPng(4, 2, '#000', null);
    $svg = $qr->toSvg(4, 2, '#000', null);
}
```

Procedural API (backwards-compatible):

```php
<?php
$qr = qr_encode('test for qrcode');
if ($qr !== false) {
    qr_save($qr, 'qrcode.png');
    $svg = qr_svg($qr);
}
```

To send a PNG image straight to a browser:

```php
<?php
$qr = QrCode::encode('https://example.com/');
if ($qr !== false) {
    header('Content-Type: image/png');
    $qr->save(); // streams PNG directly to output
}
```

Or with the procedural API:

```php
<?php
$qr = qr_encode('test for qrcode');
if ($qr !== false) {
    header('Content-Type: image/png');
    qr_save($qr);
}
```

## Functions & Class

```text
qr_encode(string $text, int $version = 1, int $level = QR_ECLEVEL_L, int $mode = QR_MODE_8, int $casesenstitive = 1): resource|false
qr_save(resource $qrencode): bool
qr_save(resource $qrencode, string $filename): bool
qr_save(resource $qrencode, int $size, int $margin): bool
qr_save(resource $qrencode, string $filename, int $size, int $margin, string $fg = '#000', ?string $bg = '#fff', ?int $dpi = null): bool
qr_svg(resource $qrencode, int $size = 3, int $margin = 4, string $fg = '#000', ?string $bg = '#fff', string $style = 'square', ?string $title = null, bool $responsive = false): string|false

QrCode::encode(string $text, int $version = 1, int $level = QR_ECLEVEL_L, int $mode = QR_MODE_8, bool $caseSensitive = true): QrCode|false
QrCode::encodeOrFail(string $text, int $version = 1, int $level = QR_ECLEVEL_L, int $mode = QR_MODE_8, bool $caseSensitive = true): QrCode
QrCode::encodeMicro(string $text, int $version = 0, int $level = QR_ECLEVEL_L, int $mode = QR_MODE_8, bool $caseSensitive = true): QrCode|false
QrCode::encodeSegments(array $segments, int $version = 0, int $level = QR_ECLEVEL_L): QrCode|false
QrCode::getWidth(): int
QrCode::getVersion(): int
QrCode::getMatrix(): array
QrCode::toAscii(int $margin = 1, bool $invert = false): string|false
QrCode::toSvg(int $size = 3, int $margin = 4, string $fg = '#000', ?string $bg = '#fff', string $style = 'square', ?string $title = null, bool $responsive = false): string|false
QrCode::toPng(int $size = 3, int $margin = 4, string $fg = '#000', ?string $bg = '#fff', ?int $dpi = null): string|false
QrCode::toDataUri(string $format = 'png', int $size = 3, int $margin = 4, string $fg = '#000', ?string $bg = '#fff', string $style = 'square', ?string $title = null, ?int $dpi = null): string|false
QrCode::toStream($stream, int $size = 3, int $margin = 4, string $fg = '#000', ?string $bg = '#fff', ?int $dpi = null): bool
QrCode::save(?string $filename = null, int $size = 3, int $margin = 4, string $fg = '#000', ?string $bg = '#fff', ?int $dpi = null): bool
```

See the [function reference](docs/functions.md) for parameters, constants,
argument restrictions, and examples.

## 繁體中文

這是用 [libqrencode](https://fukuchi.org/works/qrencode/) 產生 QR code PNG 與 SVG 圖片的 PHP extension。

### 系統需求

- PHP 8.1+。CI 測試 8.1 到 8.6 版（NTS 與 ZTS）。
- libqrencode 和 libpng，以及它們的開發標頭檔

Debian 或 Ubuntu 可執行：

```bash
sudo apt-get install libqrencode-dev libpng-dev
```

### 安裝

使用 [PIE](https://github.com/php/pie)：

```bash
pie install embark-systems/qrencode
```

或從原始碼編譯：

```bash
phpize
./configure
make
sudo make install
```

接著在 `php.ini` 啟用 extension：

```ini
extension=qrencode
```

如果 libqrencode 不在預設位置，請使用 `./configure --with-qrencode=/path/to/prefix`。

### 使用方式

物件導向 API（`QrCode`）：

```php
<?php
$qr = QrCode::encode('https://example.com/', 0, QR_ECLEVEL_M);
if ($qr !== false) {
    // 儲存為 PNG（支援自訂十六進位色碼，背景傳入 null 為透明）
    $qr->save('qrcode.png', 4, 2, '#111827', '#ffffff');

    // 直接取得 PNG 或 SVG 字串
    $png = $qr->toPng(4, 2, '#000', null);
    $svg = $qr->toSvg(4, 2, '#000', null);
}
```

函式型 API（向後相容）：

```php
<?php
$qr = qr_encode('test for qrcode');
if ($qr !== false) {
    qr_save($qr, 'qrcode.png');
    $svg = qr_svg($qr);
}
```

直接將 PNG 圖片送到瀏覽器：

```php
<?php
$qr = QrCode::encode('https://example.com/');
if ($qr !== false) {
    header('Content-Type: image/png');
    $qr->save(); // 直接串流輸出 PNG
}
```

或使用函式型 API：

```php
<?php
$qr = qr_encode('test for qrcode');
if ($qr !== false) {
    header('Content-Type: image/png');
    qr_save($qr);
}
```

### 函式與類別

完整簽章請參閱上方的 [Functions & Class](#functions--class)。參數、常數、引數限制和範例請參閱[函式參考](docs/functions.zh-TW.md)。
