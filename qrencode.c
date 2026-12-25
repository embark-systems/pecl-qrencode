/*
  +----------------------------------------------------------------------+
  | PHP Version 5                                                        |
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

typedef struct {
    QRcode *c;
} php_qrcode;

static void qr_dtor(zend_resource *rsrc);

static void qr_png_write_cb(png_structp png_ptr, png_bytep data, png_size_t length) {
    if (php_write(data, length) != length) {
        png_error(png_ptr, "Failed to write PNG output");
    }
}

static void qr_png_flush_cb(png_structp png_ptr) {
    (void)png_ptr;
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
/**
 * @brief main function to encode text to qr code.
 * @param text the string want to encode.
 * @param version qrcode version
 * @param level level
 * @param mode mode, could be QR_MODE_NUM, QR_MODE_AN, QR_MODE_8, QR_MODE_KANJI.
 * @param casesensitive casesentive, used with QR_MODE_KANJI.
 * @return 
 */
PHP_FUNCTION(qr_encode) {
    php_qrcode *qr = NULL;
    zend_long version = 1, level = QR_ECLEVEL_L, mode = QR_MODE_8, casesensitive = 1;
    char *text;
    size_t text_len;

    if (zend_parse_parameters(ZEND_NUM_ARGS(), "s|llll",
                &text, &text_len, &version, &level, &mode,
                &casesensitive) == FAILURE)
        RETURN_FALSE;

    if (text_len == 0 || text_len > INT_MAX
            || version < 0 || version > QRSPEC_VERSION_MAX
            || level < QR_ECLEVEL_L || level > QR_ECLEVEL_H) {
        RETURN_FALSE;
    }

    qr = (php_qrcode *) emalloc(sizeof(php_qrcode));
    qr->c = NULL;
    if (mode == QR_MODE_8) {
        qr->c = QRcode_encodeData((int)text_len, (const unsigned char *)text,
                (int)version, (QRecLevel)level);
    } else if (mode == QR_MODE_NUM || mode == QR_MODE_AN) {
        QRinput *input = QRinput_new2((int)version, (QRecLevel)level);
        if (input != NULL) {
            if (QRinput_append(input, (QRencodeMode)mode, (int)text_len,
                        (const unsigned char *)text) == 0) {
                qr->c = QRcode_encodeInput(input);
            }
            QRinput_free(input);
        }
    } else if (mode == QR_MODE_KANJI) {
        qr->c = QRcode_encodeString(text, (int)version, (QRecLevel)level,
                (QRencodeMode)mode, casesensitive != 0);
    }

    if (qr->c == NULL) {
        efree(qr);
        RETURN_FALSE;
    }

    QR_ZEND_REGISTER_RESOURCE(return_value, qr, le_qr);
}
/* }}} */

/* {{{ int qr_save (resource link, [string filename, int size, int margin]); */
/**
 * @brief save function for qrencode.
 * @param link qrcode resource link.
 * @param filename filename want to save, it could be empty, and will show the content directly.
 * @param size size
 * @param margin margin.
 * @return 
 */
