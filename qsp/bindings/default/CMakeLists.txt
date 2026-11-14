include(CheckTypeSize)
include(GenerateExportHeader)
include(EnumOption)

enum_option(QSP_CHAR_TYPE "Character type to use" wchar_t char16_t char32_t)
# settings to generate qsp_char.h
if(CMAKE_C_BYTE_ORDER STREQUAL "BIG_ENDIAN")
	set(onig_enc_suffix BE)
	set(qsp_fix_byteorder "swap16(a)")
elseif(CMAKE_C_BYTE_ORDER STREQUAL "LITTLE_ENDIAN")
	set(onig_enc_suffix LE)
	set(qsp_fix_byteorder "(a)")
else()
	message(FATAL_ERROR "Endianness could not be determined.")
endif()

if (QSP_CHAR_TYPE STREQUAL wchar_t)
	set(qsp_char_literal "L")
else()
	# for try_compile() below
	set(CMAKE_C_STANDARD 11)
	set(CMAKE_C_STANDARD_REQUIRED ON)

	set_target_properties(qsp PROPERTIES
		C_STANDARD 11
		C_STANDARD_REQUIRED ON
	)

	if (LINUX)
		set(qsp_char_includes "uchar.h")
		set(qsp_char_includes_line "#include <uchar.h>")
	endif()

	if (QSP_CHAR_TYPE STREQUAL char16_t)
		set(qsp_char_literal "u")
	elseif (QSP_CHAR_TYPE STREQUAL char32_t)
		set(qsp_char_literal "U")
	endif()
endif()

set(CMAKE_EXTRA_INCLUDE_FILES ${qsp_char_includes})
check_type_size(${QSP_CHAR_TYPE} QSP_CHAR_SIZE)
if (NOT HAVE_QSP_CHAR_SIZE)
	message(FATAL_ERROR "Could not determine size of ${QSP_CHAR_TYPE}")
endif()
if (QSP_CHAR_SIZE EQUAL 2)
	set(qsp_onig_enc "ONIG_ENCODING_UTF16_${onig_enc_suffix}")
else()
	set(qsp_onig_enc "ONIG_ENCODING_UTF32_${onig_enc_suffix}")
endif()

configure_file(qsp_char.h.cmakein qsp_char.h @ONLY)

target_sources(qsp PRIVATE
	default_callbacks.c
	default_control.c
	qsp_default.h
)

target_compile_definitions(qsp PRIVATE $<$<CONFIG:Debug>:MEMWATCH>)

generate_export_header(qsp
	BASE_NAME Qsp
	EXPORT_MACRO_NAME QSP_EXTERN
)

if (BUILD_STATIC)
	target_compile_definitions(qsp PUBLIC QSP_STATIC_DEFINE)
endif()

target_include_directories(qsp
	PUBLIC
		"$<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}>"
	INTERFACE
		"$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>"
		"$<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/qsp/bindings>"
		"$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/qsp>"
		"$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/qsp/default>"
)

install(FILES
		../qsp.h
		../bindings_config.h
	DESTINATION
		"${CMAKE_INSTALL_INCLUDEDIR}/qsp"
)
install(FILES
		qsp_default.h
		"${CMAKE_CURRENT_BINARY_DIR}/qsp_export.h"
		"${CMAKE_CURRENT_BINARY_DIR}/qsp_char.h"
	DESTINATION
		"${CMAKE_INSTALL_INCLUDEDIR}/qsp/default"
)
