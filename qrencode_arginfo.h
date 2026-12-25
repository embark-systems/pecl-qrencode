/* This is a generated file, edit the .stub.php file instead. */

ZEND_BEGIN_ARG_INFO_EX(arginfo_qr_encode, 0, 0, 1)
	ZEND_ARG_TYPE_INFO(0, text, IS_STRING, 0)
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, version, IS_LONG, 1, "1")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, level, IS_LONG, 1, "QR_ECLEVEL_L")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, mode, IS_LONG, 1, "QR_MODE_8")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, casesenstitive, IS_LONG, 1, "1")
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_qr_save, 0, 1, _IS_BOOL, 0)
	ZEND_ARG_INFO(0, qrencode)
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, filename, IS_STRING, 1, "null")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, size, IS_LONG, 1, "3")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, margin, IS_LONG, 1, "4")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, fg, IS_STRING, 0, "'#000'")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, bg, IS_STRING, 1, "'#fff'")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, dpi, IS_LONG, 1, "null")
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_MASK_EX(arginfo_qr_svg, 0, 1, MAY_BE_STRING|MAY_BE_FALSE)
	ZEND_ARG_INFO(0, qrencode)
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, size, IS_LONG, 0, "3")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, margin, IS_LONG, 0, "4")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, fg, IS_STRING, 0, "'#000'")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, bg, IS_STRING, 1, "'#fff'")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, style, IS_STRING, 0, "'square'")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, title, IS_STRING, 1, "null")
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_INFO_EX(arginfo_class_QrCode___construct, 0, 0, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_OBJ_TYPE_MASK_EX(arginfo_class_QrCode_encode, 0, 1, QrCode, MAY_BE_FALSE)
	ZEND_ARG_TYPE_INFO(0, text, IS_STRING, 0)
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, version, IS_LONG, 0, "1")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, level, IS_LONG, 0, "QR_ECLEVEL_L")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, mode, IS_LONG, 0, "QR_MODE_8")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, caseSensitive, _IS_BOOL, 0, "true")
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_OBJ_TYPE_MASK_EX(arginfo_class_QrCode_encodeMicro, 0, 1, QrCode, MAY_BE_FALSE)
	ZEND_ARG_TYPE_INFO(0, text, IS_STRING, 0)
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, version, IS_LONG, 0, "0")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, level, IS_LONG, 0, "QR_ECLEVEL_L")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, mode, IS_LONG, 0, "QR_MODE_8")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, caseSensitive, _IS_BOOL, 0, "true")
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_OBJ_TYPE_MASK_EX(arginfo_class_QrCode_encodeSegments, 0, 1, QrCode, MAY_BE_FALSE)
	ZEND_ARG_TYPE_INFO(0, segments, IS_ARRAY, 0)
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, version, IS_LONG, 0, "0")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, level, IS_LONG, 0, "QR_ECLEVEL_L")
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_class_QrCode_getWidth, 0, 0, IS_LONG, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_class_QrCode_getVersion, 0, 0, IS_LONG, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_class_QrCode_getMatrix, 0, 0, IS_ARRAY, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_MASK_EX(arginfo_class_QrCode_toAscii, 0, 0, MAY_BE_STRING|MAY_BE_FALSE)
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, margin, IS_LONG, 0, "1")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, invert, _IS_BOOL, 0, "false")
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_MASK_EX(arginfo_class_QrCode_toSvg, 0, 0, MAY_BE_STRING|MAY_BE_FALSE)
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, size, IS_LONG, 0, "3")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, margin, IS_LONG, 0, "4")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, fg, IS_STRING, 0, "'#000'")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, bg, IS_STRING, 1, "'#fff'")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, style, IS_STRING, 0, "'square'")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, title, IS_STRING, 1, "null")
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_MASK_EX(arginfo_class_QrCode_toPng, 0, 0, MAY_BE_STRING|MAY_BE_FALSE)
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, size, IS_LONG, 0, "3")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, margin, IS_LONG, 0, "4")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, fg, IS_STRING, 0, "'#000'")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, bg, IS_STRING, 1, "'#fff'")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, dpi, IS_LONG, 1, "null")
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_class_QrCode_save, 0, 0, _IS_BOOL, 0)
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, filename, IS_STRING, 1, "null")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, size, IS_LONG, 0, "3")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, margin, IS_LONG, 0, "4")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, fg, IS_STRING, 0, "'#000'")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, bg, IS_STRING, 1, "'#fff'")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, dpi, IS_LONG, 1, "null")
ZEND_END_ARG_INFO()


ZEND_FUNCTION(qr_encode);
ZEND_FUNCTION(qr_save);
ZEND_FUNCTION(qr_svg);
ZEND_METHOD(QrCode, __construct);
ZEND_METHOD(QrCode, encode);
ZEND_METHOD(QrCode, encodeMicro);
ZEND_METHOD(QrCode, encodeSegments);
ZEND_METHOD(QrCode, getWidth);
ZEND_METHOD(QrCode, getVersion);
ZEND_METHOD(QrCode, getMatrix);
ZEND_METHOD(QrCode, toAscii);
ZEND_METHOD(QrCode, toSvg);
ZEND_METHOD(QrCode, toPng);
ZEND_METHOD(QrCode, save);


static const zend_function_entry ext_functions[] = {
	ZEND_FE(qr_encode, arginfo_qr_encode)
	ZEND_FE(qr_save, arginfo_qr_save)
	ZEND_FE(qr_svg, arginfo_qr_svg)
	ZEND_FE_END
};

static const zend_function_entry class_QrCode_methods[] = {
	ZEND_ME(QrCode, __construct, arginfo_class_QrCode___construct, ZEND_ACC_PRIVATE)
	ZEND_ME(QrCode, encode, arginfo_class_QrCode_encode, ZEND_ACC_PUBLIC|ZEND_ACC_STATIC)
	ZEND_ME(QrCode, encodeMicro, arginfo_class_QrCode_encodeMicro, ZEND_ACC_PUBLIC|ZEND_ACC_STATIC)
	ZEND_ME(QrCode, encodeSegments, arginfo_class_QrCode_encodeSegments, ZEND_ACC_PUBLIC|ZEND_ACC_STATIC)
	ZEND_ME(QrCode, getWidth, arginfo_class_QrCode_getWidth, ZEND_ACC_PUBLIC)
	ZEND_ME(QrCode, getVersion, arginfo_class_QrCode_getVersion, ZEND_ACC_PUBLIC)
	ZEND_ME(QrCode, getMatrix, arginfo_class_QrCode_getMatrix, ZEND_ACC_PUBLIC)
	ZEND_ME(QrCode, toAscii, arginfo_class_QrCode_toAscii, ZEND_ACC_PUBLIC)
	ZEND_ME(QrCode, toSvg, arginfo_class_QrCode_toSvg, ZEND_ACC_PUBLIC)
	ZEND_ME(QrCode, toPng, arginfo_class_QrCode_toPng, ZEND_ACC_PUBLIC)
	ZEND_ME(QrCode, save, arginfo_class_QrCode_save, ZEND_ACC_PUBLIC)
	ZEND_FE_END
};

static zend_class_entry *register_class_QrCode(void)
{
	zend_class_entry ce, *class_entry;

	INIT_CLASS_ENTRY(ce, "QrCode", class_QrCode_methods);
	class_entry = zend_register_internal_class_ex(&ce, NULL);
	class_entry->ce_flags |= ZEND_ACC_FINAL;

	return class_entry;
}
