<?php

/** @generate-class-entries */

/** @return resource|false */
function qr_encode(string $text, ?int $version = 1, ?int $level = QR_ECLEVEL_L, ?int $mode = QR_MODE_8, ?int $casesenstitive = 1) {}

/** @param resource $qrencode */
function qr_save($qrencode, ?string $filename = null, ?int $size = 3, ?int $margin = 4, string $fg = '#000', ?string $bg = '#fff', ?int $dpi = null): bool {}

/** @param resource $qrencode */
function qr_svg($qrencode, int $size = 3, int $margin = 4, string $fg = '#000', ?string $bg = '#fff', string $style = 'square', ?string $title = null, bool $responsive = false): string|false {}

final class QrCode
{
    private function __construct() {}

    public static function encode(
        string $text,
        int $version = 1,
        int $level = QR_ECLEVEL_L,
        int $mode = QR_MODE_8,
        bool $caseSensitive = true
    ): QrCode|false {}

    public static function encodeOrFail(
        string $text,
        int $version = 1,
        int $level = QR_ECLEVEL_L,
        int $mode = QR_MODE_8,
        bool $caseSensitive = true
    ): QrCode {}

    public static function encodeMicro(
        string $text,
        int $version = 0,
        int $level = QR_ECLEVEL_L,
        int $mode = QR_MODE_8,
        bool $caseSensitive = true
    ): QrCode|false {}

    public static function encodeSegments(
        array $segments,
        int $version = 0,
        int $level = QR_ECLEVEL_L
    ): QrCode|false {}

    public function getWidth(): int {}

    public function getVersion(): int {}

    public function getMatrix(): array {}

    public function toAscii(int $margin = 1, bool $invert = false): string|false {}

    public function toSvg(int $size = 3, int $margin = 4, string $fg = '#000', ?string $bg = '#fff', string $style = 'square', ?string $title = null, bool $responsive = false): string|false {}

    public function toPng(int $size = 3, int $margin = 4, string $fg = '#000', ?string $bg = '#fff', ?int $dpi = null): string|false {}

    public function toDataUri(string $format = 'png', int $size = 3, int $margin = 4, string $fg = '#000', ?string $bg = '#fff', string $style = 'square', ?string $title = null, ?int $dpi = null): string|false {}

    /** @param resource $stream */
    public function toStream($stream, int $size = 3, int $margin = 4, string $fg = '#000', ?string $bg = '#fff', ?int $dpi = null): bool {}

    public function save(?string $filename = null, int $size = 3, int $margin = 4, string $fg = '#000', ?string $bg = '#fff', ?int $dpi = null): bool {}
}
