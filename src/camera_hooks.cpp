#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "camera_hooks.h"
#include "patterns.h"

#include "MinHook.h"

#include <atomic>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>

namespace hoi4_rotator {

namespace {

struct Vec3 {
    float x;
    float y;
    float z;
};

constexpr float kPi = 3.14159265358979323846f;
constexpr float kTwoPi = 6.28318530717958647692f;
constexpr float kDegToRad = kPi / 180.0f;
constexpr float kYawEpsilon = 1e-5f;

// Function pointer typedefs matching x64 MSVC/Windows calling convention.
using MapCameraUpdateFn = void(__fastcall*)(void* self,
                                            void* gui,
                                            void* mouse,
                                            void* input_events,
                                            float dt,
                                            uint8_t disable_kb,
                                            uint8_t disable_edge);
using CCameraUpdateMatricesFn = void(__fastcall*)(void* cam);
using ComputePanDeltaFn = Vec3*(__fastcall*)(void* self,
                                             Vec3* out_delta,
                                             const int* screen_pos,
                                             uint8_t flatten_y);
using MapCameraHelperFn = void(__fastcall*)(void* self);

Config g_cfg{};
LogFn g_log = nullptr;

std::atomic<bool> g_initialized{false};
std::atomic<bool> g_mh_initialized{false};

// Resolved original / trampoline pointers.
void* g_addr_map_cam_update = nullptr;
void* g_addr_ccam_update_matrices = nullptr;
void* g_addr_compute_pan_delta = nullptr;

MapCameraUpdateFn g_orig_map_cam_update = nullptr;
CCameraUpdateMatricesFn g_orig_ccam_update_matrices = nullptr;
ComputePanDeltaFn g_orig_compute_pan_delta = nullptr;
MapCameraHelperFn g_fn_update_ground_frustum = nullptr;
MapCameraHelperFn g_fn_update_wrap_cameras = nullptr;

// Active map camera pointer and yaw state (updated on the main render/update thread).
std::atomic<void*> g_active_map_cam{nullptr};
std::atomic<float> g_current_yaw{0.0f};
std::atomic<float> g_target_yaw{0.0f};
std::atomic<bool> g_force_refresh{false};

// Drag & reset key edge state (main thread only).
bool g_dragging = false;
POINT g_last_cursor{0, 0};
bool g_reset_was_down = false;

void LogFmt(const char* fmt, ...) {
    if (!g_log) return;
    char buf[512];
    va_list args;
    va_start(args, fmt);
    std::vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    g_log(buf);
}

float NormalizeAngle(float rad) {
    rad = std::fmod(rad, kTwoPi);
    if (rad > kPi) rad -= kTwoPi;
    if (rad < -kPi) rad += kTwoPi;
    return rad;
}

Vec3 RotatePosAroundLookAt(const Vec3& pos, const Vec3& look_at, float yaw_rad) {
    const float dx = pos.x - look_at.x;
    const float dy = pos.y - look_at.y;
    const float dz = pos.z - look_at.z;
    const float c = std::cos(yaw_rad);
    const float s = std::sin(yaw_rad);
    return Vec3{
        look_at.x + dx * c - dz * s,
        look_at.y + dy,
        look_at.z + dx * s + dz * c,
    };
}

bool IsGameWindowForeground() {
    HWND fg = GetForegroundWindow();
    if (!fg) return false;
    DWORD fg_pid = 0;
    GetWindowThreadProcessId(fg, &fg_pid);
    return fg_pid == GetCurrentProcessId();
}

bool IsKeyDown(int vk) {
    return vk > 0 && (GetAsyncKeyState(vk) & 0x8000) != 0;
}

// Finds the .text section of the loaded main executable module.
bool GetMainExecutableTextSection(const uint8_t*& out_base, size_t& out_size, uintptr_t& out_module_base) {
    HMODULE mod = GetModuleHandleW(nullptr);
    if (!mod) return false;

    const auto* base = reinterpret_cast<const uint8_t*>(mod);
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return false;

    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) return false;

