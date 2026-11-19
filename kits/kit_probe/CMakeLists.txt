# kit_probe: screenshots over USB serial, memory lines, frame timing. See ../../README.md.
idf_component_register(
    SRCS "src/kit_shot.cpp" "src/kit_mem.cpp" "src/kit_frame.cpp"
    INCLUDE_DIRS "include"
    REQUIRES esp_lvgl_port kit_board
    PRIV_REQUIRES esp_driver_usb_serial_jtag esp_timer heap)
