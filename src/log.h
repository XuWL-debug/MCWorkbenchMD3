#pragma once
#include <string>

namespace applog {

// 设置日志目录(默认 exe 同目录)
void Init(const std::wstring& dir);
void Info(const std::string& msg);
void Error(const std::string& msg);
void Error(const std::string& msg, const std::string& detail);
std::wstring LogPath();
void Clear();

} // namespace applog
