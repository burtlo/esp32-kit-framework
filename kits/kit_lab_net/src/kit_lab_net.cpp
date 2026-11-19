#include "kit_lab_net.hpp"

#include "kit_board.hpp"
#include "kit_mem.hpp"

#include "esp_event.h"
#include "esp_heap_caps.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "nvs_flash.h"
#include "sdkconfig.h"

#include <cstdio>
#include <cstring>
#include <strings.h>
#include <string>

namespace kit_lab_net
{

namespace
{

const char *kTag = "kit_lab_net";
constexpr EventBits_t kConnected = BIT0;
EventGroupHandle_t s_events = nullptr;
int s_reason = 0;
char s_ip[16] = "";

void on_event(void *, esp_event_base_t base, int32_t id, void *data)
{
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        const auto *info = static_cast<const wifi_event_sta_disconnected_t *>(data);
        s_reason = info ? info->reason : -1;
        xEventGroupClearBits(s_events, kConnected);
        esp_wifi_connect();
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        const auto *info = static_cast<const ip_event_got_ip_t *>(data);
        std::snprintf(s_ip, sizeof(s_ip), IPSTR, IP2STR(&info->ip_info.ip));
        xEventGroupSetBits(s_events, kConnected);
    }
}

bool check(esp_err_t err, const char *step)
{
    if (err == ESP_OK)
        return true;
    ESP_LOGE(kTag, "LAB_FAILED stage=wifi step=%s err=%s", step, esp_err_to_name(err));
    return false;
}

struct Sink {
    Body *body;
    size_t capacity;
    size_t limit;
    bool overflow;
    bool connected; /* a new connection was opened for this request */
};

/* One connection to the lab server, kept open between requests (HTTP keep-alive),
 * so each request skips the TCP handshake. Requests come from one lab task. */
esp_http_client_handle_t s_client = nullptr;

esp_err_t on_http(esp_http_client_event_t *event)
{
    auto *sink = static_cast<Sink *>(event->user_data);
    if (sink == nullptr)
        return ESP_OK;
    if (event->event_id == HTTP_EVENT_ON_HEADER && sink->body->wantHeader != nullptr &&
        strcasecmp(event->header_key, sink->body->wantHeader) == 0) {
        std::snprintf(sink->body->header, sizeof(sink->body->header), "%s", event->header_value);
        return ESP_OK;
    }
    if (event->event_id == HTTP_EVENT_ON_CONNECTED)
        sink->connected = true;
    if (event->event_id != HTTP_EVENT_ON_DATA)
        return ESP_OK;
    Body &body = *sink->body;
    const size_t need = body.length + event->data_len;
    if (need > sink->limit) {
        sink->overflow = true;
        return ESP_OK;
    }
    if (need > sink->capacity) {
        size_t capacity = sink->capacity ? sink->capacity : 16 * 1024;
        while (capacity < need)
            capacity *= 2;
        if (capacity > sink->limit)
            capacity = sink->limit;
        auto *grown = static_cast<uint8_t *>(heap_caps_realloc(body.data, capacity, MALLOC_CAP_SPIRAM));
        if (grown == nullptr) {
            sink->overflow = true;
            return ESP_OK;
        }
        body.data = grown;
        sink->capacity = capacity;
    }
    std::memcpy(body.data + body.length, event->data, event->data_len);
    body.length = need;
    return ESP_OK;
}

} /* namespace */

