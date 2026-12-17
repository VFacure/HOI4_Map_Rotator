#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

namespace hoi4_rotator {

struct PatternByte {
    uint8_t value;
    bool wildcard;
};

struct PatternSpec {
    const char* name;
    const char* signature;  // Space-separated hex bytes with "?" or "??" wildcards
    bool required;
};

struct PatternMatchResult {
    size_t match_count = 0;
    size_t first_offset = 0;  // Offset from start of scanned buffer
};

// Verified struct offsets for HOI4 Clausewitz CMapCamera & CCamera (x64).
namespace offsets {
    // Embedded CCamera instances inside CMapCamera (each 0x220 bytes):
    constexpr size_t kMapCamPrimaryCamera = 0x010;
    constexpr size_t kMapCamLeftWrapCamera = 0x230;
    constexpr size_t kMapCamRightWrapCamera = 0x450;

    // Canonical unrotated camera state inside CMapCamera:
    constexpr size_t kMapCamCurrentPos = 0x680;     // float[3] (x, y, z)
    constexpr size_t kMapCamCurrentLookAt = 0x68C;  // float[3] (x, y, z)
    constexpr size_t kMapCamTargetPos = 0x698;      // float[3] (x, y, z)
    constexpr size_t kMapCamTargetLookAt = 0x6A4;   // float[3] (x, y, z)
    constexpr size_t kMapCamMovedFlag = 0x6D8;      // uint8_t
    constexpr size_t kMapCamLockedFlag = 0x6F0;     // uint8_t (debug_lockcamera)

    // Fields inside CCamera (relative to CCamera*):
    constexpr size_t kCCamViewMatrix = 0x000;      // float[16]
    constexpr size_t kCCamProjMatrix = 0x040;      // float[16]
    constexpr size_t kCCamViewProjMatrix = 0x080;  // float[16]
    constexpr size_t kCCamInvViewMatrix = 0x0C0;   // float[16]
    constexpr size_t kCCamInvProjMatrix = 0x100;   // float[16]
    constexpr size_t kCCamPosition = 0x180;        // float[3]
    constexpr size_t kCCamLookAt = 0x18C;          // float[3]
    constexpr size_t kCCamUp = 0x198;              // float[3]
}  // namespace offsets

// Dynamic byte patterns for hoi4.exe (x64). RIP-relative displacements are
// wildcarded so patterns survive minor patches.
inline constexpr PatternSpec kPatMapCameraUpdate = {
    "CMapCamera::Update",
    "48 8B C4 48 89 58 20 48 89 50 10 55 56 57 41 54 41 55 41 56 41 57 "
    "48 8D 68 98 48 81 EC 30 01 00 00 0F 29 70 B8 0F 29 78 A8 44 0F 29 40 98",
    true
};

inline constexpr PatternSpec kPatCCameraUpdateMatrices = {
    "CCamera::UpdateMatrices",
    "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 41 56 41 57 "
    "48 81 EC 80 00 00 00 F3 0F 10 81 B0 01 00 00 48 8B F9 "
    "F3 0F 10 99 AC 01 00 00 F3 0F 10 91 A8 01 00 00 F3 0F 10 89 A4 01 00 00",
    true
};

inline constexpr PatternSpec kPatMapCameraComputePanDelta = {
    "CMapCamera::ComputePanDelta",
    "48 8B C4 48 89 58 08 57 48 81 EC C0 00 00 00 0F 29 70 E8 41 0F B6 D9 "
    "F3 0F 10 71 10 4C 8D 4C 24 30 0F 29 78 D8 48 8B FA 44 0F 29 40 C8 0F 57 D2 "
    "F3 44 0F 10 41 14",
    true
};

inline constexpr PatternSpec kPatMapCameraUpdateGroundFrustum = {
    "CMapCamera::UpdateGroundFrustum",
    "48 8B C4 48 89 58 08 48 89 78 10 55 48 8D 68 A1 48 81 EC B0 00 00 00 "
    "66 0F 6F 05 ?? ?? ?? ?? 4C 8D 4D D7 66 0F 6F 0D ?? ?? ?? ?? 4C 8D 45 C7 "
    "0F 29 70 E8 48 8D 55 E7",
    true
};

inline constexpr PatternSpec kPatMapCameraUpdateWrapCameras = {
    "CMapCamera::UpdateWrapCameras",
    "48 8B C4 57 48 81 EC 80 00 00 00 80 B9 F8 06 00 00 00 48 8B F9 "
    "0F 84 ?? ?? ?? ?? F3 0F 10 89 FC 06 00 00 48 89 58 08 48 89 68 10 48 89 70 18",
    true
};

inline int HexNibble(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

inline std::vector<PatternByte> ParsePattern(const char* sig) {
    std::vector<PatternByte> out;
    if (!sig) return out;
    const char* p = sig;
    while (*p) {
        while (*p == ' ' || *p == '\t') ++p;
        if (!*p) break;
        if (*p == '?') {
            out.push_back({0, true});
            while (*p == '?') ++p;
        } else {
            int hi = HexNibble(p[0]);
            int lo = p[1] ? HexNibble(p[1]) : -1;
            if (hi >= 0 && lo >= 0) {
                out.push_back({static_cast<uint8_t>((hi << 4) | lo), false});
                p += 2;
            } else {
                ++p;
            }
        }
    }
    return out;
}

inline bool MatchesPatternAt(const uint8_t* data, size_t available, const char* sig) {
    auto pat = ParsePattern(sig);
    if (!data || pat.empty() || available < pat.size()) {
        return false;
    }
    for (size_t j = 0; j < pat.size(); ++j) {
        if (!pat[j].wildcard && data[j] != pat[j].value) {
            return false;
        }
    }
    return true;
}

inline PatternMatchResult ScanPattern(const uint8_t* data, size_t size, const char* sig) {
    PatternMatchResult res{};
    auto pat = ParsePattern(sig);
    if (!data || pat.empty() || size < pat.size()) {
        return res;
    }

    const size_t pat_len = pat.size();
    const size_t limit = size - pat_len;

    // Anchor on the first non-wildcard byte for fast scanning.
    size_t anchor_idx = 0;
    while (anchor_idx < pat_len && pat[anchor_idx].wildcard) {
        ++anchor_idx;
    }
    if (anchor_idx == pat_len) {
        res.match_count = limit + 1;
        res.first_offset = 0;
        return res;
    }

    const uint8_t anchor_val = pat[anchor_idx].value;
    size_t pos = 0;
    while (pos <= limit) {
        const void* found = std::memchr(data + pos + anchor_idx, anchor_val, (limit - pos) + 1);
        if (!found) break;
        const size_t candidate = static_cast<const uint8_t*>(found) - data - anchor_idx;

        bool match = true;
        for (size_t j = 0; j < pat_len; ++j) {
            if (!pat[j].wildcard && data[candidate + j] != pat[j].value) {
                match = false;
                break;
            }
        }
        if (match) {
            if (res.match_count == 0) {
                res.first_offset = candidate;
            }
            ++res.match_count;
            if (res.match_count >= 2) {
                // Early exit once ambiguity is detected (caller requires count == 1).
                return res;
            }
        }
        pos = candidate + 1;
    }
    return res;
}

}  // namespace hoi4_rotator
