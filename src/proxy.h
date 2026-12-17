#pragma once

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <string>

namespace hoi4_rotator {

// Returns the full path of `module` (or the main executable if `module == nullptr`).
std::wstring GetModulePath(HMODULE module);

// Returns the directory containing `module`, with a trailing backslash.
std::wstring GetModuleDirectory(HMODULE module);

// Returns true if the current process executable is `hoi4.exe` (case-insensitive).
bool IsTargetGameProcess();

// Converts UTF-16 to UTF-8 for log messages.
std::string WideToUtf8(const std::wstring& text);

}  // namespace hoi4_rotator
