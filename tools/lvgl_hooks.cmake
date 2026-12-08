# One change to LVGL, made at build time so that the LVGL submodule stays
# upstream's own: lv_obj_invalidate_area tells the renderer of a change to a
# screen that is not shown (LV_OBJ_OFFSCREEN_CHANGE, core/lv_conf.h), which
# LVGL itself forgets. The renderer keeps pages built, with a picture of each,
# and has to know what changed on one while it was away (core/tn_core.c,
# "Pages that are kept").
#
# tn_lvgl_hooks(<list of LVGL sources> <lvgl root> <out dir>) swaps
# src/core/lv_obj_pos.c in the list for a copy with the hook, written under
# <out dir>, and stops the build if LVGL's line has changed.
function(tn_lvgl_hooks sources_var lvgl_root out_dir)
    # ESP-IDF reads a component's CMakeLists once as a script, for what it
    # requires: there is nothing to build then, and its binary folder is the
    # project's own, which is not to be written in.
    if(CMAKE_SCRIPT_MODE_FILE)
        return()
    endif()
    set(upstream "${lvgl_root}/src/core/lv_obj_pos.c")
    file(READ "${upstream}" text)
    set(was "    if(!lv_obj_area_is_visible(obj, &area_tmp)) return;\n")
    set(now "    if(!lv_obj_area_is_visible(obj, &area_tmp)) {\n#ifdef LV_OBJ_OFFSCREEN_CHANGE\n        LV_OBJ_OFFSCREEN_CHANGE(obj, area);\n#endif\n        return;\n    }\n")
    string(FIND "${text}" "${was}" at)
    if(at EQUAL -1)
        message(FATAL_ERROR "tools/lvgl_hooks.cmake: lv_obj_invalidate_area in ${upstream} has changed; the hook must be put in again")
    endif()
    string(REPLACE "${was}" "${now}" text "${text}")
    set(hooked "${out_dir}/lv_obj_pos.c")
    # Written only when it differs, so a build does not start again each time.
    if(EXISTS "${hooked}")
        file(READ "${hooked}" had)
    endif()
    if(NOT "${had}" STREQUAL "${text}")
        file(WRITE "${hooked}" "${text}")
    endif()
    set(list ${${sources_var}})
    list(REMOVE_ITEM list "${upstream}")
    list(APPEND list "${hooked}")
    set(${sources_var} ${list} PARENT_SCOPE)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${upstream}")
    # Its own includes ("../misc/...") are found from LVGL's src/core.
    set_source_files_properties("${hooked}" PROPERTIES INCLUDE_DIRECTORIES "${lvgl_root}/src/core")
endfunction()
