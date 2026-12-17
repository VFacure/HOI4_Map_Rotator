#include "log.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <mutex>

namespace hoi4_rotator {
namespace {

std::mutex g_log_mutex;
HANDLE g_log_file = INVALID_HANDLE_VALUE;

void WriteLocked(const char* message) {
    if (g_log_file == INVALID_HANDLE_VALUE || !message) {
        return;
    }
    SYSTEMTIME st{};
    GetLocalTime(&st);
    char header[48];
    int hlen = std::snprintf(
        header, sizeof(header), "[%04u-%02u-%02u %02u:%02u:%02u.%03u] ",
        st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
    if (hlen < 0) {
        return;
    }

    std::size_t mlen = std::strlen(message);
    while (mlen > 0 && (message[mlen - 1] == '\r' || message[mlen - 1] == '\n')) {
        --mlen;
    }

    DWORD written = 0;
    WriteFile(g_log_file, header, static_cast<DWORD>(hlen), &written, nullptr);
    if (mlen > 0) {
        WriteFile(g_log_file, message, static_cast<DWORD>(mlen), &written, nullptr);
    }
    const char crlf[2] = {'\r', '\n'};
    WriteFile(g_log_file, crlf, 2, &written, nullptr);
}

}  // namespace

bool LogOpen(const std::wstring& path) {
    std::lock_guard<std::mutex> lock(g_log_mutex);
    if (g_log_file != INVALID_HANDLE_VALUE) {
        CloseHandle(g_log_file);
        g_log_file = INVALID_HANDLE_VALUE;
    }
    g_log_file = CreateFileW(
        path.c_str(),
        GENERIC_WRITE,
        FILE_SHARE_READ | FILE_SHARE_WRITE,
        nullptr,
        CREATE_ALWAYS,
        FILE_ATTRIBUTE_NORMAL,
        nullptr);
    return g_log_file != INVALID_HANDLE_VALUE;
}

void LogClose() {
    std::lock_guard<std::mutex> lock(g_log_mutex);
    if (g_log_file != INVALID_HANDLE_VALUE) {
        CloseHandle(g_log_file);
        g_log_file = INVALID_HANDLE_VALUE;
    }
}

void LogMessage(const char* message) {
    std::lock_guard<std::mutex> lock(g_log_mutex);
    WriteLocked(message);
}

void LogPrintf(const char* fmt, ...) {
    if (!fmt) {
        return;
    }
    char buf[1024];
    va_list args;
    va_start(args, fmt);
    int n = std::vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    if (n < 0) {
        return;
    }
    buf[sizeof(buf) - 1] = '\0';
    LogMessage(buf);
}

}  // namespace hoi4_rotator
