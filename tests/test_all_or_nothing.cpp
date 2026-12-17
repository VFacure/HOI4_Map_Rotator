#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "camera_hooks.h"
#include "known_builds.h"
#include "patterns.h"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace {

using namespace hoi4_rotator;

std::vector<std::string> g_logs;

void CaptureLog(const char* msg) {
    if (msg) {
        g_logs.emplace_back(msg);
    }
}

void ClearLogs() {
    g_logs.clear();
}

bool LogsContain(const char* needle) {
    for (const auto& line : g_logs) {
        if (line.find(needle) != std::string::npos) {
            return true;
        }
    }
    return false;
}

// Dummy x64 functions with enough instruction bytes (>= 16 bytes) for MinHook trampolines.
volatile int g_dummy_sink = 0;

__attribute__((noinline)) void __fastcall DummyMapCameraUpdate(void* self,
                                                               void*,
                                                               void*,
                                                               void*,
                                                               float dt,
                                                               uint8_t disable_kb,
                                                               uint8_t disable_edge) {
    g_dummy_sink += static_cast<int>(reinterpret_cast<uintptr_t>(self) & 0xFF) +
                    static_cast<int>(dt * 100.0f) + disable_kb + disable_edge + 1;
}

__attribute__((noinline)) void __fastcall DummyCCameraUpdateMatrices(void* cam) {
    g_dummy_sink += static_cast<int>(reinterpret_cast<uintptr_t>(cam) & 0xFF) + 2;
}

struct DummyVec3 {
    float x;
    float y;
    float z;
};

__attribute__((noinline)) DummyVec3* __fastcall DummyComputePanDelta(void* self,
                                                                     DummyVec3* out_delta,
                                                                     const int*,
                                                                     uint8_t flatten_y) {
    g_dummy_sink += static_cast<int>(reinterpret_cast<uintptr_t>(self) & 0xFF) + flatten_y + 3;
    return out_delta;
}

__attribute__((noinline)) void __fastcall DummyUpdateGroundFrustum(void* self) {
    g_dummy_sink += static_cast<int>(reinterpret_cast<uintptr_t>(self) & 0xFF) + 4;
}

__attribute__((noinline)) void __fastcall DummyUpdateWrapCameras(void* self) {
    g_dummy_sink += static_cast<int>(reinterpret_cast<uintptr_t>(self) & 0xFF) + 5;
}

ResolvedTargets MakeValidDummyTargets() {
    ResolvedTargets t{};
    t.map_camera_update = reinterpret_cast<void*>(&DummyMapCameraUpdate);
    t.ccamera_update_matrices = reinterpret_cast<void*>(&DummyCCameraUpdateMatrices);
    t.compute_pan_delta = reinterpret_cast<void*>(&DummyComputePanDelta);
    t.update_ground_frustum = reinterpret_cast<void*>(&DummyUpdateGroundFrustum);
    t.update_wrap_cameras = reinterpret_cast<void*>(&DummyUpdateWrapCameras);
    t.source = ResolutionSource::PatternFallback;
    return t;
}

// 1. Missing any single target must abort cleanly with 0 active hooks and log the exact missing site.
bool TestMissingTargetAllOrNothing() {
    struct Case {
        const char* site_name;
        void* ResolvedTargets::*field;
    };
    const Case cases[] = {
        {kPatMapCameraUpdate.name, &ResolvedTargets::map_camera_update},
        {kPatCCameraUpdateMatrices.name, &ResolvedTargets::ccamera_update_matrices},
        {kPatMapCameraComputePanDelta.name, &ResolvedTargets::compute_pan_delta},
        {kPatMapCameraUpdateGroundFrustum.name, &ResolvedTargets::update_ground_frustum},
        {kPatMapCameraUpdateWrapCameras.name, &ResolvedTargets::update_wrap_cameras},
    };

    Config cfg{};
    for (const auto& c : cases) {
        ClearLogs();
        ResolvedTargets t = MakeValidDummyTargets();
        t.*(c.field) = nullptr;

        const bool ok = InitWithTargets(cfg, t, &CaptureLog);
        if (ok) {
            std::cerr << "FAIL: InitWithTargets succeeded despite missing " << c.site_name << "\n";
            Shutdown();
            return false;
        }
        if (IsInitialized() || GetInstalledHookCount() != 0) {
            std::cerr << "FAIL: Partial state left after missing " << c.site_name << "\n";
            Shutdown();
            return false;
        }
        if (!LogsContain(c.site_name)) {
            std::cerr << "FAIL: Log did not name missing site " << c.site_name << "\n";
            return false;
        }
    }

    std::cout << "[OK] All-or-nothing missing-site guard passed (all 5 sites tested, 0 active hooks)\n";
    return true;
}

