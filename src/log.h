#pragma once

#include <string>

namespace hoi4_rotator {

// Opens (truncating any previous run's log) the log file at `path`.
// Safe to call once at startup. If opening fails, logging becomes a silent no-op.
bool LogOpen(const std::wstring& path);

// Closes the log file if open.
void LogClose();

// Thread-safe single-line logger matching hoi4_rotator::LogFn.
void LogMessage(const char* message);

// Formatted convenience helper.
void LogPrintf(const char* fmt, ...);

}  // namespace hoi4_rotator
