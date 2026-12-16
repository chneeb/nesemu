# The emulator sources stay in ../src so the layout of the original sketch is kept.
file(GLOB NES_SRCS "${CMAKE_CURRENT_LIST_DIR}/../src/*.c" "${CMAKE_CURRENT_LIST_DIR}/../src/mappers/*.c")

idf_component_register(SRCS "main.c" ${NES_SRCS}
                       INCLUDE_DIRS "." ".." "../src"
                       PRIV_REQUIRES esp_driver_gpio esp_driver_i2c esp_driver_spi esp_driver_sdspi esp_driver_ledc
                                     driver fatfs sdmmc spiffs esp_timer esp_rom nvs_flash esp_partition)

# Old nofrendo code: keep IDF 5 / GCC 14 diagnostics as warnings, not errors.
target_compile_options(${COMPONENT_LIB} PRIVATE
    -fcommon -Wno-error -Wno-unused-variable -Wno-unused-function -Wno-unused-but-set-variable
    -Wno-pointer-sign -Wno-incompatible-pointer-types -Wno-int-conversion
    -Wno-implicit-function-declaration -Wno-discarded-qualifiers -Wno-format
    -Wno-maybe-uninitialized -Wno-char-subscripts -Wno-parentheses -Wno-missing-braces
    -Wno-address -Wno-misleading-indentation -Wno-dangling-else -Wno-comment
    -Wno-deprecated-declarations -Wno-unused-value -Wno-uninitialized -Wno-array-bounds
    -Wno-stringop-overflow -Wno-stringop-truncation -Wno-enum-conversion -Wno-old-style-declaration)