bool connect(int timeoutMs)
{
    if (CONFIG_KIT_LAB_WIFI_SSID[0] == '\0') {
        ESP_LOGE(kTag, "LAB_FAILED stage=wifi reason=no_network_in_build");
        return false;
    }
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        nvs_flash_erase();
        err = nvs_flash_init();
    }
    if (!check(err, "nvs") || !check(kit_board::radio_power_on(), "radio") || !check(esp_netif_init(), "netif"))
        return false;
    err = esp_event_loop_create_default();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE)
        return check(err, "events");
    s_events = xEventGroupCreate();
    esp_netif_create_default_wifi_sta();
    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    if (!check(esp_wifi_init(&init), "init"))
        return false;
    esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_event, nullptr);
    esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_event, nullptr);
    wifi_config_t config = {};
    std::snprintf(reinterpret_cast<char *>(config.sta.ssid), sizeof(config.sta.ssid), "%s", CONFIG_KIT_LAB_WIFI_SSID);
    std::snprintf(reinterpret_cast<char *>(config.sta.password), sizeof(config.sta.password), "%s",
                  CONFIG_KIT_LAB_WIFI_PASSWORD);
    esp_wifi_set_storage(WIFI_STORAGE_RAM);
    if (!check(esp_wifi_set_mode(WIFI_MODE_STA), "mode") || !check(esp_wifi_set_config(WIFI_IF_STA, &config), "config") ||
        !check(esp_wifi_start(), "start"))
        return false;
    esp_wifi_set_ps(WIFI_PS_NONE);
    const EventBits_t bits = xEventGroupWaitBits(s_events, kConnected, pdFALSE, pdTRUE, pdMS_TO_TICKS(timeoutMs));
    if (!(bits & kConnected)) {
        ESP_LOGE(kTag, "LAB_FAILED stage=wifi reason=%d", s_reason);
        return false;
    }
    ESP_LOGI(kTag, "LAB_NET up ip=%s server=%s", s_ip, server_url());
    kit_mem::sample("lab_mem", "wifi_up", 0, false);
    return true;
}

const char *server_url()
{
    return CONFIG_KIT_LAB_SERVER_URL;
}

void release(Body &body)
{
    heap_caps_free(body.data);
    body.data = nullptr;
    body.length = 0;
}

int request(const char *method, const char *path, const void *body, size_t length, const char *contentType,
            Body &response, size_t maxResponse, int timeoutMs)
{
    release(response);
    response.header[0] = 0;
    std::string url = std::string(server_url()) + path;
    Sink sink{&response, 0, maxResponse, false, false};
    if (s_client == nullptr) {
        esp_http_client_config_t config = {};
        config.url = url.c_str();
        config.timeout_ms = timeoutMs;
        config.event_handler = on_http;
        config.buffer_size = 4096;
        config.keep_alive_enable = true;
        s_client = esp_http_client_init(&config);
        if (s_client == nullptr)
            return -1;
    } else {
        esp_http_client_set_url(s_client, url.c_str());
        esp_http_client_set_timeout_ms(s_client, timeoutMs);
    }
    esp_http_client_handle_t client = s_client;
    esp_http_client_set_user_data(client, &sink);
    const bool post = std::strcmp(method, "POST") == 0;
    esp_http_client_set_method(client, post ? HTTP_METHOD_POST : HTTP_METHOD_GET);
    if (body != nullptr) {
        esp_http_client_set_header(client, "Content-Type", contentType ? contentType : "application/octet-stream");
        esp_http_client_set_post_field(client, static_cast<const char *>(body), static_cast<int>(length));
    } else {
        esp_http_client_delete_header(client, "Content-Type");
        esp_http_client_set_post_field(client, nullptr, 0);
    }
    const esp_err_t err = esp_http_client_perform(client);
    const int status = err == ESP_OK ? esp_http_client_get_status_code(client) : -1;
    response.reused = !sink.connected;
    esp_http_client_set_user_data(client, nullptr);
    if (err != ESP_OK) {
        /* Start a fresh connection next time. */
        esp_http_client_cleanup(client);
        s_client = nullptr;
        ESP_LOGW(kTag, "%s %s failed: %s", method, path, esp_err_to_name(err));
    }
    if (sink.overflow) {
        ESP_LOGW(kTag, "%s %s: response over %u bytes", method, path, (unsigned)maxResponse);
        return -1;
    }
    return status;
}

} /* namespace kit_lab_net */