// 2. Mid-install MH_CreateHook failure on the 3rd hook must roll back hooks 1 & 2 cleanly.
bool TestCreateHookRollback() {
    ClearLogs();
    Config cfg{};
    ResolvedTargets t = MakeValidDummyTargets();

    // Point the 3rd hook target (CMapCamera::ComputePanDelta) at non-executable RW stack/heap data.
    // Hooks 1 (CCamera::UpdateMatrices) and 2 (CMapCamera::Update) will succeed in MH_CreateHook,
    // then hook 3 must fail with MH_ERROR_NOT_EXECUTABLE and trigger full rollback.
    static uint8_t non_exec_buf[64] = {};
    t.compute_pan_delta = non_exec_buf;

    const bool ok = InitWithTargets(cfg, t, &CaptureLog);
    if (ok) {
        std::cerr << "FAIL: InitWithTargets succeeded with non-executable ComputePanDelta target\n";
        Shutdown();
        return false;
    }
    if (IsInitialized() || GetInstalledHookCount() != 0) {
        std::cerr << "FAIL: Hooks were not fully rolled back (count=" << GetInstalledHookCount() << ")\n";
        Shutdown();
        return false;
    }
    if (!LogsContain("CMapCamera::ComputePanDelta") || !LogsContain("rolling back 2 previously created hook")) {
        std::cerr << "FAIL: Expected rollback log message missing\n";
        for (const auto& l : g_logs) std::cerr << "  log: " << l << "\n";
        return false;
    }

    // Verify previously hooked dummy functions remain callable and uncorrupted after rollback.
    const int before = g_dummy_sink;
    DummyCCameraUpdateMatrices(nullptr);
    DummyMapCameraUpdate(nullptr, nullptr, nullptr, nullptr, 0.016f, 0, 0);
    if (g_dummy_sink == before) {
        std::cerr << "FAIL: Dummy functions failed to execute after rollback\n";
        return false;
    }

    std::cout << "[OK] Mid-install MH_CreateHook rollback passed (2 created hooks rolled back, 0 active)\n";
    return true;
}

// 3. Full success with all 5 valid targets installs all 3 hooks, and Shutdown removes all cleanly.
bool TestFullInstallAndShutdown() {
    ClearLogs();
    Config cfg{};
    ResolvedTargets t = MakeValidDummyTargets();

    if (!InitWithTargets(cfg, t, &CaptureLog)) {
        std::cerr << "FAIL: InitWithTargets failed on valid dummy targets\n";
        for (const auto& l : g_logs) std::cerr << "  log: " << l << "\n";
        return false;
    }
    if (!IsInitialized() || GetInstalledHookCount() != 3) {
        std::cerr << "FAIL: Expected IsInitialized=true and hook_count=3, got "
                  << GetInstalledHookCount() << "\n";
        Shutdown();
        return false;
    }

    Shutdown();
    if (IsInitialized() || GetInstalledHookCount() != 0) {
        std::cerr << "FAIL: Shutdown did not reset initialized state / hook count\n";
        return false;
    }

    std::cout << "[OK] Full install & clean Shutdown passed (3 -> 0 active hooks)\n";
    return true;
}

