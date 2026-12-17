#pragma once

#include <cstdint>

namespace hoi4_rotator {

// Simple single-string log callback supplied by the host DLL (dllmain.cpp).
// Implementations should accept a null-terminated UTF-8/ASCII message without
// requiring a trailing newline.
using LogFn = void (*)(const char* message);

struct Config {
    bool enabled = true;

    // Virtual-key codes for keyboard yaw rotation (0 = disabled).
    // Default: Alt+Q / Alt+E rotate, Home resets to 0 degrees.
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

// Initializes pattern scanning and installs all camera/panning/picking hooks.
// Safe to call once from the proxy DLL init thread after hoi4.exe is mapped.
// Returns true if the core camera hook installed successfully; returns false
// (degrading gracefully with log messages) if required signatures are missing.
bool Init(const Config& cfg, LogFn log_fn);

// Removes all installed hooks and restores original state.
void Shutdown();

// Returns the current applied map yaw angle in radians (0 = default north-up).
float GetYawRadians();

// Resets both current and target yaw back to 0 radians.
void ResetYaw();

// Adjusts target yaw by delta_radians (positive = counter-clockwise looking down).
void AddYawRadians(float delta_radians);

// Sets target yaw directly in radians.
void SetYawRadians(float yaw_radians);

}  // namespace hoi4_rotator
