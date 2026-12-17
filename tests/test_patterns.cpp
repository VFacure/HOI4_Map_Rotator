#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "known_builds.h"
#include "patterns.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iostream>
#include <vector>

namespace {

using namespace hoi4_rotator;

bool TestScannerUnit() {
    const uint8_t buf[] = {0x48, 0x8B, 0xC4, 0x11, 0x22, 0x57, 0x48, 0x8B, 0xC4, 0x33, 0x44, 0x57};
    auto r1 = ScanPattern(buf, sizeof(buf), "48 8B C4 11 22 57");
    if (r1.match_count != 1 || r1.first_offset != 0) {
        std::cerr << "FAIL: exact single match\n";
        return false;
    }
    auto r2 = ScanPattern(buf, sizeof(buf), "48 8B C4 ?? ?? 57");
    if (r2.match_count != 2 || r2.first_offset != 0) {
        std::cerr << "FAIL: wildcard multi-match detection\n";
        return false;
    }
    auto r3 = ScanPattern(buf, sizeof(buf), "DE AD BE EF");
    if (r3.match_count != 0) {
        std::cerr << "FAIL: zero-match detection\n";
        return false;
    }
    if (!MatchesPatternAt(buf, sizeof(buf), "48 8B C4 ?? 22 57")) {
        std::cerr << "FAIL: MatchesPatternAt positive check\n";
        return false;
    }
    if (MatchesPatternAt(buf, sizeof(buf), "48 8B C4 99 22 57")) {
        std::cerr << "FAIL: MatchesPatternAt negative check\n";
        return false;
    }
    if (MatchesPatternAt(buf, 3, "48 8B C4 11")) {
        std::cerr << "FAIL: MatchesPatternAt bounds check\n";
        return false;
    }
    std::cout << "[OK] Scanner & prologue matcher unit tests passed\n";
    return true;
}

bool TestYawMath() {
    // Camera at (100, 200, 50) looking at (100, 0, 100) -> offset (0, 200, -50).
    // Rotating by +90 deg around Y: dx' = 0*0 - (-50)*1 = +50, dz' = 0*1 + (-50)*0 = 0.
    // Result: (150, 200, 100).
    constexpr float kHalfPi = 1.5707963267948966f;
    const float dx = 0.0f, dz = -50.0f;
    const float rx = dx * std::cos(kHalfPi) - dz * std::sin(kHalfPi);
    const float rz = dx * std::sin(kHalfPi) + dz * std::cos(kHalfPi);
    if (std::fabs(rx - 50.0f) > 1e-4f || std::fabs(rz - 0.0f) > 1e-4f) {
        std::cerr << "FAIL: yaw 90 deg math\n";
        return false;
    }
    const float d0 = std::hypot(dx, dz);
    const float d1 = std::hypot(rx, rz);
    if (std::fabs(d0 - d1) > 1e-4f) {
        std::cerr << "FAIL: yaw radius preservation\n";
        return false;
    }
    std::cout << "[OK] Yaw math unit tests passed\n";
    return true;
}

}  // namespace

