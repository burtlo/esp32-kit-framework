idf_component_register(
    SRCS "app_main.cpp" "lab01_alloc.cpp" "lab01_scenes.cpp" "lab01_transitions.cpp"
    INCLUDE_DIRS "."
    REQUIRES kit_lab kit_board kit_probe kit_ui esp_lvgl_port heap esp_timer freertos
    # lab01_alloc.cpp defines LVGL's allocator hooks (LV_STDLIB_CUSTOM). Nothing in main calls
    # them, so without the whole archive the linker would not pull them in before LVGL asks.
    WHOLE_ARCHIVE)

# The commit the lab was built from, shown on LAB_READY and every screenshot.
execute_process(COMMAND git rev-parse --short HEAD
    WORKING_DIRECTORY "${CMAKE_CURRENT_LIST_DIR}"
    OUTPUT_VARIABLE LAB_SOURCE_COMMIT
    OUTPUT_STRIP_TRAILING_WHITESPACE)
target_compile_definitions(${COMPONENT_LIB} PRIVATE LAB_SOURCE_COMMIT="${LAB_SOURCE_COMMIT}")
