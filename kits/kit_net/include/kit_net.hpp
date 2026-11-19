#pragma once

#include "esp_http_client.h"

#include <cstddef>
#include <cstdint>

/*
 * HTTP requests the way a kit app makes them (net kit v1): a Bearer credential,
 * the kit's label header for operator status, TLS through the certificate bundle for https, and
 * a connection a worker may keep between requests. Response bodies stay with the caller: pass
 * the esp_http_client event handler that stores them.
 *
 * Kit firmware only (ESP-IDF esp_http_client). No app code: the label header comes in
 * through configure().
 */
namespace kit_net
{
// The longest credential setAuth sends whole.
constexpr size_t kMaxBearer = 288;

struct Config {
    // An extra header on every request and link, e.g. the kit's label. Unset, or an empty
    // value: none. Servers must never use it for authorization.
    const char *labelHeader = nullptr;
    const char *(*labelValue)() = nullptr;
    // A second header of the same kind: the firmware's release, build and platform
    // (COM-MESSAGE-KINDS). The server derives what the kit can show from it; never authority.
    const char *firmwareHeader = nullptr;
    const char *(*firmwareValue)() = nullptr;
};
void configure(const Config &config);

// "GET", "POST", "PUT", "PATCH"; anything else is GET.
esp_http_client_method_t methodOf(const char *name);

// Authorization: Bearer <token>, and the label and firmware headers. The formatted copy of the token is wiped.
void setAuth(esp_http_client_handle_t client, const char *bearer);

// The same headers as a block for a WebSocket handshake ("Name: value\r\n" lines).
// Returns the length written, or -1 when it does not fit.
int formatAuthHeaders(char *out, size_t cap, const char *bearer);

struct Request {
    const char *url = nullptr;
    esp_http_client_method_t method = HTTP_METHOD_GET;
    int timeoutMs = 5000;
    const char *bearer = nullptr; // nullptr: no Authorization
    const void *body = nullptr;
    int bodyLen = 0;
    const char *contentType = "application/json"; // Sent with a body only.
    const char *range = nullptr;                  // "bytes=..." or nullptr.
};

/*
 * One HTTP connection. prepare() opens it, or reuses the one kept from the last request and
 * resets everything that request set; finish() clears the request's body, credential and user
 * data from the handle, then keeps the connection or closes it.
 */
class Client
{
  public:
    explicit Client(http_event_handle_cb handler) : handler_(handler) {}
    ~Client()
    {
        close();
    }
    Client(const Client &) = delete;
    Client &operator=(const Client &) = delete;

    // nullptr when no connection could be made. userData reaches the event handler.
    esp_http_client_handle_t prepare(const Request &request, void *userData);
    // Runs the prepared request. status is the HTTP status (0 when none); performUs its time.
    esp_err_t perform(int *status, int64_t *performUs = nullptr);
    void finish(bool keep);
    void close();
    bool open() const
    {
        return handle_ != nullptr;
    }
    // The prepared request rides on a connection kept from an earlier one.
    bool reused() const
    {
        return reused_;
    }
    // The connection's handle while open (nullptr when closed); for checks, not for requests.
    esp_http_client_handle_t handle() const
    {
        return handle_;
    }

  private:
    http_event_handle_cb handler_;
    esp_http_client_handle_t handle_ = nullptr;
    bool reused_ = false;
};
} // namespace kit_net
