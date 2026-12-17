#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "camera_hooks.h"
#include "config.h"
#include "log.h"
#include "proxy.h"

#include <atomic>

#ifndef HOI4_ROTATOR_VERSION
#define HOI4_ROTATOR_VERSION "1.0.0"
#endif

namespace {

HMODULE g_self = nullptr;
HANDLE g_init_thread = nullptr;
std::atomic<bool> g_hooks_initialized{false};

DWORD WINAPI InitThreadProc(LPVOID) {
    const std::wstring dir = hoi4_rotator::GetModuleDirectory(g_self);
    if (!dir.empty()) {
        hoi4_rotator::LogOpen(dir + L"hoi4_map_rotator.log");
    }

    hoi4_rotator::LogPrintf("HOI4 Map Rotator %s starting", HOI4_ROTATOR_VERSION);
    hoi4_rotator::LogPrintf("Game executable: %s",
                            hoi4_rotator::WideToUtf8(hoi4_rotator::GetModulePath(nullptr)).c_str());

    hoi4_rotator::Config cfg;
    const std::wstring ini_path = dir + L"hoi4_map_rotator.ini";
    if (!dir.empty() && hoi4_rotator::LoadConfigFile(ini_path, cfg)) {
        hoi4_rotator::LogPrintf("Loaded config: %s", hoi4_rotator::WideToUtf8(ini_path).c_str());
    } else {
        hoi4_rotator::LogMessage("Config file not found; using defaults");
    }

    hoi4_rotator::LogPrintf(
        "Config: enabled=%d modifier=0x%02X left=0x%02X right=0x%02X reset=0x%02X "
        "mid_drag=%d alt_right_drag=%d invert=%d sens=%.4f key_speed=%.1f rel_pan=%d smooth=%d (%.1f)",
        cfg.enabled ? 1 : 0,
        cfg.vk_modifier,
        cfg.vk_rotate_left,
        cfg.vk_rotate_right,
        cfg.vk_reset,
        cfg.enable_middle_drag ? 1 : 0,
        cfg.enable_alt_right_drag ? 1 : 0,
        cfg.invert_mouse_drag ? 1 : 0,
        cfg.mouse_sensitivity,
        cfg.key_speed_deg_per_sec,
        cfg.camera_relative_pan ? 1 : 0,
        cfg.smooth_rotation ? 1 : 0,
        cfg.smooth_factor);

    if (!cfg.enabled) {
        hoi4_rotator::LogMessage("Disabled by config; leaving game unmodified");
        return 0;
    }

    if (hoi4_rotator::Init(cfg, &hoi4_rotator::LogMessage)) {
        g_hooks_initialized.store(true, std::memory_order_release);
        hoi4_rotator::LogMessage("Camera rotation hooks active");
    } else {
        hoi4_rotator::LogMessage("Hook initialization failed; running unmodified");
    }
    return 0;
}

__attribute__((noinline)) void OnProcessAttach(HINSTANCE instance) {
    g_self = instance;
    DisableThreadLibraryCalls(instance);
    if (!hoi4_rotator::IsTargetGameProcess()) {
        return;
    }
    g_init_thread = CreateThread(nullptr, 0, &InitThreadProc, nullptr, 0, nullptr);
}

__attribute__((noinline)) void OnProcessDetach(LPVOID reserved) {
    if (reserved == nullptr) {
        if (g_init_thread) {
            WaitForSingleObject(g_init_thread, 2000);
            CloseHandle(g_init_thread);
            g_init_thread = nullptr;
        }
        if (g_hooks_initialized.exchange(false, std::memory_order_acq_rel)) {
            hoi4_rotator::Shutdown();
        }
    }
    hoi4_rotator::LogClose();
}

}  // namespace

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID reserved) {
    if (reason == DLL_PROCESS_ATTACH) {
        OnProcessAttach(instance);
    } else if (reason == DLL_PROCESS_DETACH) {
        OnProcessDetach(reserved);
    }
    return TRUE;
}
