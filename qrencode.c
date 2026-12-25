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
#include "php_ini.h"
#include "ext/standard/info.h"
#include "php_qrencode.h"
#include "zend_smart_str.h"
#include "qrencode_arginfo.h"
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

static void qr_png_write_cb(png_structp png_ptr, png_bytep data, png_size_t length) {
    if (php_write(data, length) != length) {
        png_error(png_ptr, "Failed to write PNG output");
    }
}

static void qr_png_write_buf_cb(png_structp png_ptr, png_bytep data, png_size_t length) {
    smart_str *buf = (smart_str *)png_get_io_ptr(png_ptr);
    smart_str_appendl(buf, (const char *)data, length);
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

static int qr_write_png_ex(const QRcode *code, const char *filename, smart_str *out_buf,
        zend_long size, zend_long margin,
        const char *fg, size_t fg_len, const char *bg, size_t bg_len) {
    FILE *fp = NULL;
    png_structp png_ptr = NULL;
    png_infop info_ptr = NULL;
    unsigned char *row = NULL, *p, *q;
    unsigned char fg_r = 0, fg_g = 0, fg_b = 0, fg_a = 255;
    unsigned char bg_r = 255, bg_g = 255, bg_b = 255, bg_a = 255;
    int use_palette = 0;
    int x, y, xx, yy, bit;
    int realwidth;
    int row_bytes;

    if (qr_validate_dimensions(code->width, size, margin) == FAILURE) {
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

static zend_string *qr_render_svg(const QRcode *code, zend_long size, zend_long margin,
        const char *fg, size_t fg_len, const char *bg, size_t bg_len) {
    zend_long width, realwidth, x, y;
    unsigned char *p;
    smart_str svg = {0};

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

    width = code->width;
    realwidth = (width + margin * 2) * size;

    smart_str_appends(&svg, "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"");
    smart_str_append_long(&svg, realwidth);
    smart_str_appends(&svg, "\" height=\"");
    smart_str_append_long(&svg, realwidth);
    smart_str_appends(&svg, "\" viewBox=\"0 0 ");
    smart_str_append_long(&svg, realwidth);
    smart_str_appendc(&svg, ' ');
    smart_str_append_long(&svg, realwidth);
    smart_str_appends(&svg, "\" shape-rendering=\"crispEdges\">");

    if (bg != NULL) {
        smart_str_appends(&svg, "<rect width=\"100%\" height=\"100%\" fill=\"");
        smart_str_appendl(&svg, bg, bg_len);
        smart_str_appends(&svg, "\"/>");
    }

    smart_str_appends(&svg, "<path fill=\"");
    smart_str_appendl(&svg, fg, fg_len);
    smart_str_appends(&svg, "\" d=\"");

    /* Merge consecutive dark modules per row to reduce SVG path size. */
    p = code->data;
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
    qr_ce->create_object = qr_create_object;
    memcpy(&qr_object_handlers, &std_object_handlers, sizeof(zend_object_handlers));
    qr_object_handlers.offset = offsetof(qr_object, std);
    qr_object_handlers.free_obj = qr_free_object;
    qr_object_handlers.clone_obj = NULL;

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

/* {{{ bool qr_save (resource link, [string filename, int size, int margin, string fg, ?string bg]); */
PHP_FUNCTION(qr_save) {
    zval *link = NULL, *arg2 = NULL, *arg3 = NULL, *arg4 = NULL, *arg5 = NULL, *arg6 = NULL;
    zend_long size = 3, margin = 4;
    int argc;
    const char *filename = NULL;
    const char *fg = "#000", *bg = "#fff";
    size_t fg_len = sizeof("#000") - 1, bg_len = sizeof("#fff") - 1;
    php_qrcode *qr = NULL;

    argc = ZEND_NUM_ARGS();

    if (zend_parse_parameters(argc, "r|zzzzz",
                &link, &arg2, &arg3, &arg4, &arg5, &arg6) == FAILURE)
        RETURN_FALSE;

    if (!link) {
        RETURN_FALSE;
    }

    QR_ZEND_FETCH_RESOURCE(qr, php_qrcode *, &link, "qr handle", le_qr);

    // Validate every argument before opening the output, so that an invalid
    // call cannot truncate an existing file.
    switch (argc) {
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

    RETURN_BOOL(qr_write_png_ex(qr->c, filename, NULL, size, margin, fg, fg_len, bg, bg_len) == SUCCESS);
}
/* }}} */

/* {{{ string|false qr_svg (resource link, [int size, int margin, string fg, ?string bg]); */
PHP_FUNCTION(qr_svg) {
    zval *link = NULL;
    zend_long size = 3, margin = 4;
    char *fg = "#000", *bg = "#fff";
    size_t fg_len = sizeof("#000") - 1, bg_len = sizeof("#fff") - 1;
    php_qrcode *qr = NULL;
    zend_string *svg;

    if (zend_parse_parameters(ZEND_NUM_ARGS(), "r|llss!",
                &link, &size, &margin, &fg, &fg_len, &bg, &bg_len) == FAILURE) {
        RETURN_FALSE;
    }

    QR_ZEND_FETCH_RESOURCE(qr, php_qrcode *, &link, "qr handle", le_qr);

    if (bg == NULL) {
        bg_len = 0;
    }

    svg = qr_render_svg(qr->c, size, margin, fg, fg_len, bg, bg_len);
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
    char *fg = "#000", *bg = "#fff";
    size_t fg_len = sizeof("#000") - 1, bg_len = sizeof("#fff") - 1;
    zend_string *svg;

    if (zend_parse_parameters(ZEND_NUM_ARGS(), "|llss!",
                &size, &margin, &fg, &fg_len, &bg, &bg_len) == FAILURE) {
        RETURN_FALSE;
    }

    code = qr_object_get_code(ZEND_THIS);
    if (code == NULL) {
        RETURN_THROWS();
    }

    if (bg == NULL) {
        bg_len = 0;
    }

    svg = qr_render_svg(code, size, margin, fg, fg_len, bg, bg_len);
    if (svg == NULL) {
        RETURN_FALSE;
    }

    RETURN_STR(svg);
}

ZEND_METHOD(QrCode, toPng) {
    QRcode *code;
    zend_long size = 3, margin = 4;
    char *fg = "#000", *bg = "#fff";
    size_t fg_len = sizeof("#000") - 1, bg_len = sizeof("#fff") - 1;
    smart_str buf = {0};

    if (zend_parse_parameters(ZEND_NUM_ARGS(), "|llss!",
                &size, &margin, &fg, &fg_len, &bg, &bg_len) == FAILURE) {
        RETURN_FALSE;
    }

    code = qr_object_get_code(ZEND_THIS);
    if (code == NULL) {
        RETURN_THROWS();
    }

    if (bg == NULL) {
        bg_len = 0;
    }

    if (qr_write_png_ex(code, NULL, &buf, size, margin, fg, fg_len, bg, bg_len) == FAILURE) {
        RETURN_FALSE;
    }

    smart_str_0(&buf);
    RETURN_STR(buf.s);
}

ZEND_METHOD(QrCode, save) {
    QRcode *code;
    char *filename = NULL;
    size_t filename_len = 0;
    zend_long size = 3, margin = 4;
    char *fg = "#000", *bg = "#fff";
    size_t fg_len = sizeof("#000") - 1, bg_len = sizeof("#fff") - 1;

    if (zend_parse_parameters(ZEND_NUM_ARGS(), "|s!llss!",
                &filename, &filename_len, &size, &margin,
                &fg, &fg_len, &bg, &bg_len) == FAILURE) {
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

    RETURN_BOOL(qr_write_png_ex(code, filename, NULL, size, margin, fg, fg_len, bg, bg_len) == SUCCESS);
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