// 4. Resolution tests against real hoi4.exe:
//    (a) Known-build lookup hits on current hoi4.exe
//    (b) Unknown PE fingerprint falls back automatically to .text pattern scan
//    (c) Corrupted known-build prologue triggers fallback and aborts with 0 targets when missing
bool TestResolutionModes(const char* exe_path) {
    std::ifstream file(exe_path, std::ios::binary | std::ios::ate);
    if (!file) {
        std::cerr << "FAIL: Could not open executable: " << exe_path << "\n";
        return false;
    }
    const std::streamsize file_size = file.tellg();
    file.seekg(0, std::ios::beg);
    std::vector<uint8_t> image(static_cast<size_t>(file_size));
    if (!file.read(reinterpret_cast<char*>(image.data()), file_size)) {
        std::cerr << "FAIL: Could not read executable: " << exe_path << "\n";
        return false;
    }

    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(image.data());
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(image.data() + dos->e_lfanew);
    const IMAGE_SECTION_HEADER* sec = IMAGE_FIRST_SECTION(nt);
    const IMAGE_SECTION_HEADER* text_sec = nullptr;
    for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i) {
        if (std::memcmp(sec[i].Name, ".text", 5) == 0) {
            text_sec = &sec[i];
            break;
        }
    }
    if (!text_sec) {
        std::cerr << "FAIL: .text section missing\n";
        return false;
    }

    PeTextInfo pe{};
    pe.module_base = nt->OptionalHeader.ImageBase;
    pe.text_base = image.data() + text_sec->PointerToRawData;
    pe.text_size = text_sec->SizeOfRawData;
    pe.text_rva = text_sec->VirtualAddress;
    pe.pe_timestamp = nt->FileHeader.TimeDateStamp;
    pe.size_of_image = nt->OptionalHeader.SizeOfImage;

    // (a) Known-build hit
    ClearLogs();
    ResolvedTargets known_targets{};
    if (!ResolveTargets(pe, known_targets, &CaptureLog)) {
        std::cerr << "FAIL: ResolveTargets failed on current hoi4.exe\n";
        return false;
    }
    if (known_targets.source != ResolutionSource::KnownBuild || !known_targets.matched_build) {
        std::cerr << "FAIL: Expected ResolutionSource::KnownBuild on current hoi4.exe\n";
        return false;
    }
    if (!LogsContain("Matched known build")) {
        std::cerr << "FAIL: Missing known-build log line\n";
        return false;
    }
    std::cout << "[OK] ResolveTargets hit known-builds table (" << known_targets.matched_build->version << ")\n";

    // (b) Unknown build -> automatic pattern-scan fallback
    ClearLogs();
    PeTextInfo unknown_pe = pe;
    unknown_pe.pe_timestamp = 0xDEADBEEFu;
    ResolvedTargets fallback_targets{};
    if (!ResolveTargets(unknown_pe, fallback_targets, &CaptureLog)) {
        std::cerr << "FAIL: ResolveTargets fallback scan failed on unknown build\n";
        return false;
    }
    if (fallback_targets.source != ResolutionSource::PatternFallback || fallback_targets.matched_build != nullptr) {
        std::cerr << "FAIL: Expected ResolutionSource::PatternFallback for unknown build\n";
        return false;
    }
    if (!LogsContain("falling back to .text pattern scan")) {
        std::cerr << "FAIL: Missing pattern-scan fallback log line\n";
        return false;
    }
    if (fallback_targets.map_camera_update != known_targets.map_camera_update ||
        fallback_targets.ccamera_update_matrices != known_targets.ccamera_update_matrices ||
        fallback_targets.compute_pan_delta != known_targets.compute_pan_delta ||
        fallback_targets.update_ground_frustum != known_targets.update_ground_frustum ||
        fallback_targets.update_wrap_cameras != known_targets.update_wrap_cameras) {
        std::cerr << "FAIL: Fallback pattern-scan addresses differ from known-build RVAs\n";
        return false;
    }
    std::cout << "[OK] ResolveTargets unknown build fell back to pattern scan with identical 5 targets\n";

    // (c) Synthetic empty/corrupted .text with known PE header -> prologue check fails,
    //     fallback fails, returns false with all pointers null.
    ClearLogs();
    std::vector<uint8_t> blank_text(1024, 0xCC);
    PeTextInfo corrupt_pe = pe;
    corrupt_pe.text_base = blank_text.data();
    corrupt_pe.text_size = blank_text.size();
    ResolvedTargets corrupt_targets{};
    if (ResolveTargets(corrupt_pe, corrupt_targets, &CaptureLog)) {
        std::cerr << "FAIL: ResolveTargets unexpectedly succeeded on blank .text\n";
        return false;
    }
    if (corrupt_targets.source != ResolutionSource::None ||
        corrupt_targets.map_camera_update != nullptr ||
        corrupt_targets.ccamera_update_matrices != nullptr ||
        corrupt_targets.compute_pan_delta != nullptr ||
        corrupt_targets.update_ground_frustum != nullptr ||
        corrupt_targets.update_wrap_cameras != nullptr) {
        std::cerr << "FAIL: Failed ResolveTargets left non-null pointers\n";
        return false;
    }
    if (!LogsContain("All-or-nothing guard")) {
        std::cerr << "FAIL: Missing all-or-nothing abort log line\n";
        return false;
    }
    std::cout << "[OK] Corrupted/missing patterns aborted cleanly with 0 targets resolved\n";
    return true;
}

}  // namespace

int main(int argc, char** argv) {
    if (!TestMissingTargetAllOrNothing()) return 1;
    if (!TestCreateHookRollback()) return 1;
    if (!TestFullInstallAndShutdown()) return 1;

    const char* exe_path =
        (argc >= 2) ? argv[1] : R"(D:\SteamLibrary\steamapps\common\Hearts of Iron IV\hoi4.exe)";
    if (!TestResolutionModes(exe_path)) return 1;

    std::cout << "All all-or-nothing and multi-version resolution tests passed.\n";
    return 0;
}
