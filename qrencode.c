/*
  +----------------------------------------------------------------------+
  | PHP Version 8                                                        |
  +----------------------------------------------------------------------+
  | Copyright (c) 2007 San Tai (vanilla) Hsu                             |
  +----------------------------------------------------------------------+
  | This source file is subject to the BSD license, that is bundled with |
  | this package in the file LICENSE                                     |
  +----------------------------------------------------------------------+
  | Author:  San Tai (vanilla) Hsu <vanilla@FreeBSD.org>                 |
  +----------------------------------------------------------------------+
*/

/**
 * $file qrencode.c
 * @brief source file of php qrencode extension.
 */
#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include "php.h"
#include "ext/standard/info.h"
#include "ext/standard/base64.h"
#include "ext/spl/spl_exceptions.h"
#include "zend_exceptions.h"
#include "php_qrencode.h"
#include "zend_smart_str.h"
#include "qrencode_arginfo.h"
#include <errno.h>
#include <limits.h>
#include <stddef.h>
#include <qrencode.h>
#define PNG_SKIP_SETJMP_CHECK 1
#include <png.h>

#define QR_ZEND_REGISTER_RESOURCE(return_value, result, le_result)  ZVAL_RES(return_value,zend_register_resource(result, le_result))
#define QR_ZEND_FETCH_RESOURCE(rsrc, rsrc_type, passed_id, resource_type_name, resource_type) \
    if (!(rsrc = (rsrc_type)zend_fetch_resource(Z_RES_P(*passed_id), resource_type_name, resource_type))) {\
        RETURN_FALSE;\
    }

/* The largest image width and height that libpng accepts by default. */
#define QR_MAX_IMAGE_WIDTH 1000000

static int le_qr;
static zend_class_entry *qr_ce;
static zend_object_handlers qr_object_handlers;

typedef struct {
    QRcode *c;
} php_qrcode;

typedef struct {
    QRcode *code;
    zend_object std;
} qr_object;

static inline qr_object *qr_obj_from_obj(zend_object *obj) {
    return (qr_object *)((char *)(obj) - offsetof(qr_object, std));
}

#define Z_QRCODE_P(zv) qr_obj_from_obj(Z_OBJ_P(zv))

static void qr_dtor(zend_resource *rsrc);

static zend_object *qr_create_object(zend_class_entry *ce) {
    qr_object *intern = zend_object_alloc(sizeof(qr_object), ce);

    zend_object_std_init(&intern->std, ce);
    object_properties_init(&intern->std, ce);
    intern->std.handlers = &qr_object_handlers;
    return &intern->std;
}

static void qr_free_object(zend_object *object) {
    qr_object *intern = qr_obj_from_obj(object);

    if (intern->code != NULL) {
        QRcode_free(intern->code);
        intern->code = NULL;
    }
    zend_object_std_dtor(&intern->std);
}

static HashTable *qr_get_debug_info(zend_object *object, int *is_temp) {
    qr_object *intern = qr_obj_from_obj(object);
    HashTable *debug_info;

    *is_temp = 1;
    debug_info = zend_new_array(2);
    if (intern->code != NULL) {
        zval zv;
        ZVAL_LONG(&zv, intern->code->version);
        zend_hash_str_update(debug_info, "version", sizeof("version") - 1, &zv);
        ZVAL_LONG(&zv, intern->code->width);
        zend_hash_str_update(debug_info, "width", sizeof("width") - 1, &zv);
    }
    return debug_info;
}

static void qr_png_write_cb(png_structp png_ptr, png_bytep data, png_size_t length) {
    if (php_write(data, length) != length) {
        png_error(png_ptr, "Failed to write PNG output");
    }
}

static void qr_png_write_buf_cb(png_structp png_ptr, png_bytep data, png_size_t length) {
    smart_str *buf = (smart_str *)png_get_io_ptr(png_ptr);
    smart_str_appendl(buf, (const char *)data, length);
}

static void qr_png_write_stream_cb(png_structp png_ptr, png_bytep data, png_size_t length) {
    php_stream *stream = (php_stream *)png_get_io_ptr(png_ptr);
    ssize_t written = php_stream_write(stream, (const char *)data, length);
    if (written < 0 || (size_t)written != length) {
        png_error(png_ptr, "Failed to write PNG to stream");
    }
}

static void qr_png_flush_cb(png_structp png_ptr) {
    (void)png_ptr;
}

static int qr_validate_filename(zval *arg) {
    if (Z_TYPE_P(arg) != IS_STRING) {
        php_error_docref(NULL, E_WARNING,
                "should use type string as argument 2");
        return FAILURE;
    }
    if (Z_STRLEN_P(arg) != strlen(Z_STRVAL_P(arg))) {
        php_error_docref(NULL, E_WARNING,
                "filename must not contain null bytes");
        return FAILURE;
    }
    return SUCCESS;
}

static int qr_validate_dimensions(int qr_width, zend_long size, zend_long margin) {
    if (size < 1) {
        php_error_docref(NULL, E_WARNING,
                "size must be greater than 0");
        return FAILURE;
    }
    if (margin < 0) {
        php_error_docref(NULL, E_WARNING,
                "margin must not be negative");
        return FAILURE;
    }
    /* The order of these checks keeps the arithmetic from overflowing. */
    if (size > QR_MAX_IMAGE_WIDTH || margin > QR_MAX_IMAGE_WIDTH
            || qr_width + margin * 2 > QR_MAX_IMAGE_WIDTH / size) {
        php_error_docref(NULL, E_WARNING,
                "image width must not exceed %d pixels", QR_MAX_IMAGE_WIDTH);
        return FAILURE;
    }
    return SUCCESS;
}

