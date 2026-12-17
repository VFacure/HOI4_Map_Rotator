#pragma once

// Generated from ported_addresses.json by tools/port.py -- do not hand-edit.
// Runtime matching uses PE TimeDateStamp + SizeOfImage (never a single-hash gate),
// with prologue verification and automatic .text pattern-scan fallback for unknown builds.

#include <cstddef>
#include <cstdint>

namespace hoi4_rotator {

struct KnownBuildEntry {
    const char* version;
    const char* label;
    uint32_t pe_timestamp;
    uint32_t size_of_image;
    uint32_t rva_map_camera_update;
    uint32_t rva_ccamera_update_matrices;
    uint32_t rva_compute_pan_delta;
    uint32_t rva_update_ground_frustum;
    uint32_t rva_update_wrap_cameras;
};

inline constexpr KnownBuildEntry kKnownBuilds[] = {
    {
        "1.20.2.1",
        "Operation Postern v1.20.2.1.0f3f (cd8b)",
        0x6B201DE4u,
        0x038B5000u,
        0x012F9100u,  // CMapCamera::Update (rva_map_camera_update)
        0x02360510u,  // CCamera::UpdateMatrices (rva_ccamera_update_matrices)
        0x012F7F00u,  // CMapCamera::ComputePanDelta (rva_compute_pan_delta)
        0x012F7380u,  // CMapCamera::UpdateGroundFrustum (rva_update_ground_frustum)
        0x012F7730u  // CMapCamera::UpdateWrapCameras (rva_update_wrap_cameras)
    },
};

inline constexpr size_t kKnownBuildCount = sizeof(kKnownBuilds) / sizeof(kKnownBuilds[0]);

inline const KnownBuildEntry* FindKnownBuild(uint32_t pe_timestamp, uint32_t size_of_image) {
    for (size_t i = 0; i < kKnownBuildCount; ++i) {
        if (kKnownBuilds[i].pe_timestamp == pe_timestamp &&
            kKnownBuilds[i].size_of_image == size_of_image) {
            return &kKnownBuilds[i];
        }
    }
    return nullptr;
}

}  // namespace hoi4_rotator
