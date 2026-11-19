# kit_net: HTTP requests with a credential, a label header, TLS and kept connections. See ../../README.md.
idf_component_register(SRCS "src/kit_net.cpp" INCLUDE_DIRS "include" REQUIRES esp_http_client
                       PRIV_REQUIRES esp-tls esp_timer mbedtls)