static int qr_hex_val(unsigned char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static int qr_parse_hex_color(const char *s, size_t len,
        unsigned char *r, unsigned char *g, unsigned char *b, unsigned char *a) {
    int h[8];
    size_t i;

    if ((len != 4 && len != 5 && len != 7 && len != 9) || s[0] != '#') {
        return 0;
    }
    for (i = 1; i < len; i++) {
        h[i - 1] = qr_hex_val((unsigned char)s[i]);
        if (h[i - 1] < 0) {
            return 0;
        }
    }

    if (len == 4 || len == 5) {
        *r = (unsigned char)(h[0] * 17);
        *g = (unsigned char)(h[1] * 17);
        *b = (unsigned char)(h[2] * 17);
        *a = (len == 5) ? (unsigned char)(h[3] * 17) : 255;
    } else {
        *r = (unsigned char)((h[0] << 4) | h[1]);
        *g = (unsigned char)((h[2] << 4) | h[3]);
        *b = (unsigned char)((h[4] << 4) | h[5]);
        *a = (len == 9) ? (unsigned char)((h[6] << 4) | h[7]) : 255;
    }
    return 1;
}

static int qr_is_valid_hex_color(const char *s, size_t len) {
    unsigned char r, g, b, a;
    return qr_parse_hex_color(s, len, &r, &g, &b, &a);
}

static void qr_append_xml_escaped(smart_str *out, const char *s, size_t len) {
    size_t i;

    for (i = 0; i < len; i++) {
        switch (s[i]) {
            case '&':
                smart_str_appends(out, "&amp;");
                break;
            case '<':
                smart_str_appends(out, "&lt;");
                break;
            case '>':
                smart_str_appends(out, "&gt;");
                break;
            case '"':
                smart_str_appends(out, "&quot;");
                break;
            case '\'':
                smart_str_appends(out, "&apos;");
                break;
            default:
                smart_str_appendc(out, s[i]);
                break;
        }
    }
}

static QRcode *qr_encode_micro_internal(const char *text, size_t text_len,
        zend_long version, zend_long level, zend_long mode, int casesensitive) {
    QRcode *code = NULL;

    if (text_len == 0 || text_len > INT_MAX
            || version < 0 || version > MQRSPEC_VERSION_MAX
            || level < QR_ECLEVEL_L || level > QR_ECLEVEL_H) {
        return NULL;
    }

    /* libqrencode requires an explicit Micro QR version (1..4); try smallest first. */
    if (version == 0) {
        zend_long v;
        for (v = 1; v <= MQRSPEC_VERSION_MAX; v++) {
            code = qr_encode_micro_internal(text, text_len, v, level, mode, casesensitive);
            if (code != NULL) {
                return code;
            }
        }
        return NULL;
    }

    if (mode == QR_MODE_8) {
        code = QRcode_encodeDataMQR((int)text_len, (const unsigned char *)text,
                (int)version, (QRecLevel)level);
    } else if (mode == QR_MODE_NUM || mode == QR_MODE_AN) {
        QRinput *input = QRinput_newMQR((int)version, (QRecLevel)level);
        if (input != NULL) {
            if (QRinput_append(input, (QRencodeMode)mode, (int)text_len,
                        (const unsigned char *)text) == 0) {
                code = QRcode_encodeInput(input);
            }
            QRinput_free(input);
        }
    } else if (mode == QR_MODE_KANJI) {
        code = QRcode_encodeStringMQR(text, (int)version, (QRecLevel)level,
                (QRencodeMode)mode, casesensitive != 0);
    }

    return code;
}

static QRcode *qr_encode_internal(const char *text, size_t text_len,
        zend_long version, zend_long level, zend_long mode, int casesensitive) {
    QRcode *code = NULL;

    if (text_len == 0 || text_len > INT_MAX
            || version < 0 || version > QRSPEC_VERSION_MAX
            || level < QR_ECLEVEL_L || level > QR_ECLEVEL_H) {
        return NULL;
    }

    if (mode == QR_MODE_8) {
        code = QRcode_encodeData((int)text_len, (const unsigned char *)text,
                (int)version, (QRecLevel)level);
    } else if (mode == QR_MODE_NUM || mode == QR_MODE_AN) {
        QRinput *input = QRinput_new2((int)version, (QRecLevel)level);
        if (input != NULL) {
            if (QRinput_append(input, (QRencodeMode)mode, (int)text_len,
                        (const unsigned char *)text) == 0) {
                code = QRcode_encodeInput(input);
            }
            QRinput_free(input);
        }
    } else if (mode == QR_MODE_KANJI) {
        code = QRcode_encodeString(text, (int)version, (QRecLevel)level,
                (QRencodeMode)mode, casesensitive != 0);
    }

    return code;
}

static int qr_write_png_ex(const QRcode *code, const char *filename,
        smart_str *out_buf, php_stream *out_stream,
        zend_long size, zend_long margin,
        const char *fg, size_t fg_len, const char *bg, size_t bg_len,
        zend_long dpi, int has_dpi) {
    FILE *volatile fp = NULL;
    png_structp png_ptr = NULL;
    png_infop info_ptr = NULL;
    unsigned char *volatile row = NULL;
    unsigned char *p, *q;
    unsigned char fg_r = 0, fg_g = 0, fg_b = 0, fg_a = 255;
    unsigned char bg_r = 255, bg_g = 255, bg_b = 255, bg_a = 255;
    volatile int use_palette = 0;
    int x, y, xx, yy, bit;
    int realwidth;
    size_t row_bytes;

    if (qr_validate_dimensions(code->width, size, margin) == FAILURE) {
        return FAILURE;
    }

    if (has_dpi && (dpi < 1 || dpi > 100000)) {
        php_error_docref(NULL, E_WARNING,
                "dpi must be between 1 and 100000");
        return FAILURE;
    }

    if (!qr_parse_hex_color(fg, fg_len, &fg_r, &fg_g, &fg_b, &fg_a)) {
        php_error_docref(NULL, E_WARNING,
                "foreground color must be a hex color (e.g. #000 or #000000)");
        return FAILURE;
    }

    if (bg != NULL && !qr_parse_hex_color(bg, bg_len, &bg_r, &bg_g, &bg_b, &bg_a)) {
        php_error_docref(NULL, E_WARNING,
                "background color must be a hex color or null");
        return FAILURE;
    }

    /* Keep 1-bit grayscale output for default black-on-white for byte-level compatibility. */
    if (!(fg_r == 0 && fg_g == 0 && fg_b == 0 && fg_a == 255
            && bg != NULL && bg_r == 255 && bg_g == 255 && bg_b == 255 && bg_a == 255)) {
        use_palette = 1;
    }

    if (filename) {
        if (php_check_open_basedir(filename)) {
            return FAILURE;
        }
        fp = VCWD_FOPEN(filename, "wb");
        if (!fp) {
            php_error_docref(NULL, E_WARNING,
                    "Unable to open '%s' for writing.", filename);
            return FAILURE;
        }
    }

    realwidth = (code->width + (int)margin * 2) * (int)size;
    row_bytes = (realwidth + 7) / 8;
    row = (unsigned char *)emalloc(row_bytes);

    png_ptr = png_create_write_struct(PNG_LIBPNG_VER_STRING,
            NULL, NULL, NULL);
    if (png_ptr == NULL) {
        php_error_docref(NULL, E_WARNING,
                "Failed to initialize PNG writer.");
        goto cleanup;
    }

    info_ptr = png_create_info_struct(png_ptr);
    if (info_ptr == NULL) {
        php_error_docref(NULL, E_WARNING,
                "Failed to initialize PNG writer.");
        goto cleanup;
    }

    if (setjmp(png_jmpbuf(png_ptr))) {
        php_error_docref(NULL, E_WARNING,
                "Failed to write PNG image.");
        goto cleanup;
    }

    if (fp) {
        png_init_io(png_ptr, fp);
    } else if (out_stream) {
        png_set_write_fn(png_ptr, out_stream, qr_png_write_stream_cb, qr_png_flush_cb);
    } else if (out_buf) {
        png_set_write_fn(png_ptr, out_buf, qr_png_write_buf_cb, qr_png_flush_cb);
    } else {
        png_set_write_fn(png_ptr, NULL, qr_png_write_cb, qr_png_flush_cb);
    }

    if (use_palette) {
        png_color palette[2];
        palette[0].red = bg_r;
        palette[0].green = bg_g;
        palette[0].blue = bg_b;
        palette[1].red = fg_r;
        palette[1].green = fg_g;
        palette[1].blue = fg_b;

        png_set_IHDR(png_ptr, info_ptr, realwidth, realwidth, 1,
                PNG_COLOR_TYPE_PALETTE, PNG_INTERLACE_NONE,
                PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);
        png_set_PLTE(png_ptr, info_ptr, palette, 2);

        if (bg == NULL || bg_a < 255 || fg_a < 255) {
            png_byte trans[2];
            trans[0] = (bg == NULL) ? 0 : bg_a;
            trans[1] = fg_a;
            png_set_tRNS(png_ptr, info_ptr, trans, (fg_a < 255) ? 2 : 1, NULL);
        }
    } else {
        png_set_IHDR(png_ptr, info_ptr, realwidth, realwidth, 1,
                PNG_COLOR_TYPE_GRAY, PNG_INTERLACE_NONE,
                PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);
    }

    if (has_dpi) {
        png_uint_32 ppm = (png_uint_32)((double)dpi * 39.37007874 + 0.5);
        png_set_pHYs(png_ptr, info_ptr, ppm, ppm, PNG_RESOLUTION_METER);
    }

    png_write_info(png_ptr, info_ptr);

    memset(row, use_palette ? 0x00 : 0xff, row_bytes);
    for (y = 0; y < (int)margin * (int)size; y++)
        png_write_row(png_ptr, row);

    p = code->data;
    for (y = 0; y < code->width; y++) {
        memset(row, use_palette ? 0x00 : 0xff, row_bytes);
        q = row;
        q += (int)margin * (int)size / 8;
        bit = 7 - ((int)margin * (int)size % 8);
        for (x = 0; x < code->width; x++) {
            for (xx = 0; xx < (int)size; xx++) {
                if (use_palette) {
                    *q |= (*p & 1) << bit;
                } else {
                    *q ^= (*p & 1) << bit;
                }
                bit--;
                if (bit < 0) {
                    q++;
                    bit = 7;
                }
            }
            p++;
        }

        for (yy = 0; yy < (int)size; yy++)
            png_write_row(png_ptr, row);
    }

    memset(row, use_palette ? 0x00 : 0xff, row_bytes);
    for (y = 0; y < (int)margin * (int)size; y++)
        png_write_row(png_ptr, row);

    png_write_end(png_ptr, info_ptr);
    png_destroy_write_struct(&png_ptr, &info_ptr);

    efree(row);
    row = NULL;

    if (fp) {
        int flush_err = fflush(fp);
        int close_err = fclose(fp);
        fp = NULL;
        if (flush_err != 0 || close_err != 0) {
            php_error_docref(NULL, E_WARNING,
                    "Failed to write PNG image.");
            return FAILURE;
        }
    }

    return SUCCESS;

cleanup:
    if (png_ptr) {
        png_destroy_write_struct(&png_ptr, info_ptr ? &info_ptr : NULL);
    }
    if (row) {
        efree(row);
    }
    if (fp) {
        fclose(fp);
    }
    if (out_buf) {
        smart_str_free(out_buf);
    }
    return FAILURE;
}

static void qr_append_fixed_fraction(smart_str *out, zend_long numer, zend_long denom) {
    zend_long whole = numer / denom;
    zend_long rem = numer % denom;

    smart_str_append_long(out, whole);
    if (denom == 2) {
        if (rem == 1) {
            smart_str_appends(out, ".5");
        }
    } else if (denom == 4) {
        if (rem == 1) {
            smart_str_appends(out, ".25");
        } else if (rem == 2) {
            smart_str_appends(out, ".5");
        } else if (rem == 3) {
            smart_str_appends(out, ".75");
        }
    }
}

static zend_string *qr_render_svg(const QRcode *code, zend_long size, zend_long margin,
        const char *fg, size_t fg_len, const char *bg, size_t bg_len,
        const char *style, size_t style_len,
        const char *title, size_t title_len, int responsive) {
    zend_long width, realwidth, x, y;
    unsigned char *p;
    smart_str svg = {0};
    int is_square = (style_len == sizeof("square") - 1 && memcmp(style, "square", style_len) == 0);
    int is_dots = (style_len == sizeof("dots") - 1 && memcmp(style, "dots", style_len) == 0);
    int is_rounded = (style_len == sizeof("rounded") - 1 && memcmp(style, "rounded", style_len) == 0);

    if (qr_validate_dimensions(code->width, size, margin) == FAILURE) {
        return NULL;
    }

    if (!qr_is_valid_hex_color(fg, fg_len)) {
        php_error_docref(NULL, E_WARNING,
                "foreground color must be a hex color (e.g. #000 or #000000)");
        return NULL;
    }

    if (bg != NULL && !qr_is_valid_hex_color(bg, bg_len)) {
        php_error_docref(NULL, E_WARNING,
                "background color must be a hex color or null");
        return NULL;
    }

    if (!is_square && !is_dots && !is_rounded) {
        php_error_docref(NULL, E_WARNING,
                "style must be 'square', 'dots', or 'rounded'");
        return NULL;
    }

    width = code->width;
    realwidth = (width + margin * 2) * size;

    smart_str_appends(&svg, "<svg xmlns=\"http://www.w3.org/2000/svg\"");
    if (!responsive) {
        smart_str_appends(&svg, " width=\"");
        smart_str_append_long(&svg, realwidth);
        smart_str_appends(&svg, "\" height=\"");
        smart_str_append_long(&svg, realwidth);
        smart_str_appendc(&svg, '"');
    }
    smart_str_appends(&svg, " viewBox=\"0 0 ");
    smart_str_append_long(&svg, realwidth);
    smart_str_appendc(&svg, ' ');
    smart_str_append_long(&svg, realwidth);
    smart_str_appendc(&svg, '"');

    if (is_square) {
        smart_str_appends(&svg, " shape-rendering=\"crispEdges\"");
    }

    if (title != NULL && title_len > 0) {
        smart_str_appends(&svg, " role=\"img\"");
    }
    smart_str_appendc(&svg, '>');

    if (title != NULL && title_len > 0) {
        smart_str_appends(&svg, "<title>");
        qr_append_xml_escaped(&svg, title, title_len);
        smart_str_appends(&svg, "</title>");
    }

    if (bg != NULL) {
        smart_str_appends(&svg, "<rect width=\"100%\" height=\"100%\" fill=\"");
        smart_str_appendl(&svg, bg, bg_len);
        smart_str_appends(&svg, "\"/>");
    }

    p = code->data;
    if (is_square) {
        smart_str_appends(&svg, "<path fill=\"");
        smart_str_appendl(&svg, fg, fg_len);
        smart_str_appends(&svg, "\" d=\"");

        /* Merge consecutive dark modules per row to reduce SVG path size. */
        for (y = 0; y < width; y++) {
            zend_long py = (y + margin) * size;
            x = 0;
            while (x < width) {
                if (p[x] & 1) {
                    zend_long run_start = x;
                    while (x < width && (p[x] & 1)) {
                        x++;
                    }
                    zend_long px = (run_start + margin) * size;
                    zend_long run_w = (x - run_start) * size;
                    smart_str_appendc(&svg, 'M');
                    smart_str_append_long(&svg, px);
                    smart_str_appendc(&svg, ' ');
                    smart_str_append_long(&svg, py);
                    smart_str_appendc(&svg, 'h');
                    smart_str_append_long(&svg, run_w);
                    smart_str_appendc(&svg, 'v');
                    smart_str_append_long(&svg, size);
                    smart_str_appendc(&svg, 'H');
                    smart_str_append_long(&svg, px);
                    smart_str_appendc(&svg, 'z');
                } else {
                    x++;
                }
            }
            p += width;
        }
        smart_str_appends(&svg, "\"/></svg>");
    } else if (is_dots) {
        smart_str_appends(&svg, "<g fill=\"");
        smart_str_appendl(&svg, fg, fg_len);
        smart_str_appends(&svg, "\">");
        for (y = 0; y < width; y++) {
            zend_long cy_num = ((y + margin) * size) * 2 + size;
            for (x = 0; x < width; x++) {
                if (*p & 1) {
                    zend_long cx_num = ((x + margin) * size) * 2 + size;
                    smart_str_appends(&svg, "<circle cx=\"");
                    qr_append_fixed_fraction(&svg, cx_num, 2);
                    smart_str_appends(&svg, "\" cy=\"");
                    qr_append_fixed_fraction(&svg, cy_num, 2);
                    smart_str_appends(&svg, "\" r=\"");
                    qr_append_fixed_fraction(&svg, size, 2);
                    smart_str_appends(&svg, "\"/>");
                }
                p++;
            }
        }
        smart_str_appends(&svg, "</g></svg>");
    } else {
        smart_str_appends(&svg, "<g fill=\"");
        smart_str_appendl(&svg, fg, fg_len);
        smart_str_appends(&svg, "\">");
        for (y = 0; y < width; y++) {
            zend_long py = (y + margin) * size;
            for (x = 0; x < width; x++) {
                if (*p & 1) {
                    zend_long px = (x + margin) * size;
                    smart_str_appends(&svg, "<rect x=\"");
                    smart_str_append_long(&svg, px);
                    smart_str_appends(&svg, "\" y=\"");
                    smart_str_append_long(&svg, py);
                    smart_str_appends(&svg, "\" width=\"");
                    smart_str_append_long(&svg, size);
                    smart_str_appends(&svg, "\" height=\"");
                    smart_str_append_long(&svg, size);
                    smart_str_appends(&svg, "\" rx=\"");
                    qr_append_fixed_fraction(&svg, size, 4);
                    smart_str_appends(&svg, "\"/>");
                }
                p++;
            }
        }
        smart_str_appends(&svg, "</g></svg>");
    }

    smart_str_0(&svg);
    return svg.s;
}

static QRcode *qr_object_get_code(zval *zv) {
    qr_object *intern = Z_QRCODE_P(zv);
    if (intern->code == NULL) {
        zend_throw_error(NULL, "QrCode object is not initialized");
        return NULL;
    }
    return intern->code;
}

zend_module_entry qrencode_module_entry = {
    STANDARD_MODULE_HEADER,
    "qrencode",
    ext_functions,
    PHP_MINIT(qrencode),
    PHP_MSHUTDOWN(qrencode),
    NULL,
    NULL,
    PHP_MINFO(qrencode),
    PHP_QRENCODE_VERSION,
    STANDARD_MODULE_PROPERTIES
};

#ifdef COMPILE_DL_QRENCODE
ZEND_GET_MODULE(qrencode)
#endif

PHP_MINIT_FUNCTION(qrencode) {
    le_qr = zend_register_list_destructors_ex(qr_dtor, NULL,
            "qr", module_number);

    qr_ce = register_class_QrCode();
    qr_ce->ce_flags |= ZEND_ACC_NOT_SERIALIZABLE;
    qr_ce->create_object = qr_create_object;
    memcpy(&qr_object_handlers, &std_object_handlers, sizeof(zend_object_handlers));
    qr_object_handlers.offset = offsetof(qr_object, std);
    qr_object_handlers.free_obj = qr_free_object;
    qr_object_handlers.clone_obj = NULL;
    qr_object_handlers.get_debug_info = qr_get_debug_info;

    REGISTER_LONG_CONSTANT("QR_MODE_NUL",
            QR_MODE_NUL, CONST_CS | CONST_PERSISTENT);
    REGISTER_LONG_CONSTANT("QR_MODE_NUM",
            QR_MODE_NUM, CONST_CS | CONST_PERSISTENT);
    REGISTER_LONG_CONSTANT("QR_MODE_AN",
            QR_MODE_AN, CONST_CS | CONST_PERSISTENT);
    REGISTER_LONG_CONSTANT("QR_MODE_8",
            QR_MODE_8, CONST_CS | CONST_PERSISTENT);
    REGISTER_LONG_CONSTANT("QR_MODE_KANJI",
            QR_MODE_KANJI, CONST_CS | CONST_PERSISTENT);
    REGISTER_LONG_CONSTANT("QR_ECLEVEL_L",
            QR_ECLEVEL_L, CONST_CS | CONST_PERSISTENT);
    REGISTER_LONG_CONSTANT("QR_ECLEVEL_M",
            QR_ECLEVEL_M, CONST_CS | CONST_PERSISTENT);
    REGISTER_LONG_CONSTANT("QR_ECLEVEL_Q",
            QR_ECLEVEL_Q, CONST_CS | CONST_PERSISTENT);
    REGISTER_LONG_CONSTANT("QR_ECLEVEL_H",
            QR_ECLEVEL_H, CONST_CS | CONST_PERSISTENT);
    return SUCCESS;
}

PHP_MSHUTDOWN_FUNCTION(qrencode) {
    return SUCCESS;
}

PHP_MINFO_FUNCTION(qrencode) {
    php_info_print_table_start();
    php_info_print_table_header(2, "qrencode support", "enabled");
    php_info_print_table_row(2, "extension version", PHP_QRENCODE_VERSION);
    php_info_print_table_row(2, "libqrencode version", QRcode_APIVersionString());
    php_info_print_table_row(2, "libpng version", PNG_LIBPNG_VER_STRING);
    php_info_print_table_end();
}

/* {{{ resource qr_encode (string text, [int version, int level, int mode, int casesensitive]); */
PHP_FUNCTION(qr_encode) {
    php_qrcode *qr = NULL;
    QRcode *code = NULL;
    zend_long version = 1, level = QR_ECLEVEL_L, mode = QR_MODE_8, casesensitive = 1;
    char *text;
    size_t text_len;

    if (zend_parse_parameters(ZEND_NUM_ARGS(), "s|llll",
                &text, &text_len, &version, &level, &mode,
                &casesensitive) == FAILURE)
        RETURN_FALSE;

    code = qr_encode_internal(text, text_len, version, level, mode, casesensitive != 0);
    if (code == NULL) {
        RETURN_FALSE;
    }

    qr = (php_qrcode *)emalloc(sizeof(php_qrcode));
    qr->c = code;
    QR_ZEND_REGISTER_RESOURCE(return_value, qr, le_qr);
}
/* }}} */

/* {{{ bool qr_save (resource link, [string filename, int size, int margin, string fg, ?string bg, ?int dpi]); */
PHP_FUNCTION(qr_save) {
    zval *link = NULL, *arg2 = NULL, *arg3 = NULL, *arg4 = NULL, *arg5 = NULL, *arg6 = NULL, *arg7 = NULL;
    zend_long size = 3, margin = 4, dpi = 0;
    int has_dpi = 0;
    int argc;
    const char *filename = NULL;
    const char *fg = "#000", *bg = "#fff";
    size_t fg_len = sizeof("#000") - 1, bg_len = sizeof("#fff") - 1;
    php_qrcode *qr = NULL;

    argc = ZEND_NUM_ARGS();

    if (zend_parse_parameters(argc, "r|zzzzzz",
                &link, &arg2, &arg3, &arg4, &arg5, &arg6, &arg7) == FAILURE)
        RETURN_FALSE;

    if (!link) {
        RETURN_FALSE;
    }

    QR_ZEND_FETCH_RESOURCE(qr, php_qrcode *, &link, "qr handle", le_qr);

    // Validate every argument before opening the output, so that an invalid
    // call cannot truncate an existing file.
    switch (argc) {
        case 7:
            if (Z_TYPE_P(arg7) == IS_LONG) {
                dpi = Z_LVAL_P(arg7);
                has_dpi = 1;
            } else if (Z_TYPE_P(arg7) != IS_NULL) {
                php_error_docref(NULL, E_WARNING,
                        "dpi must be an integer or null");
                RETURN_FALSE;
            }
            /* fallthrough */
        case 6:
            if (Z_TYPE_P(arg6) == IS_NULL) {
                bg = NULL;
                bg_len = 0;
            } else if (Z_TYPE_P(arg6) == IS_STRING) {
                bg = Z_STRVAL_P(arg6);
                bg_len = Z_STRLEN_P(arg6);
            } else {
                php_error_docref(NULL, E_WARNING,
                        "background color must be a hex color or null");
                RETURN_FALSE;
            }
            /* fallthrough */
        case 5:
            if (Z_TYPE_P(arg5) != IS_STRING) {
                php_error_docref(NULL, E_WARNING,
                        "foreground color must be a hex color (e.g. #000 or #000000)");
                RETURN_FALSE;
            }
            fg = Z_STRVAL_P(arg5);
            fg_len = Z_STRLEN_P(arg5);
            /* fallthrough */
        case 4:
            // qr_save(resource $link, string $fn, int $size, int $margin);
            if (qr_validate_filename(arg2) == FAILURE) {
                RETURN_FALSE;
            }
            if (Z_TYPE_P(arg3) != IS_LONG || Z_TYPE_P(arg4) != IS_LONG) {
                php_error_docref(NULL, E_WARNING,
                        "should use type long as arguments 3 and 4 when pass 4 arguments");
                RETURN_FALSE;
            }
            filename = Z_STRVAL_P(arg2);
            size = Z_LVAL_P(arg3);
            margin = Z_LVAL_P(arg4);
            break;

        case 3:
            // qr_save(resource $link, int $size, int $margin);
            if (Z_TYPE_P(arg2) != IS_LONG) {
                php_error_docref(NULL, E_WARNING,
                        "should use type long as argument 2 when pass 3 arguments");
                RETURN_FALSE;
            }
            if (Z_TYPE_P(arg3) != IS_LONG) {
                php_error_docref(NULL, E_WARNING,
                        "should use type long as argument 3 when pass 3 arguments");
                RETURN_FALSE;
            }
            size = Z_LVAL_P(arg2);
            margin = Z_LVAL_P(arg3);
            break;

        case 2:
            // qr_save(resource $link, string $fn);
            if (qr_validate_filename(arg2) == FAILURE) {
                RETURN_FALSE;
            }
            filename = Z_STRVAL_P(arg2);
            break;

        case 1:
            // qr_save(resource $link);
            break;

        case 0:
        default:
            RETURN_FALSE;
    }

    RETURN_BOOL(qr_write_png_ex(qr->c, filename, NULL, NULL, size, margin, fg, fg_len, bg, bg_len, dpi, has_dpi) == SUCCESS);
}
/* }}} */

/* {{{ string|false qr_svg (resource link, [int size, int margin, string fg, ?string bg, string style, ?string title, bool responsive]); */
PHP_FUNCTION(qr_svg) {
    zval *link = NULL;
    zend_long size = 3, margin = 4;
    char *fg = "#000", *bg = "#fff", *style = "square", *title = NULL;
    size_t fg_len = sizeof("#000") - 1, bg_len = sizeof("#fff") - 1;
    size_t style_len = sizeof("square") - 1, title_len = 0;
    zend_bool responsive = 0;
    php_qrcode *qr = NULL;
    zend_string *svg;

    if (zend_parse_parameters(ZEND_NUM_ARGS(), "r|llss!ss!b",
                &link, &size, &margin, &fg, &fg_len, &bg, &bg_len,
                &style, &style_len, &title, &title_len, &responsive) == FAILURE) {
        RETURN_FALSE;
    }

    QR_ZEND_FETCH_RESOURCE(qr, php_qrcode *, &link, "qr handle", le_qr);

    if (bg == NULL) {
        bg_len = 0;
    }
    if (title == NULL) {
        title_len = 0;
    }

    svg = qr_render_svg(qr->c, size, margin, fg, fg_len, bg, bg_len, style, style_len, title, title_len, responsive);
    if (svg == NULL) {
        RETURN_FALSE;
    }

    RETURN_STR(svg);
}
/* }}} */

ZEND_METHOD(QrCode, __construct) {
}

ZEND_METHOD(QrCode, encode) {
    char *text;
    size_t text_len;
    zend_long version = 1, level = QR_ECLEVEL_L, mode = QR_MODE_8;
    zend_bool case_sensitive = 1;
    QRcode *code;

    if (zend_parse_parameters(ZEND_NUM_ARGS(), "s|lllb",
                &text, &text_len, &version, &level, &mode, &case_sensitive) == FAILURE) {
        RETURN_FALSE;
    }

    code = qr_encode_internal(text, text_len, version, level, mode, case_sensitive);
    if (code == NULL) {
        RETURN_FALSE;
    }

    object_init_ex(return_value, qr_ce);
    Z_QRCODE_P(return_value)->code = code;
}

ZEND_METHOD(QrCode, encodeOrFail) {
    char *text;
    size_t text_len;
    zend_long version = 1, level = QR_ECLEVEL_L, mode = QR_MODE_8;
    zend_bool case_sensitive = 1;
    QRcode *code;

    if (zend_parse_parameters(ZEND_NUM_ARGS(), "s|lllb",
                &text, &text_len, &version, &level, &mode, &case_sensitive) == FAILURE) {
        RETURN_THROWS();
    }

    if (text_len == 0) {
        zend_argument_value_error(1, "must not be empty");
        RETURN_THROWS();
    }
    if (text_len > INT_MAX) {
        zend_argument_value_error(1, "is too long to encode");
        RETURN_THROWS();
    }
    if (version < 0 || version > QRSPEC_VERSION_MAX) {
        zend_argument_value_error(2, "must be between 0 and %d", QRSPEC_VERSION_MAX);
        RETURN_THROWS();
    }
    if (level < QR_ECLEVEL_L || level > QR_ECLEVEL_H) {
        zend_argument_value_error(3, "must be a valid QR_ECLEVEL_* constant");
        RETURN_THROWS();
    }
    if (mode != QR_MODE_NUM && mode != QR_MODE_AN && mode != QR_MODE_8 && mode != QR_MODE_KANJI) {
        zend_argument_value_error(4, "must be QR_MODE_NUM, QR_MODE_AN, QR_MODE_8, or QR_MODE_KANJI");
        RETURN_THROWS();
    }

    errno = 0;
    code = qr_encode_internal(text, text_len, version, level, mode, case_sensitive);
    if (code == NULL) {
        if (errno == ERANGE) {
            zend_value_error("Data is too long for the selected QR code version and error correction level");
        } else if (errno == ENOMEM) {
            zend_throw_exception(spl_ce_RuntimeException, "Out of memory while encoding QR code", 0);
        } else {
            zend_value_error("Unable to encode text with the given mode, version, and error correction level");
        }
        RETURN_THROWS();
    }

    object_init_ex(return_value, qr_ce);
    Z_QRCODE_P(return_value)->code = code;
}

ZEND_METHOD(QrCode, encodeMicro) {
    char *text;
    size_t text_len;
    zend_long version = 0, level = QR_ECLEVEL_L, mode = QR_MODE_8;
    zend_bool case_sensitive = 1;
    QRcode *code;

    if (zend_parse_parameters(ZEND_NUM_ARGS(), "s|lllb",
                &text, &text_len, &version, &level, &mode, &case_sensitive) == FAILURE) {
        RETURN_FALSE;
    }

    code = qr_encode_micro_internal(text, text_len, version, level, mode, case_sensitive);
    if (code == NULL) {
        RETURN_FALSE;
    }

    object_init_ex(return_value, qr_ce);
    Z_QRCODE_P(return_value)->code = code;
}

ZEND_METHOD(QrCode, encodeSegments) {
    HashTable *segments;
    zend_long version = 0, level = QR_ECLEVEL_L;
    zval *entry;
    QRinput *input;
    QRcode *code;

    if (zend_parse_parameters(ZEND_NUM_ARGS(), "h|ll",
                &segments, &version, &level) == FAILURE) {
        RETURN_FALSE;
    }

    if (zend_hash_num_elements(segments) == 0
            || version < 0 || version > QRSPEC_VERSION_MAX
            || level < QR_ECLEVEL_L || level > QR_ECLEVEL_H) {
        RETURN_FALSE;
    }

    input = QRinput_new2((int)version, (QRecLevel)level);
    if (input == NULL) {
        RETURN_FALSE;
    }

    ZEND_HASH_FOREACH_VAL(segments, entry) {
        zval *zmode, *zdata;
        zend_long mode;
        const char *data;
        size_t data_len;

        if (Z_TYPE_P(entry) != IS_ARRAY) {
            php_error_docref(NULL, E_WARNING,
                    "each segment must be an array with 'mode' and 'data' keys");
            QRinput_free(input);
            RETURN_FALSE;
        }

        zmode = zend_hash_str_find(Z_ARRVAL_P(entry), "mode", sizeof("mode") - 1);
        zdata = zend_hash_str_find(Z_ARRVAL_P(entry), "data", sizeof("data") - 1);
        if (zmode == NULL || zdata == NULL
                || Z_TYPE_P(zmode) != IS_LONG || Z_TYPE_P(zdata) != IS_STRING) {
            php_error_docref(NULL, E_WARNING,
                    "each segment must contain integer 'mode' and string 'data'");
            QRinput_free(input);
            RETURN_FALSE;
        }

        mode = Z_LVAL_P(zmode);
        data = Z_STRVAL_P(zdata);
        data_len = Z_STRLEN_P(zdata);

        if (data_len == 0 || data_len > INT_MAX
                || (mode != QR_MODE_NUM && mode != QR_MODE_AN
                    && mode != QR_MODE_8 && mode != QR_MODE_KANJI)) {
            QRinput_free(input);
            RETURN_FALSE;
        }

        if (QRinput_append(input, (QRencodeMode)mode, (int)data_len,
                    (const unsigned char *)data) != 0) {
            QRinput_free(input);
            RETURN_FALSE;
        }
    } ZEND_HASH_FOREACH_END();

    code = QRcode_encodeInput(input);
    QRinput_free(input);
    if (code == NULL) {
        RETURN_FALSE;
    }

    object_init_ex(return_value, qr_ce);
    Z_QRCODE_P(return_value)->code = code;
}

ZEND_METHOD(QrCode, getWidth) {
    QRcode *code;

    ZEND_PARSE_PARAMETERS_NONE();

    code = qr_object_get_code(ZEND_THIS);
    if (code == NULL) {
        RETURN_THROWS();
    }

    RETURN_LONG(code->width);
}

ZEND_METHOD(QrCode, getVersion) {
    QRcode *code;

    ZEND_PARSE_PARAMETERS_NONE();

    code = qr_object_get_code(ZEND_THIS);
    if (code == NULL) {
        RETURN_THROWS();
    }

    RETURN_LONG(code->version);
}

ZEND_METHOD(QrCode, getMatrix) {
    QRcode *code;
    int x, y;
    unsigned char *p;

    ZEND_PARSE_PARAMETERS_NONE();

    code = qr_object_get_code(ZEND_THIS);
    if (code == NULL) {
        RETURN_THROWS();
    }

    array_init_size(return_value, (uint32_t)code->width);
    p = code->data;
    for (y = 0; y < code->width; y++) {
        zval row;
        array_init_size(&row, (uint32_t)code->width);
        for (x = 0; x < code->width; x++) {
            add_next_index_long(&row, (*p & 1) ? 1 : 0);
            p++;
        }
        add_next_index_zval(return_value, &row);
    }
}

ZEND_METHOD(QrCode, toAscii) {
    QRcode *code;
    zend_long margin = 1;
    zend_bool invert = 0;
    zend_long width, total, x, y;
    smart_str out = {0};

    if (zend_parse_parameters(ZEND_NUM_ARGS(), "|lb", &margin, &invert) == FAILURE) {
        RETURN_FALSE;
    }

    code = qr_object_get_code(ZEND_THIS);
    if (code == NULL) {
        RETURN_THROWS();
    }

    if (margin < 0 || margin > 100) {
        php_error_docref(NULL, E_WARNING,
                "margin must be between 0 and 100");
        RETURN_FALSE;
    }

    width = code->width;
    total = width + margin * 2;

    for (y = 0; y < total; y += 2) {
        for (x = 0; x < total; x++) {
            int top = 0, bot = 0;

            if (x >= margin && x < margin + width && y >= margin && y < margin + width) {
                top = (code->data[(y - margin) * width + (x - margin)] & 1) ? 1 : 0;
            }
            if (y + 1 < total) {
                if (x >= margin && x < margin + width && (y + 1) >= margin && (y + 1) < margin + width) {
                    bot = (code->data[(y + 1 - margin) * width + (x - margin)] & 1) ? 1 : 0;
                }
            }

            if (invert) {
                top = !top;
                bot = !bot;
            }

            if (top && bot) {
                smart_str_appendl(&out, "\xe2\x96\x88", 3);
            } else if (top) {
                smart_str_appendl(&out, "\xe2\x96\x80", 3);
            } else if (bot) {
                smart_str_appendl(&out, "\xe2\x96\x84", 3);
            } else {
                smart_str_appendc(&out, ' ');
            }
        }
        smart_str_appendc(&out, '\n');
    }

    smart_str_0(&out);
    RETURN_STR(out.s);
}

ZEND_METHOD(QrCode, toSvg) {
    QRcode *code;
    zend_long size = 3, margin = 4;
    char *fg = "#000", *bg = "#fff", *style = "square", *title = NULL;
    size_t fg_len = sizeof("#000") - 1, bg_len = sizeof("#fff") - 1;
    size_t style_len = sizeof("square") - 1, title_len = 0;
    zend_bool responsive = 0;
    zend_string *svg;

    if (zend_parse_parameters(ZEND_NUM_ARGS(), "|llss!ss!b",
                &size, &margin, &fg, &fg_len, &bg, &bg_len,
                &style, &style_len, &title, &title_len, &responsive) == FAILURE) {
        RETURN_FALSE;
    }

    code = qr_object_get_code(ZEND_THIS);
    if (code == NULL) {
        RETURN_THROWS();
    }

    if (bg == NULL) {
        bg_len = 0;
    }
    if (title == NULL) {
        title_len = 0;
    }

    svg = qr_render_svg(code, size, margin, fg, fg_len, bg, bg_len, style, style_len, title, title_len, responsive);
    if (svg == NULL) {
        RETURN_FALSE;
    }

    RETURN_STR(svg);
}

ZEND_METHOD(QrCode, toPng) {
    QRcode *code;
    zend_long size = 3, margin = 4, dpi = 0;
    zend_bool dpi_is_null = 1;
    char *fg = "#000", *bg = "#fff";
    size_t fg_len = sizeof("#000") - 1, bg_len = sizeof("#fff") - 1;
    smart_str buf = {0};

    if (zend_parse_parameters(ZEND_NUM_ARGS(), "|llss!l!",
                &size, &margin, &fg, &fg_len, &bg, &bg_len,
                &dpi, &dpi_is_null) == FAILURE) {
        RETURN_FALSE;
    }

    code = qr_object_get_code(ZEND_THIS);
    if (code == NULL) {
        RETURN_THROWS();
    }

    if (bg == NULL) {
        bg_len = 0;
    }

    if (qr_write_png_ex(code, NULL, &buf, NULL, size, margin, fg, fg_len, bg, bg_len, dpi, !dpi_is_null) == FAILURE) {
        RETURN_FALSE;
    }

    smart_str_0(&buf);
    RETURN_STR(buf.s);
}

ZEND_METHOD(QrCode, toDataUri) {
    QRcode *code;
    char *format = "png", *fg = "#000", *bg = "#fff", *style = "square", *title = NULL;
    size_t format_len = sizeof("png") - 1;
    size_t fg_len = sizeof("#000") - 1, bg_len = sizeof("#fff") - 1;
    size_t style_len = sizeof("square") - 1, title_len = 0;
    zend_long size = 3, margin = 4, dpi = 0;
    zend_bool dpi_is_null = 1;
    zend_string *encoded;
    smart_str uri = {0};

    if (zend_parse_parameters(ZEND_NUM_ARGS(), "|sllss!ss!l!",
                &format, &format_len, &size, &margin, &fg, &fg_len, &bg, &bg_len,
                &style, &style_len, &title, &title_len, &dpi, &dpi_is_null) == FAILURE) {
        RETURN_FALSE;
    }

    code = qr_object_get_code(ZEND_THIS);
    if (code == NULL) {
        RETURN_THROWS();
    }

    if (bg == NULL) {
        bg_len = 0;
    }
    if (title == NULL) {
        title_len = 0;
    }

    if (format_len == 3 && memcmp(format, "png", 3) == 0) {
        smart_str png = {0};
        if (qr_write_png_ex(code, NULL, &png, NULL, size, margin, fg, fg_len, bg, bg_len, dpi, !dpi_is_null) == FAILURE) {
            RETURN_FALSE;
        }
        smart_str_0(&png);
        encoded = php_base64_encode((const unsigned char *)ZSTR_VAL(png.s), ZSTR_LEN(png.s));
        smart_str_free(&png);
        smart_str_appends(&uri, "data:image/png;base64,");
    } else if (format_len == 3 && memcmp(format, "svg", 3) == 0) {
        zend_string *svg = qr_render_svg(code, size, margin, fg, fg_len, bg, bg_len, style, style_len, title, title_len, 0);
        if (svg == NULL) {
            RETURN_FALSE;
        }
        encoded = php_base64_encode((const unsigned char *)ZSTR_VAL(svg), ZSTR_LEN(svg));
        zend_string_release(svg);
        smart_str_appends(&uri, "data:image/svg+xml;base64,");
    } else {
        php_error_docref(NULL, E_WARNING, "format must be 'png' or 'svg'");
        RETURN_FALSE;
    }

    smart_str_append(&uri, encoded);
    zend_string_release(encoded);
    smart_str_0(&uri);
    RETURN_STR(uri.s);
}

ZEND_METHOD(QrCode, toStream) {
    QRcode *code;
    zval *zstream;
    php_stream *stream;
    zend_long size = 3, margin = 4, dpi = 0;
    zend_bool dpi_is_null = 1;
    char *fg = "#000", *bg = "#fff";
    size_t fg_len = sizeof("#000") - 1, bg_len = sizeof("#fff") - 1;

    if (zend_parse_parameters(ZEND_NUM_ARGS(), "r|llss!l!",
                &zstream, &size, &margin, &fg, &fg_len, &bg, &bg_len,
                &dpi, &dpi_is_null) == FAILURE) {
        RETURN_FALSE;
    }

    code = qr_object_get_code(ZEND_THIS);
    if (code == NULL) {
        RETURN_THROWS();
    }

    php_stream_from_zval(stream, zstream);

    if (bg == NULL) {
        bg_len = 0;
    }

    RETURN_BOOL(qr_write_png_ex(code, NULL, NULL, stream, size, margin, fg, fg_len, bg, bg_len, dpi, !dpi_is_null) == SUCCESS);
}

ZEND_METHOD(QrCode, save) {
    QRcode *code;
    char *filename = NULL;
    size_t filename_len = 0;
    zend_long size = 3, margin = 4, dpi = 0;
    zend_bool dpi_is_null = 1;
    char *fg = "#000", *bg = "#fff";
    size_t fg_len = sizeof("#000") - 1, bg_len = sizeof("#fff") - 1;

    if (zend_parse_parameters(ZEND_NUM_ARGS(), "|s!llss!l!",
                &filename, &filename_len, &size, &margin,
                &fg, &fg_len, &bg, &bg_len, &dpi, &dpi_is_null) == FAILURE) {
        RETURN_FALSE;
    }

    code = qr_object_get_code(ZEND_THIS);
    if (code == NULL) {
        RETURN_THROWS();
    }

    if (filename != NULL && filename_len != strlen(filename)) {
        php_error_docref(NULL, E_WARNING,
                "filename must not contain null bytes");
        RETURN_FALSE;
    }

    if (bg == NULL) {
        bg_len = 0;
    }

    RETURN_BOOL(qr_write_png_ex(code, filename, NULL, NULL, size, margin, fg, fg_len, bg, bg_len, dpi, !dpi_is_null) == SUCCESS);
}

static void qr_dtor(zend_resource *rsrc) {
    php_qrcode *qr = (php_qrcode *)rsrc->ptr;

    if (qr->c)
        QRcode_free(qr->c);
    efree(qr);
}

/*
 * vim:ts=4:expandtab:sw=4
 */
