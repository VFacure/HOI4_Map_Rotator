#define WIN32_LEAN_AND_MEAN
#include <windows.h>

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
    std::cout << "[OK] Scanner unit tests passed\n";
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
    // Distance from look-at must be invariant under rotation.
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
    const uint8_t* text_data = image.data() + text_sec->PointerToRawData;
    const size_t text_size = text_sec->SizeOfRawData;

    std::printf("Loaded %s (.text raw=0x%lX size=0x%zX VA=0x%llX)\n",
                exe_path,
                static_cast<unsigned long>(text_sec->PointerToRawData),
                text_size,
                static_cast<unsigned long long>(image_base + text_sec->VirtualAddress));

    const PatternSpec specs[] = {
        kPatMapCameraUpdate,
        kPatCCameraUpdateMatrices,
        kPatMapCameraComputePanDelta,
        kPatMapCameraUpdateGroundFrustum,
        kPatMapCameraUpdateWrapCameras,
    };

    bool all_ok = true;
    for (const auto& spec : specs) {
        const PatternMatchResult res = ScanPattern(text_data, text_size, spec.signature);
        if (res.match_count != 1) {
            std::printf("[FAIL] %-34s matches=%zu (expected 1)\n", spec.name, res.match_count);
            all_ok = false;
            continue;
        }
        const uint64_t rva = text_sec->VirtualAddress + res.first_offset;
        const uint64_t va = image_base + rva;
        std::printf("[OK]   %-34s matches=1  RVA=0x%08llX  VA=0x%llX  bytes=",
                    spec.name,
                    static_cast<unsigned long long>(rva),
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
    std::cout << "All 5 hoi4.exe patterns resolved uniquely (1 match each).\n";
    return 0;
}