int main(int argc, char** argv) {
    if (!TestScannerUnit() || !TestYawMath()) {
        return 1;
    }

    const char* exe_path =
        (argc >= 2) ? argv[1] : R"(D:\SteamLibrary\steamapps\common\Hearts of Iron IV\hoi4.exe)";

    std::ifstream file(exe_path, std::ios::binary | std::ios::ate);
    if (!file) {
        std::cerr << "FAIL: Could not open executable: " << exe_path << "\n";
        return 1;
    }
    const std::streamsize file_size = file.tellg();
    file.seekg(0, std::ios::beg);

    std::vector<uint8_t> image(static_cast<size_t>(file_size));
    if (!file.read(reinterpret_cast<char*>(image.data()), file_size)) {
        std::cerr << "FAIL: Could not read executable: " << exe_path << "\n";
        return 1;
    }

    if (image.size() < sizeof(IMAGE_DOS_HEADER)) {
        std::cerr << "FAIL: File too small for DOS header\n";
        return 1;
    }
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(image.data());
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) {
        std::cerr << "FAIL: Invalid DOS signature\n";
        return 1;
    }
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(image.data() + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE ||
        nt->FileHeader.Machine != IMAGE_FILE_MACHINE_AMD64) {
        std::cerr << "FAIL: Not a valid x64 PE executable\n";
        return 1;
    }

    const IMAGE_SECTION_HEADER* text_sec = nullptr;
    const IMAGE_SECTION_HEADER* sec = IMAGE_FIRST_SECTION(nt);
    for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i) {
        if (std::memcmp(sec[i].Name, ".text", 5) == 0) {
            text_sec = &sec[i];
            break;
        }
    }
    if (!text_sec) {
        std::cerr << "FAIL: .text section not found\n";
        return 1;
    }

    const uint64_t image_base = nt->OptionalHeader.ImageBase;
    const uint32_t pe_timestamp = nt->FileHeader.TimeDateStamp;
    const uint32_t size_of_image = nt->OptionalHeader.SizeOfImage;
    const uint8_t* text_data = image.data() + text_sec->PointerToRawData;
    const size_t text_size = text_sec->SizeOfRawData;

    std::printf("Loaded %s (TimeDateStamp=0x%08X SizeOfImage=0x%08X .text raw=0x%lX size=0x%zX)\n",
                exe_path,
                pe_timestamp,
                size_of_image,
                static_cast<unsigned long>(text_sec->PointerToRawData),
                text_size);

    const PatternSpec specs[] = {
        kPatMapCameraUpdate,
        kPatCCameraUpdateMatrices,
        kPatMapCameraComputePanDelta,
        kPatMapCameraUpdateGroundFrustum,
        kPatMapCameraUpdateWrapCameras,
    };

    uint32_t scanned_rvas[5] = {};
    bool all_ok = true;
    for (size_t i = 0; i < 5; ++i) {
        const auto& spec = specs[i];
        const PatternMatchResult res = ScanPattern(text_data, text_size, spec.signature);
        if (res.match_count != 1) {
            std::printf("[FAIL] %-34s matches=%zu (expected 1)\n", spec.name, res.match_count);
            all_ok = false;
            continue;
        }
        const uint32_t rva = text_sec->VirtualAddress + static_cast<uint32_t>(res.first_offset);
        scanned_rvas[i] = rva;
        const uint64_t va = image_base + rva;
        std::printf("[OK]   %-34s matches=1  RVA=0x%08X  VA=0x%llX  bytes=",
                    spec.name,
                    rva,
                    static_cast<unsigned long long>(va));
        for (size_t b = 0; b < 8 && (res.first_offset + b) < text_size; ++b) {
            std::printf("%02X ", text_data[res.first_offset + b]);
        }
        std::printf("\n");
    }

    if (!all_ok) {
        std::cerr << "One or more patterns failed unique resolution.\n";
        return 1;
    }

    // Verify known-build lookup hits on this hoi4.exe and matches all 5 RVAs + prologues.
    const KnownBuildEntry* known = FindKnownBuild(pe_timestamp, size_of_image);
    if (!known) {
        std::cerr << "FAIL: FindKnownBuild missed current hoi4.exe build\n";
        return 1;
    }
    const uint32_t known_rvas[5] = {
        known->rva_map_camera_update,
        known->rva_ccamera_update_matrices,
        known->rva_compute_pan_delta,
        known->rva_update_ground_frustum,
        known->rva_update_wrap_cameras,
    };
    for (size_t i = 0; i < 5; ++i) {
        if (known_rvas[i] != scanned_rvas[i]) {
            std::cerr << "FAIL: Known-build RVA mismatch for " << specs[i].name << "\n";
            return 1;
        }
        const size_t off = known_rvas[i] - text_sec->VirtualAddress;
        if (!MatchesPatternAt(text_data + off, text_size - off, specs[i].signature)) {
            std::cerr << "FAIL: Known-build prologue check failed for " << specs[i].name << "\n";
            return 1;
        }
    }
    if (FindKnownBuild(pe_timestamp ^ 0xFFFFFFFFu, size_of_image) != nullptr) {
        std::cerr << "FAIL: Unknown PE fingerprint unexpectedly matched known-builds table\n";
        return 1;
    }

    std::printf("[OK] Known-build lookup hit (%s: %s) and verified all 5 RVAs & prologues.\n",
                known->version,
                known->label);
    std::cout << "All 5 hoi4.exe patterns and known-build checks passed.\n";
    return 0;
}
