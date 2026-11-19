# kit_board: the one header app code uses for hardware (kit_board.hpp), plus touch strokes.
# The board itself lives in boards/<type>/kit_board_<type>; cmake/kit_project.cmake records the
# chosen type as the KIT_BOARD build property and puts that folder on the component path.
# kit_board and the board component require each other, which ESP-IDF links correctly.
idf_build_get_property(kit_board_type KIT_BOARD)
if(NOT kit_board_type)
    message(FATAL_ERROR "kit_board needs a board: include cmake/kit_project.cmake and set KIT_BOARD")
endif()
idf_component_register(
    SRCS "src/kit_touch_stroke.cpp"
    INCLUDE_DIRS "include"
    REQUIRES esp_lvgl_port esp_codec_dev
    PRIV_REQUIRES kit_board_${kit_board_type} esp_timer)
