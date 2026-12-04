#ifndef NOMINMAX
#define NOMINMAX  // windows.h must not define min/max macros (breaks std::min/std::max on MSVC)
#endif
#include "spiceapi.h"
#include "log.h"
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <atomic>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <chrono>
#include <thread>

namespace spiceapi {

class RC4 {
public:
    explicit RC4(const std::string& key) {
        for (int i = 0; i < 256; i++) s_[i] = (uint8_t)i;
        for (int i = 0, j = 0; i < 256; i++) {
            j = (j + s_[i] + (uint8_t)key[i % key.size()]) & 0xFF;
            std::swap(s_[i], s_[j]);
        }
    }
    void crypt(uint8_t* d, size_t n) {
        for (size_t k = 0; k < n; k++) {
            a_ = (a_ + 1) & 0xFF;
            b_ = (b_ + s_[a_]) & 0xFF;
            std::swap(s_[a_], s_[b_]);
            d[k] ^= s_[(s_[a_] + s_[b_]) & 0xFF];
        }
    }
private:
    uint8_t s_[256];
    int a_ = 0, b_ = 0;
};

static std::string g_host;
static int g_port = 0;
static std::string g_pass;
static int g_unit = 0;
static std::atomic<bool> g_connected{false};

static std::mutex g_mtx;
static std::condition_variable g_cv;
static std::deque<char> g_queue;  // key to hold, or 0 = release

static SOCKET g_sock = INVALID_SOCKET;
static RC4* g_rc4 = nullptr;
static int g_req_id = 1;

static void disconnect() {
    if (g_sock != INVALID_SOCKET) closesocket(g_sock);
    g_sock = INVALID_SOCKET;
    delete g_rc4;
    g_rc4 = nullptr;
    g_connected = false;
}

static bool connect_api() {
    disconnect();
    addrinfo hints = {};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    addrinfo* res = nullptr;
    if (getaddrinfo(g_host.c_str(), std::to_string(g_port).c_str(), &hints, &res) != 0) return false;
    SOCKET s = socket(res->ai_family, res->ai_socktype, res->ai_protocol);
    bool ok = s != INVALID_SOCKET && connect(s, res->ai_addr, (int)res->ai_addrlen) == 0;
    freeaddrinfo(res);
    if (!ok) {
        if (s != INVALID_SOCKET) closesocket(s);
        return false;
    }
    DWORD tmo = 2000;
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (const char*)&tmo, sizeof(tmo));
    BOOL nd = TRUE;
    setsockopt(s, IPPROTO_TCP, TCP_NODELAY, (const char*)&nd, sizeof(nd));
    g_sock = s;
    if (!g_pass.empty()) g_rc4 = new RC4(g_pass);
    g_connected = true;
    logf("spiceapi: connected to %s:%d", g_host.c_str(), g_port);
    return true;
}

// Sends one request and waits for its reply (messages end with a NUL byte).
static bool request(const std::string& json) {
    std::string data = json;
    data.push_back('\0');
    if (g_rc4) g_rc4->crypt((uint8_t*)&data[0], data.size());
    size_t sent = 0;
    while (sent < data.size()) {
        int r = send(g_sock, data.data() + sent, (int)(data.size() - sent), 0);
        if (r <= 0) return false;
        sent += r;
    }
    std::string reply;
    for (;;) {
        char c;
        int r = recv(g_sock, &c, 1, 0);
        if (r <= 0) return false;
        if (g_rc4) g_rc4->crypt((uint8_t*)&c, 1);
        if (c == '\0') break;
        reply.push_back(c);
        if (reply.size() > 65536) return false;
    }
    if (reply.empty() || reply[0] != '{') return false;  // wrong password decrypts to garbage
    if (reply.find("\"errors\":[]") == std::string::npos && reply.find("\"errors\": []") == std::string::npos) {
        logf("spiceapi: reply %s", reply.substr(0, 300).c_str());
    }
    return true;
}

static bool send_keypad(char key) {
    std::string json = "{\"id\":" + std::to_string(g_req_id++) +
                       ",\"module\":\"keypads\",\"function\":\"set\",\"params\":[" +
                       std::to_string(g_unit);
    if (key) json += std::string(",\"") + key + "\"";
    json += "]}";
    for (int attempt = 0; attempt < 2; attempt++) {
        if (g_sock == INVALID_SOCKET && !connect_api()) continue;
        if (request(json)) return true;
        logf("spiceapi: request failed, reconnecting");
        disconnect();
    }
    return false;
}

static std::atomic<bool> g_reconnect_now{false};

static bool heartbeat() {
    std::string json = "{\"id\":" + std::to_string(g_req_id++) +
                       ",\"module\":\"info\",\"function\":\"avs\",\"params\":[]}";
    return request(json);
}

// Keeps a connection open: retries every 3 s while disconnected, and checks a live
// connection with a cheap request every 5 s so the panel shows the real state.
static void worker() {
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);
    ULONGLONG pressed_at = 0, last_try = 0, last_ok = 0;
    bool logged_fail = false;
    for (;;) {
        char key = -1;
        {
            std::unique_lock<std::mutex> lk(g_mtx);
            g_cv.wait_for(lk, std::chrono::milliseconds(500),
                          [] { return !g_queue.empty() || g_reconnect_now.load(); });
            if (!g_queue.empty()) {
                key = g_queue.front();
                g_queue.pop_front();
            }
        }
        ULONGLONG now = GetTickCount64();
        if (g_reconnect_now.exchange(false)) {
            disconnect();
            last_try = 0;
        }
        if (key != -1) {
            if (key == 0) {
                // Hold every key at least 80 ms so the game sees it.
                ULONGLONG held = GetTickCount64() - pressed_at;
                if (held < 80) Sleep((DWORD)(80 - held));
            }
            if (send_keypad(key)) {
                last_ok = GetTickCount64();
            } else {
                logf("spiceapi: could not send keypad %c", key ? key : '-');
            }
            if (key) pressed_at = GetTickCount64();
            continue;
        }
        if (g_sock == INVALID_SOCKET) {
            if (now - last_try >= 3000) {
                last_try = now;
                if (connect_api()) {
                    if (heartbeat()) {
                        last_ok = now;
                        logged_fail = false;
                    } else {
                        logf("spiceapi: connected but no valid reply (wrong password?)");
                        disconnect();
                    }
                } else if (!logged_fail) {
                    logf("spiceapi: can't connect to %s:%d, retrying every 3 s", g_host.c_str(), g_port);
                    logged_fail = true;
                }
            }
        } else if (now - last_ok >= 5000) {
            if (heartbeat()) {
                last_ok = now;
            } else {
                logf("spiceapi: connection lost, reconnecting");
                disconnect();
                last_try = 0;
            }
        }
    }
}

void reconnect() {
    g_reconnect_now = true;
    g_cv.notify_one();
}

void start(const std::string& host, int port, const std::string& password, int keypad_unit) {
    g_host = host;
    g_port = port;
    g_pass = password;
    g_unit = keypad_unit;
    if (port <= 0) {
        logf("spiceapi: disabled (port=0)");
        return;
    }
    std::thread(worker).detach();
}

static void push(char k) {
    if (g_port <= 0) return;
    {
        std::lock_guard<std::mutex> lk(g_mtx);
        if (g_queue.size() > 32) g_queue.clear();
        g_queue.push_back(k);
    }
    g_cv.notify_one();
}

void key_down(char key) { push(key); }
void key_up() { push(0); }
bool enabled() { return g_port > 0; }
bool connected() { return g_connected.load(); }

} // namespace spiceapi