    const IMAGE_SECTION_HEADER* sec = IMAGE_FIRST_SECTION(nt);
    for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i) {
        if (std::memcmp(sec[i].Name, ".text", 5) == 0) {
            out_base = base + sec[i].VirtualAddress;
            out_size = sec[i].Misc.VirtualSize;
            out_module_base = reinterpret_cast<uintptr_t>(base);
            return true;
        }
    }
    return false;
}

void* ResolveUniquePattern(const uint8_t* text_base,
                           size_t text_size,
                           uintptr_t module_base,
                           const PatternSpec& spec) {
    const PatternMatchResult res = ScanPattern(text_base, text_size, spec.signature);
    if (res.match_count != 1) {
        LogFmt("Pattern '%s' failed: expected 1 match, found %zu%s",
               spec.name,
               res.match_count,
               spec.required ? " (REQUIRED)" : " (optional, degrading gracefully)");
        return nullptr;
    }
    const uintptr_t addr = reinterpret_cast<uintptr_t>(text_base) + res.first_offset;
    const uintptr_t rva = addr - module_base;
    LogFmt("Resolved '%s' at RVA 0x%llX", spec.name, static_cast<unsigned long long>(rva));
    return reinterpret_cast<void*>(addr);
}

// Writes the rotated Position + LookAt + Up into the primary CCamera of map_cam
// and recomputes its view/proj/inverse matrices, ground frustum, and wrap cameras.
void ForceApplyYawToMapCamera(void* map_cam, float yaw_rad) {
    if (!map_cam || !g_orig_ccam_update_matrices) return;

    auto* base = static_cast<uint8_t*>(map_cam);
    auto* primary_cam = base + offsets::kMapCamPrimaryCamera;

    const auto* cur_pos = reinterpret_cast<const Vec3*>(base + offsets::kMapCamCurrentPos);
    const auto* cur_look = reinterpret_cast<const Vec3*>(base + offsets::kMapCamCurrentLookAt);

    Vec3 final_pos = (std::fabs(yaw_rad) > kYawEpsilon)
                         ? RotatePosAroundLookAt(*cur_pos, *cur_look, yaw_rad)
                         : *cur_pos;

    *reinterpret_cast<Vec3*>(primary_cam + offsets::kCCamPosition) = final_pos;
    *reinterpret_cast<Vec3*>(primary_cam + offsets::kCCamLookAt) = *cur_look;
    *reinterpret_cast<Vec3*>(primary_cam + offsets::kCCamUp) = Vec3{0.0f, 1.0f, 0.0f};

    g_orig_ccam_update_matrices(primary_cam);

    if (g_fn_update_ground_frustum) {
        g_fn_update_ground_frustum(map_cam);
    }
    if (g_fn_update_wrap_cameras) {
        g_fn_update_wrap_cameras(map_cam);
    }

    *(base + offsets::kMapCamMovedFlag) = 1;
}

