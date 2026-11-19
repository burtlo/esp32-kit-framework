# kit_board_box3: kit_board.hpp for the ESP32-S3-BOX-3 (esp-box-3 board package).
idf_component_register(
    SRCS "src/board_box3.cpp"
    REQUIRES kit_board esp-box-3 esp_lvgl_port esp_codec_dev
    PRIV_REQUIRES esp_timer sdmmc)
