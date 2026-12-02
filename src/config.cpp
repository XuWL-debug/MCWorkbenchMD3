#include "config.h"
#include "../src/json.h"
#include <windows.h>
#include <fstream>
#include <sstream>
#include <ctime>

namespace cfg {

static std::string W2A(const std::wstring& w) {
    if (w.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), &s[0], n, nullptr, nullptr);
    return s;
}
static std::wstring A2W(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &w[0], n);
    return w;
}

std::string NowString() {
    time_t t = time(nullptr);
    tm lt{};
    localtime_s(&lt, &t);
    char buf[32];
    strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &lt);
    return buf;
}

bool Config::Load(const std::wstring& path) {
    HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                           OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER sz; GetFileSizeEx(f, &sz);
    std::string buf((size_t)sz.QuadPart, '\0');
    DWORD rd = 0;
    ReadFile(f, &buf[0], (DWORD)buf.size(), &rd, nullptr);
    CloseHandle(f);
    buf.resize(rd);
    if (buf.empty()) return false;

    json::Value v = json::Parse(buf);
    if (!v.isObj()) return false;

    saveDir   = v.getStr("saveDir", saveDir);
    cookie    = v.getStr("cookie", cookie);
    resName   = v.getStr("resName", resName);
    bodyType  = v.getStr("bodyType", bodyType);
    priceType = v.getStr("priceType", priceType);
    tier      = (int)v.getNum("tier", tier);
    intro     = v.getStr("intro", intro);
    iconMode  = v.getStr("iconMode", iconMode);
    proxy     = v.getStr("proxy", proxy);
    useProxy  = v.getBool("useProxy", useProxy);

    if (auto h = v.get("history"); h && h->isArr()) {
        history.clear();
        for (auto& it : h->arr) {
            if (!it.isObj()) continue;
            HistoryItem hi;
            hi.time     = it.getStr("time");
            hi.resName  = it.getStr("resName");
            hi.itemId   = it.getStr("itemId");
            hi.skinPath = it.getStr("skinPath");
            hi.bodyType = it.getStr("bodyType", "normal");
            hi.priceType= it.getStr("priceType", "free");
            hi.price    = (int)it.getNum("price", 0);
            hi.tier     = (int)it.getNum("tier", 300);
            hi.intro    = it.getStr("intro");
            hi.reviewed = it.getBool("reviewed", false);
            history.push_back(hi);
        }
    }
    return true;
}

bool Config::Save(const std::wstring& path) const {
    json::Value v = json::Value::Obj();
    v.set("saveDir", saveDir);
    v.set("cookie", cookie);
    v.set("resName", resName);
    v.set("bodyType", bodyType);
    v.set("priceType", priceType);
    v.set("tier", tier);
    v.set("intro", intro);
    v.set("iconMode", iconMode);
    v.set("proxy", proxy);
    v.set("useProxy", useProxy);

    json::Value arr = json::Value::Arr();
    for (auto& hi : history) {
        json::Value o = json::Value::Obj();
        o.set("time", hi.time);
        o.set("resName", hi.resName);
        o.set("itemId", hi.itemId);
        o.set("skinPath", hi.skinPath);
        o.set("bodyType", hi.bodyType);
        o.set("priceType", hi.priceType);
        o.set("price", hi.price);
        o.set("tier", hi.tier);
        o.set("intro", hi.intro);
        o.set("reviewed", hi.reviewed);
        arr.push(o);
    }
    v.set("history", arr);

    std::string data = json::Dump(v, true);
    HANDLE f = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr,
                           CREATE_ALWAYS, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    DWORD wr = 0;
    WriteFile(f, data.data(), (DWORD)data.size(), &wr, nullptr);
    CloseHandle(f);
    return wr == data.size();
}

void Config::AddHistory(const HistoryItem& it, size_t maxKeep) {
    history.insert(history.begin(), it);
    if (history.size() > maxKeep) history.resize(maxKeep);
}

} // namespace cfg