void UpdateYawInput(void* map_cam, float dt, uint8_t disable_kb) {
    if (dt < 0.0f || dt > 0.25f) {
        dt = 0.016f;
    }

    auto* base = static_cast<const uint8_t*>(map_cam);
    const bool cam_locked = (*(base + offsets::kMapCamLockedFlag) != 0);
    const bool fg = IsGameWindowForeground();

    if (!fg || cam_locked) {
        g_dragging = false;
        g_reset_was_down = false;
        return;
    }

    float target = g_target_yaw.load(std::memory_order_relaxed);

    // 1. Keyboard rotation & reset (only when no UI text box / console has keyboard focus).
    if (disable_kb == 0) {
        const bool mod_ok = (g_cfg.vk_modifier == 0) || IsKeyDown(g_cfg.vk_modifier);
        const bool reset_down = IsKeyDown(g_cfg.vk_reset);
        if (reset_down && !g_reset_was_down) {
            target = 0.0f;
            g_force_refresh.store(true, std::memory_order_release);
        }
        g_reset_was_down = reset_down;

        if (mod_ok) {
            const float step = g_cfg.key_speed_deg_per_sec * kDegToRad * dt;
            if (IsKeyDown(g_cfg.vk_rotate_left)) {
                target = NormalizeAngle(target + step);
            }
            if (IsKeyDown(g_cfg.vk_rotate_right)) {
                target = NormalizeAngle(target - step);
            }
        }
    } else {
        g_reset_was_down = false;
    }

    // 2. Mouse drag rotation (Alt + RightDrag and/or MiddleDrag).
    const bool alt_right = g_cfg.enable_alt_right_drag && IsKeyDown(VK_MENU) && IsKeyDown(VK_RBUTTON);
    const bool mid_drag = g_cfg.enable_middle_drag && IsKeyDown(VK_MBUTTON);
    if (alt_right || mid_drag) {
        POINT pt{0, 0};
        if (GetCursorPos(&pt)) {
            if (g_dragging) {
                const int dx = pt.x - g_last_cursor.x;
                if (dx != 0) {
                    const float sign = g_cfg.invert_mouse_drag ? -1.0f : 1.0f;
                    target = NormalizeAngle(target + static_cast<float>(dx) * g_cfg.mouse_sensitivity * sign);
                }
            }
            g_last_cursor = pt;
            g_dragging = true;
        }
    } else {
        g_dragging = false;
    }

    g_target_yaw.store(target, std::memory_order_relaxed);

    // 3. Advance current_yaw toward target_yaw.
    const float prev = g_current_yaw.load(std::memory_order_relaxed);
    float next = target;
    if (g_cfg.smooth_rotation && g_cfg.smooth_factor > 0.0f) {
        const float diff = NormalizeAngle(target - prev);
        if (std::fabs(diff) < 1e-4f) {
            next = target;
        } else {
            const float alpha = 1.0f - std::exp(-g_cfg.smooth_factor * dt);
            next = NormalizeAngle(prev + diff * alpha);
        }
    }

    if (std::fabs(NormalizeAngle(next - prev)) > 1e-6f) {
        g_current_yaw.store(next, std::memory_order_relaxed);
        g_force_refresh.store(true, std::memory_order_release);
    }
}

void __fastcall DetourCCameraUpdateMatrices(void* cam) {
    void* map_cam = g_active_map_cam.load(std::memory_order_acquire);
    const float yaw = g_current_yaw.load(std::memory_order_relaxed);

    if (map_cam && std::fabs(yaw) > kYawEpsilon) {
        auto* map_base = static_cast<uint8_t*>(map_cam);
        void* primary_cam = map_base + offsets::kMapCamPrimaryCamera;
        if (cam == primary_cam) {
            // Compute rotated position from CMapCamera's canonical unrotated
            // CurrentPosition / CurrentLookAt so repeated UpdateMatrices calls
            // (LookAt, Position, Up) are 100% idempotent with zero double-rotation.
            const auto* cur_pos = reinterpret_cast<const Vec3*>(map_base + offsets::kMapCamCurrentPos);
            const auto* cur_look = reinterpret_cast<const Vec3*>(map_base + offsets::kMapCamCurrentLookAt);
            auto* cam_bytes = static_cast<uint8_t*>(cam);
            *reinterpret_cast<Vec3*>(cam_bytes + offsets::kCCamPosition) =
                RotatePosAroundLookAt(*cur_pos, *cur_look, yaw);
        }
    }

    g_orig_ccam_update_matrices(cam);
}

