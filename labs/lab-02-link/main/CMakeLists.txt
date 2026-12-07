idf_component_register(
    SRCS "app_main.cpp" "link_screen.cpp"
    INCLUDE_DIRS "."
    REQUIRES kit_lab kit_lab_net kit_link kit_board kit_ui esp_lvgl_port freertos)

# The commit the lab was built from, shown on LAB_READY and every screenshot.
execute_process(COMMAND git rev-parse --short HEAD
    WORKING_DIRECTORY "${CMAKE_CURRENT_LIST_DIR}"
    OUTPUT_VARIABLE LAB_SOURCE_COMMIT
    OUTPUT_STRIP_TRAILING_WHITESPACE)
target_compile_definitions(${COMPONENT_LIB} PRIVATE LAB_SOURCE_COMMIT="${LAB_SOURCE_COMMIT}")
