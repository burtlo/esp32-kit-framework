# kit_board_tab5: kit_board.hpp for the M5Stack Tab5 (m5stack_tab5 board package, BMI270 IMU).
idf_component_register(
    SRCS "src/board_tab5.cpp"
    REQUIRES kit_board m5stack_tab5 bmi270 esp_lvgl_port esp_codec_dev
    PRIV_REQUIRES esp_timer sdmmc)
