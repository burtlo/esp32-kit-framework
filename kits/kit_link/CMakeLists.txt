# kit_link: a WebSocket from the board to a relay room, messages on the LVGL task. See kit_link.hpp.
# Separate from kit_net so apps that only make HTTP requests do not link the WebSocket client.
idf_component_register(
    SRCS "src/kit_link.cpp"
    INCLUDE_DIRS "include"
    REQUIRES esp_lvgl_port
    PRIV_REQUIRES espressif__esp_websocket_client esp-tls mbedtls freertos heap)
