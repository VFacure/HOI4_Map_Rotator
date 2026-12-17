#include "proxy.h"

#include <cwchar>

namespace hoi4_rotator {

std::wstring GetModulePath(HMODULE module) {
    std::wstring path(32768, L'\0');
    const DWORD n = GetModuleFileNameW(module, path.data(), static_cast<DWORD>(path.size()));
    if (n == 0 || n >= path.size()) {
        return {};
    }
    path.resize(n);
    return path;
}

std::wstring GetModuleDirectory(HMODULE module) {
    const std::wstring path = GetModulePath(module);
    if (path.empty()) {
        return {};
    }
    const std::size_t slash = path.find_last_of(L"\\/");
    if (slash == std::wstring::npos) {
        return {};
    }
    return path.substr(0, slash + 1);
}

bool IsTargetGameProcess() {
    const std::wstring path = GetModulePath(nullptr);
    if (path.empty()) {
        return false;
    }
    const wchar_t* base = path.c_str();
    for (const wchar_t* p = path.c_str(); *p != L'\0'; ++p) {
        if (*p == L'\\' || *p == L'/') {
            base = p + 1;
        }
    }
    return _wcsicmp(base, L"hoi4.exe") == 0;
}

std::string WideToUtf8(const std::wstring& text) {
    if (text.empty()) {
        return {};
    }
    const int n = WideCharToMultiByte(
        CP_UTF8, 0, text.data(), static_cast<int>(text.size()),
        nullptr, 0, nullptr, nullptr);
    if (n <= 0) {
        return {};
    }
    std::string out(static_cast<std::size_t>(n), '\0');
    WideCharToMultiByte(
        CP_UTF8, 0, text.data(), static_cast<int>(text.size()),
        out.data(), n, nullptr, nullptr);
    return out;
}

}  // namespace hoi4_rotator
