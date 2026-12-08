cmake_minimum_required(VERSION 3.16)
project(tesserae_native C)
set(CMAKE_C_STANDARD 11)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# LVGL, built with core/lv_conf.h on every target.
file(GLOB_RECURSE LVGL_SRC CONFIGURE_DEPENDS third_party/lvgl/src/*.c)
include(tools/lvgl_hooks.cmake)
tn_lvgl_hooks(LVGL_SRC "${CMAKE_CURRENT_SOURCE_DIR}/third_party/lvgl" "${CMAKE_CURRENT_BINARY_DIR}/lvgl_hooked")
add_library(lvgl STATIC ${LVGL_SRC})
target_include_directories(lvgl PUBLIC third_party/lvgl core)
target_compile_definitions(lvgl PUBLIC LV_CONF_INCLUDE_SIMPLE)
target_compile_options(lvgl PRIVATE -w)

file(GLOB TN_SRC CONFIGURE_DEPENDS core/*.c core/fonts/*.c)
add_library(tn STATIC ${TN_SRC} third_party/cJSON.c)
target_include_directories(tn PUBLIC core third_party)
target_link_libraries(tn PUBLIC lvgl m)
target_compile_options(tn PRIVATE -Wall -Wextra)

if(EMSCRIPTEN)
  add_executable(tn_web targets/wasm/tn_web.c)
  target_link_libraries(tn_web PRIVATE tn)
  set_target_properties(tn_web PROPERTIES OUTPUT_NAME tn)
  target_link_options(tn_web PRIVATE
    -sMODULARIZE=1 -sEXPORT_ES6=1 -sEXPORT_NAME=createTn -sALLOW_MEMORY_GROWTH=1 -sENVIRONMENT=web,worker,node
    "-sEXPORTED_FUNCTIONS=['_malloc','_free','_tnw_create','_tnw_load','_tnw_set','_tnw_step','_tnw_pixels','_tnw_pointer','_tnw_error','_tnw_page','_tnw_page_count','_tnw_show_page','_tnw_key','_tnw_take_action','_tnw_set_time','_tnw_rect','_tnw_node_rect','_tnw_node_at','_tnw_scale_pct','_tnw_glass','_tnw_take_image_request','_tnw_image_bpp','_tnw_set_image']"
    "-sEXPORTED_RUNTIME_METHODS=['ccall','cwrap','HEAPU8','HEAP32','UTF8ToString','stringToNewUTF8']")
else()
  add_executable(tn-render targets/host/tn_render.c)
  target_link_libraries(tn-render PRIVATE tn)
endif()
