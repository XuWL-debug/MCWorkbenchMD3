#include "http.h"
#include <windows.h>
#include <winhttp.h>
#include <algorithm>
#pragma comment(lib, "winhttp.lib")

namespace net {

static std::wstring W(const std::string& s) {
    if (s.empty()) return std::wstring();
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &w[0], n);
    return w;
}

std::string Response::header(const std::string& name) const {
    auto it = headers.find(name);
    return it == headers.end() ? std::string() : it->second;
}

std::string Response::headerLower(const std::string& lowerName) const {
    for (auto& kv : headers) {
        std::string k = kv.first;
        std::transform(k.begin(), k.end(), k.begin(), ::tolower);
        if (k == lowerName) return kv.second;
    }
    return std::string();
}

struct UrlParts {
    bool https = false;
    std::wstring host;
    std::wstring path;
    INTERNET_PORT port = 0;
};

static bool ParseUrl(const std::string& url, UrlParts& out) {
    std::string u = url;
    if (u.rfind("https://", 0) == 0) { out.https = true; out.port = 443; u = u.substr(8); }
    else if (u.rfind("http://", 0) == 0) { out.https = false; out.port = 80; u = u.substr(7); }
    else return false;

    size_t slash = u.find('/');
    std::string hostPort = slash == std::string::npos ? u : u.substr(0, slash);
    std::string pathPart = slash == std::string::npos ? "/" : u.substr(slash);

    size_t colon = hostPort.find(':');
    if (colon != std::string::npos) {
        out.port = (INTERNET_PORT)atoi(hostPort.c_str() + colon + 1);
        hostPort = hostPort.substr(0, colon);
    }
    out.host = W(hostPort);
    out.path = W(pathPart);
    return !out.host.empty();
}

