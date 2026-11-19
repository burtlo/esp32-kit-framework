idf_component_register(
    SRCS "app_main.cpp" "home_screen.cpp"
    INCLUDE_DIRS "."
    REQUIRES kit_board kit_probe kit_ui kit_core esp_lvgl_port freertos)

# The commit the app was built from, shown on APP_READY and every screenshot.
execute_process(COMMAND git rev-parse --short HEAD
    WORKING_DIRECTORY "${CMAKE_CURRENT_LIST_DIR}"
    OUTPUT_VARIABLE APP_SOURCE_COMMIT
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET)
if(NOT APP_SOURCE_COMMIT)
    set(APP_SOURCE_COMMIT "-")
endif()
target_compile_definitions(${COMPONENT_LIB} PRIVATE APP_SOURCE_COMMIT="${APP_SOURCE_COMMIT}")