PHP_FUNCTION(qr_save) {
    zval *link = NULL, *arg2 = NULL, *arg3 = NULL, *arg4 = NULL;
    zend_long size = 3, margin = 4;
    int argc;
    FILE *fp = NULL;
    const char *filename = NULL;
    png_structp png_ptr = NULL;
    png_infop info_ptr = NULL;
    unsigned char *row = NULL, *p, *q;
    int x, y, xx, yy, bit;
    int realwidth;

    argc = ZEND_NUM_ARGS();

    if (zend_parse_parameters(argc, "r|zzz",
                &link, &arg2, &arg3, &arg4) == FAILURE)
        RETURN_FALSE;

    if (link) {
        php_qrcode *qr = NULL;

        QR_ZEND_FETCH_RESOURCE(qr, php_qrcode *, &link,
                "qr handle", le_qr);

        // Validate every argument before opening the output, so that an invalid
        // call cannot truncate an existing file.
        switch (argc) {
            case 4:
                // qr_save(resource $link, string $fn, int $size, int $margin);
                if (Z_TYPE_P(arg2) != IS_STRING) {
                    php_error_docref(NULL, E_WARNING,
                            "should use type string as argument 2");
                    RETURN_FALSE;
                }
                if (Z_TYPE_P(arg3) != IS_LONG || Z_TYPE_P(arg4) != IS_LONG) {
                    php_error_docref(NULL, E_WARNING,
                            "should use type long as arguments 3 and 4 when pass 4 arguments");
                    RETURN_FALSE;
                }
                if (Z_STRLEN_P(arg2) != strlen(Z_STRVAL_P(arg2))) {
                    php_error_docref(NULL, E_WARNING,
                            "filename must not contain null bytes");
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
                if (Z_TYPE_P(arg2) != IS_STRING) {
                    php_error_docref(NULL, E_WARNING,
                            "should use type string as argument 2");
                    RETURN_FALSE;
                }
                if (Z_STRLEN_P(arg2) != strlen(Z_STRVAL_P(arg2))) {
                    php_error_docref(NULL, E_WARNING,
                            "filename must not contain null bytes");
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

        if (size < 1) {
            php_error_docref(NULL, E_WARNING,
                    "size must be greater than 0");
            RETURN_FALSE;
        }

        if (margin < 0) {
            php_error_docref(NULL, E_WARNING,
                    "margin must not be negative");
            RETURN_FALSE;
        }

        // The order of these checks keeps the arithmetic from overflowing.
        if (size > QR_MAX_IMAGE_WIDTH || margin > QR_MAX_IMAGE_WIDTH
                || qr->c->width + margin * 2 > QR_MAX_IMAGE_WIDTH / size) {
            php_error_docref(NULL, E_WARNING,
                    "image width must not exceed %d pixels", QR_MAX_IMAGE_WIDTH);
            RETURN_FALSE;
        }

        if (filename) {
            if (php_check_open_basedir(filename)) {
                RETURN_FALSE;
            }
            fp = VCWD_FOPEN(filename, "wb");
            if (!fp) {
                php_error_docref(NULL, E_WARNING,
                        "Unable to open '%s' for writing.", filename);
                RETURN_FALSE;
            }
        }

        realwidth = (qr->c->width + margin * 2) * size;
        row = (unsigned char *)emalloc((realwidth + 7) / 8);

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
        } else {
            png_set_write_fn(png_ptr, NULL, qr_png_write_cb, qr_png_flush_cb);
        }

        png_set_IHDR(png_ptr, info_ptr, realwidth, realwidth, 1,
                PNG_COLOR_TYPE_GRAY, PNG_INTERLACE_NONE,
                PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);
        png_write_info(png_ptr, info_ptr);

        memset(row, 0xff, (realwidth + 7) / 8);
        for (y = 0; y < margin * size; y++)
            png_write_row(png_ptr, row);

        p = qr->c->data;
        for (y = 0; y < qr->c->width; y++) {
            memset(row, 0xff, (realwidth + 7) / 8);
            q = row;
            q += margin * size / 8;
            bit = 7 - (margin * size % 8);
            for (x = 0; x < qr->c->width; x++) {
                for (xx = 0; xx < size; xx++) {
                    *q ^= (*p & 1) << bit;
                    bit--;
                    if (bit < 0) {
                        q++;
                        bit = 7;
                    }
                }
                p++;
            }

            for (yy = 0; yy < size; yy++)
                png_write_row(png_ptr, row);
        }

        memset(row, 0xff, (realwidth + 7) / 8);
        for (y = 0; y < margin * size; y++)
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
                RETURN_FALSE;
            }
        }

        RETURN_TRUE;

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
        RETURN_FALSE;
    }

    RETURN_FALSE;
}
/* }}} */

/* {{{ string|false qr_svg (resource link, [int size, int margin]); */
/**
 * @brief render a QR code resource as an SVG string.
 * @param link qrcode resource link.
 * @param size module size in pixels.
 * @param margin quiet zone width in modules.
 * @return SVG string or false on invalid arguments.
 */
PHP_FUNCTION(qr_svg) {
    zval *link = NULL;
    zend_long size = 3, margin = 4;
    php_qrcode *qr = NULL;
    zend_long width, realwidth, x, y;
    unsigned char *p;
    smart_str svg = {0};

    if (zend_parse_parameters(ZEND_NUM_ARGS(), "r|ll",
                &link, &size, &margin) == FAILURE) {
        RETURN_FALSE;
    }

    QR_ZEND_FETCH_RESOURCE(qr, php_qrcode *, &link,
            "qr handle", le_qr);

    if (size < 1) {
        php_error_docref(NULL, E_WARNING,
                "size must be greater than 0");
        RETURN_FALSE;
    }

    if (margin < 0) {
        php_error_docref(NULL, E_WARNING,
                "margin must not be negative");
        RETURN_FALSE;
    }

    width = qr->c->width;
    if (size > QR_MAX_IMAGE_WIDTH || margin > QR_MAX_IMAGE_WIDTH
            || width + margin * 2 > QR_MAX_IMAGE_WIDTH / size) {
        php_error_docref(NULL, E_WARNING,
                "image width must not exceed %d pixels", QR_MAX_IMAGE_WIDTH);
        RETURN_FALSE;
    }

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
    smart_str_appends(&svg, "<rect width=\"100%\" height=\"100%\" fill=\"#fff\"/>");
    smart_str_appends(&svg, "<path fill=\"#000\" d=\"");

    p = qr->c->data;
    for (y = 0; y < width; y++) {
        for (x = 0; x < width; x++) {
            if (*p & 1) {
                smart_str_appendc(&svg, 'M');
                smart_str_append_long(&svg, (x + margin) * size);
                smart_str_appendc(&svg, ' ');
                smart_str_append_long(&svg, (y + margin) * size);
                smart_str_appendc(&svg, 'h');
                smart_str_append_long(&svg, size);
                smart_str_appendc(&svg, 'v');
                smart_str_append_long(&svg, size);
                smart_str_appendc(&svg, 'H');
                smart_str_append_long(&svg, (x + margin) * size);
                smart_str_appendc(&svg, 'z');
            }
            p++;
        }
    }

    smart_str_appends(&svg, "\"/></svg>");
    smart_str_0(&svg);

    RETURN_STR(svg.s);
}
/* }}} */

static void qr_dtor(zend_resource *rsrc) {
    php_qrcode *qr = (php_qrcode *)rsrc->ptr;

    if (qr->c)
        QRcode_free(qr->c);
    efree(qr);
}

/*
 * vim:ts=4:expandtab:sw=4
 */