void __fastcall DetourMapCameraUpdate(void* self,
                                      void* gui,
                                      void* mouse,
                                      void* input_events,
                                      float dt,
                                      uint8_t disable_kb,
                                      uint8_t disable_edge) {
    void* prev_cam = g_active_map_cam.exchange(self, std::memory_order_acq_rel);
    if (prev_cam != self && std::fabs(g_current_yaw.load(std::memory_order_relaxed)) > kYawEpsilon) {
        g_force_refresh.store(true, std::memory_order_release);
    }

    UpdateYawInput(self, dt, disable_kb);

    g_orig_map_cam_update(self, gui, mouse, input_events, dt, disable_kb, disable_edge);

    // If yaw changed while the camera wasn't panning/zooming (so the original
    // function took its stationary early-out), push the updated orientation to
    // CCamera, ground frustum, and wrap cameras right now.
    if (g_force_refresh.exchange(false, std::memory_order_acq_rel)) {
        auto* base = static_cast<const uint8_t*>(self);
        const bool already_moved = (*(base + offsets::kMapCamMovedFlag) != 0);
        const float yaw = g_current_yaw.load(std::memory_order_relaxed);
        if (!already_moved || std::fabs(yaw) <= kYawEpsilon) {
            ForceApplyYawToMapCamera(self, yaw);
        }
    }
}

Vec3* __fastcall DetourComputePanDelta(void* self,
                                       Vec3* out_delta,
                                       const int* screen_pos,
                                       uint8_t flatten_y) {
    Vec3* result = g_orig_compute_pan_delta(self, out_delta, screen_pos, flatten_y);

    // Because the primary CCamera's view matrix is already rotated by yaw,
    // ComputePanDelta naturally returns a camera-relative XZ pan vector.
    // When camera_relative_pan is disabled in config, counter-rotate the XZ
    // delta by -yaw to restore fixed north-up panning.
    if (result && !g_cfg.camera_relative_pan && self == g_active_map_cam.load(std::memory_order_acquire)) {
        const float yaw = g_current_yaw.load(std::memory_order_relaxed);
        if (std::fabs(yaw) > kYawEpsilon) {
            const float c = std::cos(-yaw);
            const float s = std::sin(-yaw);
            const float x = result->x;
            const float z = result->z;
            result->x = x * c - z * s;
            result->z = x * s + z * c;
        }
    }
    return result;
}

}  // namespace

