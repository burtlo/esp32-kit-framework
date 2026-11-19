# kit_lab: lab entry points (start, checkpoint, walk, done) and audio record/play. See ../../README.md.
idf_component_register(
    SRCS "src/kit_lab.cpp" "src/kit_lab_audio.cpp"
    INCLUDE_DIRS "include"
    REQUIRES esp_lvgl_port kit_board kit_probe
    PRIV_REQUIRES esp_codec_dev esp_timer heap)
