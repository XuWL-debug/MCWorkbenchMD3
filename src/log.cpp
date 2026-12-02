#include "log.h"
#include <windows.h>
#include <cstdio>
#include <mutex>
#include <vector>

namespace applog {

static std::wstring g_dir;
static std::mutex g_mtx;

static std::wstring ExeDir() {
    wchar_t buf[MAX_PATH]{};
    GetModuleFileNameW(nullptr, buf, MAX_PATH);
    std::wstring p(buf);
    size_t s = p.find_last_of(L"\\/");
    return s == std::wstring::npos ? L"." : p.substr(0, s);
}

void Init(const std::wstring& dir) {
    g_dir = dir.empty() ? ExeDir() : dir;
    CreateDirectoryW(g_dir.c_str(), nullptr);
}

std::wstring LogPath() { return (g_dir.empty() ? ExeDir() : g_dir) + L"\\error.log"; }

static std::string Now() {
    SYSTEMTIME st; GetLocalTime(&st);
    char buf[64];
    snprintf(buf, sizeof(buf), "%04d-%02d-%02d %02d:%02d:%02d",
             st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
    return buf;
}

static void Write(const char* level, const std::string& msg, const std::string& detail) {
    std::lock_guard<std::mutex> lk(g_mtx);
    std::string line = "[" + Now() + "] [" + level + "] " + msg;
    if (!detail.empty()) line += "  |  " + detail;
    line += "\r\n";

    // 控制台
    OutputDebugStringA(line.c_str());

    // 文件 (UTF-8, 首次写 BOM 便于记事本识别)
    HANDLE f = CreateFileW(LogPath().c_str(), FILE_APPEND_DATA, FILE_SHARE_READ,
                           nullptr, OPEN_ALWAYS, 0, nullptr);
    if (f != INVALID_HANDLE_VALUE) {
        SetFilePointer(f, 0, nullptr, FILE_END);
        LARGE_INTEGER sz{}; GetFileSizeEx(f, &sz);
        DWORD wr = 0;
        if (sz.QuadPart == 0) {
            const unsigned char bom[3] = { 0xEF, 0xBB, 0xBF };
            WriteFile(f, bom, 3, &wr, nullptr);
        }
        WriteFile(f, line.data(), (DWORD)line.size(), &wr, nullptr);
        CloseHandle(f);
    }
}

void Info(const std::string& msg) { Write("INFO", msg, ""); }
void Error(const std::string& msg) { Write("ERROR", msg, ""); }
void Error(const std::string& msg, const std::string& detail) { Write("ERROR", msg, detail); }

void Clear() {
    std::lock_guard<std::mutex> lk(g_mtx);
    DeleteFileW(LogPath().c_str());
}

} // namespace applog