bool Init(const Config& cfg, LogFn log_fn) {
    if (g_initialized.load(std::memory_order_acquire)) {
        return true;
    }

    g_cfg = cfg;
    g_log = log_fn;
    g_current_yaw.store(0.0f, std::memory_order_relaxed);
    g_target_yaw.store(0.0f, std::memory_order_relaxed);
    g_force_refresh.store(false, std::memory_order_relaxed);
    g_active_map_cam.store(nullptr, std::memory_order_relaxed);

    const uint8_t* text_base = nullptr;
    size_t text_size = 0;
    uintptr_t module_base = 0;
    if (!GetMainExecutableTextSection(text_base, text_size, module_base)) {
        LogFmt("Failed to locate .text section of host executable");
        return false;
    }
    LogFmt("Scanning .text section (%zu bytes)", text_size);

    g_addr_map_cam_update = ResolveUniquePattern(text_base, text_size, module_base, kPatMapCameraUpdate);
    g_addr_ccam_update_matrices =
        ResolveUniquePattern(text_base, text_size, module_base, kPatCCameraUpdateMatrices);
    g_addr_compute_pan_delta =
        ResolveUniquePattern(text_base, text_size, module_base, kPatMapCameraComputePanDelta);
    g_fn_update_ground_frustum = reinterpret_cast<MapCameraHelperFn>(
        ResolveUniquePattern(text_base, text_size, module_base, kPatMapCameraUpdateGroundFrustum));
    g_fn_update_wrap_cameras = reinterpret_cast<MapCameraHelperFn>(
        ResolveUniquePattern(text_base, text_size, module_base, kPatMapCameraUpdateWrapCameras));

    if (!g_addr_map_cam_update || !g_addr_ccam_update_matrices) {
        LogFmt("Required camera patterns missing; leaving game unmodified");
        return false;
    }

    const MH_STATUS mh_init = MH_Initialize();
    if (mh_init != MH_OK && mh_init != MH_ERROR_ALREADY_INITIALIZED) {
        LogFmt("MH_Initialize failed (%d)", static_cast<int>(mh_init));
        return false;
    }
    g_mh_initialized.store(true, std::memory_order_release);

    if (MH_CreateHook(g_addr_ccam_update_matrices,
                      reinterpret_cast<void*>(&DetourCCameraUpdateMatrices),
                      reinterpret_cast<void**>(&g_orig_ccam_update_matrices)) != MH_OK) {
        LogFmt("MH_CreateHook failed for CCamera::UpdateMatrices");
        Shutdown();
        return false;
    }

    if (MH_CreateHook(g_addr_map_cam_update,
                      reinterpret_cast<void*>(&DetourMapCameraUpdate),
                      reinterpret_cast<void**>(&g_orig_map_cam_update)) != MH_OK) {
        LogFmt("MH_CreateHook failed for CMapCamera::Update");
        Shutdown();
        return false;
    }

    if (g_addr_compute_pan_delta) {
        if (MH_CreateHook(g_addr_compute_pan_delta,
                          reinterpret_cast<void*>(&DetourComputePanDelta),
                          reinterpret_cast<void**>(&g_orig_compute_pan_delta)) != MH_OK) {
            LogFmt("MH_CreateHook failed for CMapCamera::ComputePanDelta (continuing without pan toggle hook)");
            g_addr_compute_pan_delta = nullptr;
        }
    }

    if (MH_EnableHook(MH_ALL_HOOKS) != MH_OK) {
        LogFmt("MH_EnableHook failed");
        Shutdown();
        return false;
    }

    g_initialized.store(true, std::memory_order_release);
    LogFmt("Installed hooks: CMapCamera::Update, CCamera::UpdateMatrices%s%s%s",
           g_addr_compute_pan_delta ? ", CMapCamera::ComputePanDelta" : "",
           g_fn_update_ground_frustum ? " (+UpdateGroundFrustum)" : "",
           g_fn_update_wrap_cameras ? " (+UpdateWrapCameras)" : "");
    return true;
}

void Shutdown() {
    if (g_mh_initialized.exchange(false, std::memory_order_acq_rel)) {
        MH_DisableHook(MH_ALL_HOOKS);
        if (g_addr_compute_pan_delta) MH_RemoveHook(g_addr_compute_pan_delta);
        if (g_addr_map_cam_update) MH_RemoveHook(g_addr_map_cam_update);
        if (g_addr_ccam_update_matrices) MH_RemoveHook(g_addr_ccam_update_matrices);
        MH_Uninitialize();
    }

    g_addr_map_cam_update = nullptr;
    g_addr_ccam_update_matrices = nullptr;
    g_addr_compute_pan_delta = nullptr;
    g_orig_map_cam_update = nullptr;
    g_orig_ccam_update_matrices = nullptr;
    g_orig_compute_pan_delta = nullptr;
    g_fn_update_ground_frustum = nullptr;
    g_fn_update_wrap_cameras = nullptr;
    g_active_map_cam.store(nullptr, std::memory_order_release);
    g_initialized.store(false, std::memory_order_release);
}

float GetYawRadians() {
    return g_current_yaw.load(std::memory_order_relaxed);
}

void ResetYaw() {
    g_target_yaw.store(0.0f, std::memory_order_relaxed);
    g_current_yaw.store(0.0f, std::memory_order_relaxed);
    g_force_refresh.store(true, std::memory_order_release);
}

void AddYawRadians(float delta_radians) {
    float cur = g_target_yaw.load(std::memory_order_relaxed);
    g_target_yaw.store(NormalizeAngle(cur + delta_radians), std::memory_order_relaxed);
    g_force_refresh.store(true, std::memory_order_release);
}

void SetYawRadians(float yaw_radians) {
    g_target_yaw.store(NormalizeAngle(yaw_radians), std::memory_order_relaxed);
    g_force_refresh.store(true, std::memory_order_release);
}

}  // namespace hoi4_rotator
