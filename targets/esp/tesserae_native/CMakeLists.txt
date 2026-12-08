# The renderer as an ESP-IDF component: LVGL and the core, built with
# core/lv_conf.h, the same configuration the browser and the host render use.
# A firmware adds this folder's parent to EXTRA_COMPONENT_DIRS and requires
# `tesserae_native`.
get_filename_component(TN_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)

file(GLOB_RECURSE LVGL_SRC "${TN_ROOT}/third_party/lvgl/src/*.c")
# Only what core/lv_conf.h turns on. The rest would compile to nothing, but
# PlatformIO names an object after its source file alone, and LVGL's optional
# back ends repeat file names (vg_lite_matrix.c is there twice).
list(FILTER LVGL_SRC EXCLUDE REGEX "/src/drivers/")
list(FILTER LVGL_SRC EXCLUDE REGEX "/src/others/")
# ...but for the snapshot: a slide moves a picture of the page (core/tn_core.c).
file(GLOB LVGL_SNAPSHOT_SRC "${TN_ROOT}/third_party/lvgl/src/others/snapshot/*.c")
list(APPEND LVGL_SRC ${LVGL_SNAPSHOT_SRC})
list(FILTER LVGL_SRC EXCLUDE REGEX "/src/draw/(nxp|renesas|sdl|vg_lite|nema_gfx|opengles|eve|dma2d|espressif)/")
list(FILTER LVGL_SRC EXCLUDE REGEX "/src/libs/(barcode|bmp|ffmpeg|freetype|fsdrv|gif|gltf|gstreamer|libjpeg_turbo|libpng|libwebp|lodepng|lz4|nanovg|qrcode|rle|rlottie|svg|thorvg|tjpgd|vg_lite_driver|expat|frogfs|FT800-FT813)/")
file(GLOB TN_SRC "${TN_ROOT}/core/*.c" "${TN_ROOT}/core/fonts/*.c")
include("${TN_ROOT}/tools/lvgl_hooks.cmake")
tn_lvgl_hooks(LVGL_SRC "${TN_ROOT}/third_party/lvgl" "${CMAKE_CURRENT_BINARY_DIR}/lvgl_hooked")

idf_component_register(
    SRCS ${LVGL_SRC} ${TN_SRC}
    INCLUDE_DIRS "${TN_ROOT}/core" "${TN_ROOT}/third_party/lvgl"
    REQUIRES json
)
target_compile_definitions(${COMPONENT_LIB} PUBLIC LV_CONF_INCLUDE_SIMPLE)
# LVGL is not ours to warn about; the core keeps its warnings.
set_source_files_properties(${LVGL_SRC} PROPERTIES COMPILE_OPTIONS "-w")
# Drawing is the hot path of this component, whatever the rest of the firmware is built for.
target_compile_options(${COMPONENT_LIB} PRIVATE -O2)
