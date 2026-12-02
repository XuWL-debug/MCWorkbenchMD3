#pragma once
#include <string>
#include <vector>

namespace cfg {

struct HistoryItem {
    std::string time;        // 时间戳字符串
    std::string resName;     // 资源名
    std::string itemId;      // 网易 itemId
    std::string skinPath;    // 本地皮肤缓存路径(可为空)
    std::string bodyType;    // normal/slim
    std::string priceType;   // free/diamond
    int price = 0;
    int tier = 300;
    std::string intro;       // 简介
    bool reviewed = false;   // 是否已送审
};

struct Config {
    std::string saveDir;
    std::string cookie;
    std::string resName;
    std::string bodyType = "normal";
    std::string priceType = "free";
    int tier = 300;
    std::string intro;
    std::string iconMode = "body";
    std::string proxy = "127.0.0.1:7890";
    bool useProxy = true;
    std::vector<HistoryItem> history;

    bool Load(const std::wstring& path);
    bool Save(const std::wstring& path) const;
    void AddHistory(const HistoryItem& it, size_t maxKeep = 50);
};

std::string NowString();

} // namespace cfg
