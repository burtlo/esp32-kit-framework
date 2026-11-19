#include "kit_net.hpp"

#include "esp_crt_bundle.h"
#include "esp_timer.h"

#include <cstdio>
#include <cstring>

namespace kit_net
{
namespace
{
Config s_config;

const char *labelValue()
{
    if (!s_config.labelHeader || !s_config.labelValue)
        return nullptr;
    const char *value = s_config.labelValue();
    return value && value[0] ? value : nullptr;
}

const char *firmwareValue()
{
    if (!s_config.firmwareHeader || !s_config.firmwareValue)
        return nullptr;
    const char *value = s_config.firmwareValue();
    return value && value[0] ? value : nullptr;
}

void wipe(char *buffer, size_t size)
{
    volatile char *p = buffer;
    while (size--)
        *p++ = 0;
}
} // namespace

void configure(const Config &config)
{
    s_config = config;
}

esp_http_client_method_t methodOf(const char *name)
{
    if (name && std::strcmp(name, "PUT") == 0)
        return HTTP_METHOD_PUT;
    if (name && std::strcmp(name, "POST") == 0)
        return HTTP_METHOD_POST;
    if (name && std::strcmp(name, "PATCH") == 0)
        return HTTP_METHOD_PATCH;
    return HTTP_METHOD_GET;
}

void setAuth(esp_http_client_handle_t client, const char *bearer)
{
    if (!client)
        return;
    if (bearer) {
        // Session credentials run to 256 characters (Family Link sessions); room for that and "Bearer ".
        char auth[kMaxBearer + 8];
        std::snprintf(auth, sizeof(auth), "Bearer %s", bearer);
        esp_http_client_set_header(client, "Authorization", auth);
        wipe(auth, sizeof(auth));
    }
    if (const char *label = labelValue())
        esp_http_client_set_header(client, s_config.labelHeader, label);
    if (const char *firmware = firmwareValue())
        esp_http_client_set_header(client, s_config.firmwareHeader, firmware);
}

int formatAuthHeaders(char *out, size_t cap, const char *bearer)
{
    if (!out || !cap)
        return -1;
    int used = std::snprintf(out, cap, "Authorization: Bearer %s\r\n", bearer ? bearer : "");
    if (used < 0 || static_cast<size_t>(used) >= cap)
        return -1;
    if (const char *label = labelValue()) {
        const int more = std::snprintf(out + used, cap - static_cast<size_t>(used), "%s: %s\r\n", s_config.labelHeader, label);
        if (more < 0 || static_cast<size_t>(used + more) >= cap)
            return -1;
        used += more;
    }
    if (const char *firmware = firmwareValue()) {
        const int more =
            std::snprintf(out + used, cap - static_cast<size_t>(used), "%s: %s\r\n", s_config.firmwareHeader, firmware);
        if (more < 0 || static_cast<size_t>(used + more) >= cap)
            return -1;
        used += more;
    }
    return used;
}

esp_http_client_handle_t Client::prepare(const Request &request, void *userData)
{
    if (!request.url)
        return nullptr;
    reused_ = handle_ != nullptr;
    if (!handle_) {
        esp_http_client_config_t config = {};
        config.url = request.url;
        config.timeout_ms = request.timeoutMs;
        config.method = request.method;
        config.event_handler = handler_;
        config.user_data = userData;
        if (std::strncmp(request.url, "https://", 8) == 0)
            config.crt_bundle_attach = esp_crt_bundle_attach;
        handle_ = esp_http_client_init(&config);
        if (!handle_)
            return nullptr;
    } else if (esp_http_client_set_url(handle_, request.url) != ESP_OK) {
        close();
        return nullptr;
    }
    // Everything an earlier request on this connection may have set.
    esp_http_client_set_user_data(handle_, userData);
    esp_http_client_set_timeout_ms(handle_, request.timeoutMs);
    esp_http_client_set_method(handle_, request.method);
    esp_http_client_set_post_field(handle_, nullptr, 0);
    esp_http_client_delete_header(handle_, "Range");
    esp_http_client_delete_header(handle_, "Content-Type");
    esp_http_client_delete_header(handle_, "Content-Length");
    setAuth(handle_, request.bearer);
    if (request.range && request.range[0])
        esp_http_client_set_header(handle_, "Range", request.range);
    if (request.body && request.bodyLen > 0) {
        if (request.contentType)
            esp_http_client_set_header(handle_, "Content-Type", request.contentType);
        esp_http_client_set_post_field(handle_, static_cast<const char *>(request.body), request.bodyLen);
    }
    return handle_;
}

esp_err_t Client::perform(int *status, int64_t *performUs)
{
    if (!handle_) {
        if (status)
            *status = 0;
        return ESP_FAIL;
    }
    const int64_t started = esp_timer_get_time();
    const esp_err_t result = esp_http_client_perform(handle_);
    if (performUs)
        *performUs = esp_timer_get_time() - started;
    if (status)
        *status = esp_http_client_get_status_code(handle_);
    return result;
}

void Client::finish(bool keep)
{
    if (!handle_)
        return;
    // Neither the caller's buffers nor the credential may outlive the request in a kept handle.
    esp_http_client_set_user_data(handle_, nullptr);
    esp_http_client_set_post_field(handle_, nullptr, 0);
    esp_http_client_delete_header(handle_, "Authorization");
    if (!keep)
        close();
}

void Client::close()
{
    if (!handle_)
        return;
    esp_http_client_set_user_data(handle_, nullptr);
    esp_http_client_cleanup(handle_);
    handle_ = nullptr;
}
} // namespace kit_net
