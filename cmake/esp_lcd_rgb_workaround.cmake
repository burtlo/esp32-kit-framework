# ESP-IDF v5.4.2 xtensa-esp-elf 14.2.0 can segfault in the register
# allocator when esp_lcd's RGB panel source is compiled at -Og (the default debug
# optimization). Appending -O1 makes it the last optimization flag for that
# IDF component. Project sources keep the default. This is not a memory-budget
# or frame-budget change.
#
# kit_project_finish() (cmake/kit_project.cmake) includes it after project() (see docs/lessons/idf-version-pinning.md).
if(NOT COMMAND idf_component_get_property)
    return()
endif()

idf_build_get_property(_kit_components BUILD_COMPONENTS)
if(NOT "esp_lcd" IN_LIST _kit_components)
    return()
endif()

idf_component_get_property(_kit_esp_lcd_lib esp_lcd COMPONENT_LIB)
if(NOT _kit_esp_lcd_lib)
    return()
endif()

target_compile_options(${_kit_esp_lcd_lib} PRIVATE "-O1")
message(STATUS "esp_lcd RGB compile workaround: -O1 (xtensa GCC 14.2.0 -Og ICE)")
