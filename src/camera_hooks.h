#pragma once

#include "known_builds.h"

#include <cstddef>
#include <cstdint>

namespace hoi4_rotator {

// Simple single-string log callback supplied by the host DLL (dllmain.cpp).
// Implementations should accept a null-terminated UTF-8/ASCII message without
// requiring a trailing newline.
using LogFn = void (*)(const char* message);

struct Config {
    bool enabled = true;

    // Virtual-key codes for keyboard yaw rotation (0 = disabled).
    // Default: Alt+E / Alt+R rotate, Home resets to 0 degrees.
    int vk_rotate_left = 0x45;   // 'E'
    int vk_rotate_right = 0x52;  // 'R'
    int vk_reset = 0x24;         // VK_HOME
    int vk_modifier = 0x12;      // VK_MENU (Alt); 0 = no modifier required

    // Mouse drag rotation options.
    bool enable_middle_drag = true;
    bool enable_alt_right_drag = true;
    bool invert_mouse_drag = false;
    float mouse_sensitivity = 0.005f;  // radians per pixel

    // Keyboard rotation speed (degrees per second).
    float key_speed_deg_per_sec = 90.0f;

    // Rotate WASD / arrow / edge-pan delta by current yaw so "up" pans screen-forward.
    bool camera_relative_pan = true;

    // Smooth exponential interpolation toward target yaw.
    bool smooth_rotation = true;
    float smooth_factor = 14.0f;
};

struct PeTextInfo {
    uintptr_t module_base = 0;
    const uint8_t* text_base = nullptr;
    size_t text_size = 0;
    uint32_t text_rva = 0;
    uint32_t pe_timestamp = 0;
    uint32_t size_of_image = 0;
};

enum class ResolutionSource {
    None,
    KnownBuild,
    PatternFallback,
};

struct ResolvedTargets {
    void* map_camera_update = nullptr;
    void* ccamera_update_matrices = nullptr;
    void* compute_pan_delta = nullptr;
    void* update_ground_frustum = nullptr;
    void* update_wrap_cameras = nullptr;
    ResolutionSource source = ResolutionSource::None;
    const KnownBuildEntry* matched_build = nullptr;
};

// Resolves all 5 required hook/helper targets from a PE image's .text buffer.
// Checks the compiled known-builds table (with prologue sanity verification) first,
// and falls back automatically to full .text byte-pattern scanning on unknown builds.
// All-or-nothing: returns true only if all 5 targets resolve cleanly; otherwise clears
// `out` and returns false.
bool ResolveTargets(const PeTextInfo& pe, ResolvedTargets& out, LogFn log_fn);

// Installs all hooks for pre-resolved targets with strict all-or-nothing semantics.
// If any target is null or any MinHook create/enable call fails, every created hook
// is removed, MinHook is uninitialized, and false is returned with 0 active hooks.
bool InitWithTargets(const Config& cfg, const ResolvedTargets& targets, LogFn log_fn);

// Resolves targets from the host hoi4.exe process and installs all camera/panning/picking
// hooks with all-or-nothing semantics. Safe to call once from the proxy DLL init thread.
bool Init(const Config& cfg, LogFn log_fn);

// Removes all installed hooks and restores original state.
void Shutdown();

// Observability helpers (primarily for offline unit tests).
bool IsInitialized();
size_t GetInstalledHookCount();

// Returns the current applied map yaw angle in radians (0 = default north-up).
float GetYawRadians();

// Resets both current and target yaw back to 0 radians.
void ResetYaw();

// Adjusts target yaw by delta_radians (positive = counter-clockwise looking down).
void AddYawRadians(float delta_radians);

// Sets target yaw directly in radians.
void SetYawRadians(float yaw_radians);

}  // namespace hoi4_rotator