Response Send(const Request& req) {
    Response resp;
    UrlParts parts;
    if (!ParseUrl(req.url, parts)) { resp.error = "URL 格式错误"; return resp; }

    HINTERNET session = nullptr;
    if (!req.proxy.empty()) {
        std::wstring p = W(req.proxy);
        session = WinHttpOpen(L"SkinGrabberCPP/1.0",
                              WINHTTP_ACCESS_TYPE_NAMED_PROXY, p.c_str(), WINHTTP_NO_PROXY_BYPASS, 0);
    }
    if (!session) {
        session = WinHttpOpen(L"SkinGrabberCPP/1.0",
                              WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                              WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    }
    if (!session) { resp.error = "初始化网络失败"; return resp; }

    WinHttpSetTimeouts(session, req.timeoutMs, req.timeoutMs, req.timeoutMs, req.timeoutMs);

    HINTERNET conn = WinHttpConnect(session, parts.host.c_str(), parts.port, 0);
    if (!conn) { WinHttpCloseHandle(session); resp.error = "连接失败"; return resp; }

    DWORD flags = parts.https ? WINHTTP_FLAG_SECURE : 0;
    std::wstring method = W(req.method);
    HINTERNET request = WinHttpOpenRequest(conn, method.c_str(), parts.path.c_str(),
                                           nullptr, WINHTTP_NO_REFERER,
                                           WINHTTP_DEFAULT_ACCEPT_TYPES, flags);
    if (!request) {
        WinHttpCloseHandle(conn); WinHttpCloseHandle(session);
        resp.error = "创建请求失败"; return resp;
    }

    // 忽略证书吊销检查(部分网络环境会因此超时)
    DWORD secFlags = SECURITY_FLAG_IGNORE_CERT_CN_INVALID |
                     SECURITY_FLAG_IGNORE_CERT_DATE_INVALID |
                     SECURITY_FLAG_IGNORE_UNKNOWN_CA;
    WinHttpSetOption(request, WINHTTP_OPTION_SECURITY_FLAGS, &secFlags, sizeof(secFlags));

    std::wstring allHeaders;
    for (auto& h : req.headers) allHeaders += W(h.first + ": " + h.second) + L"\r\n";
    if (!req.contentType.empty())
        allHeaders += W("Content-Type: " + req.contentType) + L"\r\n";

    BOOL sent = WinHttpSendRequest(request,
        allHeaders.empty() ? WINHTTP_NO_ADDITIONAL_HEADERS : allHeaders.c_str(),
        allHeaders.empty() ? 0 : (DWORD)-1L,
        req.body.empty() ? WINHTTP_NO_REQUEST_DATA : (LPVOID)req.body.data(),
        (DWORD)req.body.size(), (DWORD)req.body.size(), 0);

    if (!sent) {
        resp.error = "发送请求失败(网络不通或被拦截)";
        WinHttpCloseHandle(request); WinHttpCloseHandle(conn); WinHttpCloseHandle(session);
        return resp;
    }

    if (!WinHttpReceiveResponse(request, nullptr)) {
        resp.error = "接收响应失败";
        WinHttpCloseHandle(request); WinHttpCloseHandle(conn); WinHttpCloseHandle(session);
        return resp;
    }

    DWORD statusCode = 0, sz = sizeof(statusCode);
    WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                        WINHTTP_HEADER_NAME_BY_INDEX, &statusCode, &sz, WINHTTP_NO_HEADER_INDEX);
    resp.status = (int)statusCode;

    // 收集响应头
    DWORD hdrSize = 0;
    WinHttpQueryHeaders(request, WINHTTP_QUERY_RAW_HEADERS_CRLF,
                        WINHTTP_HEADER_NAME_BY_INDEX, nullptr, &hdrSize, WINHTTP_NO_HEADER_INDEX);
    if (hdrSize > 0) {
        std::vector<wchar_t> buf(hdrSize / sizeof(wchar_t) + 2);
        if (WinHttpQueryHeaders(request, WINHTTP_QUERY_RAW_HEADERS_CRLF,
                                WINHTTP_HEADER_NAME_BY_INDEX, buf.data(), &hdrSize,
                                WINHTTP_NO_HEADER_INDEX)) {
            std::wstring raw(buf.data());
            size_t pos = 0;
            while (pos < raw.size()) {
                size_t eol = raw.find(L"\r\n", pos);
                if (eol == std::wstring::npos) break;
                std::wstring line = raw.substr(pos, eol - pos);
                pos = eol + 2;
                size_t c = line.find(L':');
                if (c == std::wstring::npos) continue;
                std::wstring wk = line.substr(0, c), wv = line.substr(c + 1);
                while (!wv.empty() && (wv[0] == L' ')) wv.erase(0, 1);
                int n1 = WideCharToMultiByte(CP_UTF8, 0, wk.c_str(), (int)wk.size(), nullptr, 0, nullptr, nullptr);
                std::string k(n1, '\0'); WideCharToMultiByte(CP_UTF8, 0, wk.c_str(), (int)wk.size(), &k[0], n1, nullptr, nullptr);
                int n2 = WideCharToMultiByte(CP_UTF8, 0, wv.c_str(), (int)wv.size(), nullptr, 0, nullptr, nullptr);
                std::string v(n2, '\0'); WideCharToMultiByte(CP_UTF8, 0, wv.c_str(), (int)wv.size(), &v[0], n2, nullptr, nullptr);
                resp.headers.emplace(k, v);
            }
        }
    }

    // 读 body
    std::string data;
    for (;;) {
        DWORD avail = 0;
        if (!WinHttpQueryDataAvailable(request, &avail)) break;
        if (avail == 0) break;
        std::vector<char> chunk(avail);
        DWORD read = 0;
        if (!WinHttpReadData(request, chunk.data(), avail, &read)) break;
        if (read == 0) break;
        data.append(chunk.data(), read);
    }
    resp.body = std::move(data);

    WinHttpCloseHandle(request);
    WinHttpCloseHandle(conn);
    WinHttpCloseHandle(session);
    return resp;
}

bool ProxyAlive(const std::string& proxy, int timeoutMs) {
    if (proxy.empty()) return false;
    Request req;
    req.method = "GET";
    req.url = "http://www.gstatic.com/generate_204";
    req.proxy = proxy;
    req.timeoutMs = timeoutMs;
    Response r = Send(req);
    return r.error.empty();
}

std::string UrlEncode(const std::string& s) {
    static const char* hex = "0123456789ABCDEF";
    std::string o;
    for (unsigned char c : s) {
        if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') o += (char)c;
        else { o += '%'; o += hex[c >> 4]; o += hex[c & 15]; }
    }
    return o;
}

} // namespace net
