#pragma once
#include <string>

void log_init(const std::wstring& path);
void logf(const char* fmt, ...);
std::wstring module_dir();  // folder of this DLL, with trailing backslash
