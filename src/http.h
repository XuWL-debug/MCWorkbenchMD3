#pragma once
#include <string>
#include <vector>
#include <map>

namespace net {

struct Response {
    int status = 0;
    std::string body;
    std::multimap<std::string, std::string> headers;
    std::string error;   // 非空表示请求失败(网络层)

    bool ok() const { return error.empty() && status >= 200 && status < 300; }
    std::string header(const std::string& name) const;
    std::string headerLower(const std::string& lowerName) const;
};

struct Request {
    std::string method = "GET";
    std::string url;
    std::vector<std::pair<std::string, std::string>> headers;
    std::string body;             // 原始字节
    std::string contentType;      // 可选
    int timeoutMs = 40000;
    std::string proxy;            // 例如 "127.0.0.1:7890", 空表示直连
};

// 执行请求(阻塞)。成功时 resp.error 为空。
Response Send(const Request& req);

// 并发探测代理是否可用(用于自动决定直连/代理)
bool ProxyAlive(const std::string& proxy, int timeoutMs = 1500);

std::string UrlEncode(const std::string& s);

} // namespace net
