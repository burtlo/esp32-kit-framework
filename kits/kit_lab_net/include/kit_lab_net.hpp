#pragma once

/*
 * Wi-Fi and HTTP for labs that talk to a lab server (never an app API
 * server). The network name, password and server URL come from the build
 * (CONFIG_KIT_LAB_*), which kit lab run fills from the board's Wi-Fi
 * profile and the lab's server port.
 *
 * Status lines for the host:
 *   LAB_NET up ip=<address> server=<url>
 *   LAB_FAILED stage=wifi reason=<n>
 */

#include <cstddef>
#include <cstdint>

namespace kit_lab_net
{

/* Joins the build's Wi-Fi network and waits for an address. Call once. */
bool connect(int timeoutMs = 30000);

/* The lab server's base URL, without a trailing slash. "" when the build has none. */
const char *server_url();

/* A response body in PSRAM. Free with release(). */
struct Body {
    uint8_t *data = nullptr;
    size_t length = 0;
    /* Optional: name a response header to keep (e.g. "X-Render-Ms"); its value lands in header. */
    const char *wantHeader = nullptr;
    char header[32] = "";
    /* Whether the request reused the open connection to the server. */
    bool reused = false;
};
void release(Body &body);

/*
 * One HTTP request to the lab server. path starts with '/'. body may be
 * null for GET. Returns the HTTP status, or -1 when the request did not
 * complete. The response body lands in response (up to maxResponse bytes).
 */
int request(const char *method, const char *path, const void *body, size_t length, const char *contentType,
            Body &response, size_t maxResponse = 4 * 1024 * 1024, int timeoutMs = 30000);

} /* namespace kit_lab_net */
