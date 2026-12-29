// Update check, as Party Board NX (MP4) has it: once per launch, on a thread of its own, asks GitHub for the newest
// release of the Switch port (NX_UPDATE_REPO, switch_post.cmake) and, when it is newer than this build
// (NX_APP_VERSION), says so in a prompt once the game is running. HTTPS goes through the console's own ssl service,
// which carries the system's root certificates, so nothing is linked for it. General > Check for Updates turns it off.

#include <switch.h>

#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <atomic>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>
#include <variant>

#include "librecomp/config.hpp"
#include "recompui/recompui.h"

#ifndef NX_UPDATE_REPO
#define NX_UPDATE_REPO ""
#endif
#ifndef NX_APP_VERSION
#define NX_APP_VERSION "0.0.0"
#endif

namespace {
    constexpr char Host[] = "api.github.com";
    const std::string check_option = "nx_check_updates";

    std::atomic<bool> check_enabled{true};
    std::atomic<int> state{0}; // 0 nothing yet, 1 a newer release in newest, 2 shown
    char newest[32];

    int parse_version(const char* text, int out[3]) {
        out[0] = out[1] = out[2] = 0;
        if (*text == 'v' || *text == 'V')
            text++;
        return sscanf(text, "%d.%d.%d", &out[0], &out[1], &out[2]);
    }

    bool is_newer(const char* tag) {
        int theirs[3], ours[3];
        if (parse_version(tag, theirs) < 2 || parse_version(NX_APP_VERSION, ours) < 2)
            return false;
        for (int i = 0; i < 3; i++)
            if (theirs[i] != ours[i])
                return theirs[i] > ours[i];
        return false;
    }

    // The newest release's "tag_name". False on any failure (no network, a timeout, no release yet).
    bool fetch_latest_tag(char* tag, size_t tag_size) {
        bool ok = false;
        addrinfo hints{};
        hints.ai_family = AF_INET;
        hints.ai_socktype = SOCK_STREAM;
        addrinfo* addr = nullptr;
        if (getaddrinfo(Host, "443", &hints, &addr) != 0 || addr == nullptr)
            return false;
        const int sock = socket(AF_INET, SOCK_STREAM, 0);
        if (sock < 0) {
            freeaddrinfo(addr);
            return false;
        }
        timeval timeout{};
        timeout.tv_sec = 10;
        setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof timeout);
        setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof timeout);
        const bool connected = connect(sock, addr->ai_addr, addr->ai_addrlen) == 0;
        freeaddrinfo(addr);
        if (!connected) {
            close(sock);
            return false;
        }

        SslContext context;
        SslConnection connection;
        if (R_FAILED(sslCreateContext(&context, SslVersion_Auto))) {
            close(sock);
            return false;
        }
        if (R_SUCCEEDED(sslContextCreateConnection(&context, &connection))) {
            // The ssl service takes the socket over.
            if (socketSslConnectionSetSocketDescriptor(&connection, sock) >= 0
                && R_SUCCEEDED(sslConnectionSetHostName(&connection, Host, sizeof Host))
                && R_SUCCEEDED(sslConnectionSetIoMode(&connection, SslIoMode_Blocking))
                && R_SUCCEEDED(sslConnectionDoHandshake(&connection, nullptr, nullptr, nullptr, 0))) {
                const std::string request = std::string("GET /repos/") + NX_UPDATE_REPO + "/releases/latest HTTP/1.1\r\n"
                                            "Host: " + Host + "\r\n"
                                            "User-Agent: " NX_APP_ID "\r\n"
                                            "Accept: application/vnd.github+json\r\n"
                                            "Connection: close\r\n\r\n";
                u32 written = 0;
                if (R_SUCCEEDED(sslConnectionWrite(&connection, request.data(), request.size(), &written))) {
                    // The tag is near the top of the release's JSON: 16 KiB is plenty.
                    static char response[16 * 1024];
                    size_t total = 0;
                    u32 got = 0;
                    while (total < sizeof response - 1
                           && R_SUCCEEDED(sslConnectionRead(&connection, response + total, sizeof response - 1 - total, &got))
                           && got > 0) {
                        total += got;
                        response[total] = '\0';
                        const char* key = strstr(response, "\"tag_name\"");
                        if (key != nullptr && strstr(key, "\",") != nullptr)
                            break;
                    }
                    response[total] = '\0';
                    const char* key = strstr(response, "\"tag_name\"");
                    if (strncmp(response, "HTTP/1.1 200", 12) == 0 && key != nullptr) {
                        const char* start = strchr(key + 10, '"');
                        const char* end = start != nullptr ? strchr(start + 1, '"') : nullptr;
                        if (end != nullptr && (size_t)(end - start - 1) < tag_size) {
                            memcpy(tag, start + 1, (size_t)(end - start - 1));
                            tag[end - start - 1] = '\0';
                            ok = true;
                        }
                    }
                }
            }
            sslConnectionClose(&connection);
        } else {
            close(sock);
        }
        sslContextClose(&context);
        return ok;
    }

    void check() {
        if (R_FAILED(sslInitialize(1))) {
            printf("[nx] update check: no ssl service\n");
            return;
        }
        char tag[sizeof newest];
        if (fetch_latest_tag(tag, sizeof tag)) {
            printf("[nx] update check: newest release %s, this build %s\n", tag, NX_APP_VERSION);
            if (is_newer(tag)) {
                memcpy(newest, tag, sizeof tag);
                state.store(1);
            }
        } else {
            printf("[nx] update check: no answer\n");
        }
        sslExit();
    }

    bool as_bool(const recomp::config::ConfigValueVariant& value) {
        if (const bool* b = std::get_if<bool>(&value))
            return *b;
        return true;
    }
}

void nx_update_add_option(recomp::config::Config& general) {
    if (NX_UPDATE_REPO[0] == '\0')
        return; // no repository to ask
    general.add_bool_option(
        check_option,
        "Check for Updates",
        "At each start, asks GitHub whether a newer version of the Switch port is out, and says so if it is.",
        true);
    general.add_option_change_callback(check_option,
        [](recomp::config::ConfigValueVariant cur_value, recomp::config::ConfigValueVariant,
            recomp::config::OptionChangeContext change_context) {
            if (change_context != recomp::config::OptionChangeContext::Temporary)
                check_enabled.store(as_bool(cur_value));
        });
}

// From the game's input poll (nx_input.cpp): starts the check once the settings are read, and shows its answer.
void nx_update_poll() {
    static bool started = false;
    if (!started) {
        started = true;
        if (NX_UPDATE_REPO[0] != '\0' && check_enabled.load())
            std::thread(check).detach();
    }
    if (state.load() == 1) {
        state.store(2);
        recompui::open_info_prompt(
            "Update available",
            std::string("Version ") + newest + " of the Switch port is out (this one is " NX_APP_VERSION
                "):<br/>github.com/" NX_UPDATE_REPO "/releases",
            "OK", []() {});
    }
}
