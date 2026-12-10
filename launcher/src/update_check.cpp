#include "update_check.h"

#include <atomic>
#include <cstdlib>
#include <mutex>
#include <thread>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <winhttp.h>
#endif

namespace {

std::vector<int> parts(const std::string& v) {
    std::vector<int> out;
    size_t i = (!v.empty() && (v[0] == 'v' || v[0] == 'V')) ? 1 : 0;
    while (i < v.size() && out.size() < 4) {
        if (v[i] < '0' || v[i] > '9') break;
        int n = 0;
        while (i < v.size() && v[i] >= '0' && v[i] <= '9') n = n * 10 + (v[i++] - '0');
        out.push_back(n);
        if (i < v.size() && v[i] == '.') ++i;
        else break;
    }
    return out;
}

// Valor de texto de la primera "key": "..." del JSON (sin escapes raros: tags y URLs).
bool json_string(const std::string& json, const std::string& key, std::string& out) {
    const std::string k = "\"" + key + "\"";
    size_t p = json.find(k);
    if (p == std::string::npos) return false;
    p = json.find(':', p + k.size());
    if (p == std::string::npos) return false;
    p = json.find('"', p);
    if (p == std::string::npos) return false;
    const size_t e = json.find('"', p + 1);
    if (e == std::string::npos) return false;
    out = json.substr(p + 1, e - p - 1);
    return true;
}

std::mutex g_mutex;
bool g_ready = false;
bool g_delivered = false;
UpdateInfo g_info;
std::atomic<bool> g_started{false};

#ifdef _WIN32
bool http_get(const std::wstring& host, const std::wstring& path, std::string& body) {
    HINTERNET s = WinHttpOpen(L"SyphonFilterRecomped-launcher", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                              WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!s) return false;
    WinHttpSetTimeouts(s, 5000, 5000, 5000, 5000);
    bool ok = false;
    if (HINTERNET c = WinHttpConnect(s, host.c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0)) {
        if (HINTERNET r = WinHttpOpenRequest(c, L"GET", path.c_str(), nullptr, WINHTTP_NO_REFERER,
                                             WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE)) {
            const wchar_t* hdr = L"Accept: application/vnd.github+json\r\n";
            if (WinHttpSendRequest(r, hdr, (DWORD)-1L, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
                WinHttpReceiveResponse(r, nullptr)) {
                DWORD status = 0, len = sizeof status;
                WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                                    WINHTTP_HEADER_NAME_BY_INDEX, &status, &len, WINHTTP_NO_HEADER_INDEX);
                DWORD avail = 0;
                while (WinHttpQueryDataAvailable(r, &avail) && avail > 0 && body.size() < (1u << 20)) {
                    std::string chunk(avail, '\0');
                    DWORD got = 0;
                    if (!WinHttpReadData(r, chunk.data(), avail, &got) || got == 0) break;
                    body.append(chunk.data(), got);
                }
                ok = status == 200;
            }
            WinHttpCloseHandle(r);
        }
        WinHttpCloseHandle(c);
    }
    WinHttpCloseHandle(s);
    return ok;
}
#endif

}  // namespace

bool version_newer(const std::string& latest, const std::string& current) {
    std::vector<int> a = parts(latest), b = parts(current);
    if (a.empty() || b.empty()) return false;
    a.resize(4, 0);
    b.resize(4, 0);
    return a > b;
}

bool parse_latest_release(const std::string& json, UpdateInfo& out) {
    return json_string(json, "tag_name", out.tag) && json_string(json, "html_url", out.url);
}

void start_update_check(const std::string& repo, const std::string& current_version) {
#ifdef _WIN32
    if (g_started.exchange(true) || repo.empty() || current_version.empty()) return;
    std::thread([repo, current_version] {
        std::string body;
        const std::wstring path = L"/repos/" + std::wstring(repo.begin(), repo.end()) + L"/releases/latest";
        UpdateInfo info;
        if (!http_get(L"api.github.com", path, body) || !parse_latest_release(body, info)) return;
        if (!version_newer(info.tag, current_version)) return;
        // Solo enlaces del propio repo: el botón "Descargar" abre esta URL.
        if (info.url.rfind("https://github.com/" + repo + "/", 0) != 0) return;
        std::lock_guard<std::mutex> lock(g_mutex);
        g_info = info;
        g_ready = true;
    }).detach();
#else
    (void)repo;
    (void)current_version;
#endif
}

bool poll_update(UpdateInfo& out) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!g_ready || g_delivered) return false;
    g_delivered = true;
    out = g_info;
    return true;
}
