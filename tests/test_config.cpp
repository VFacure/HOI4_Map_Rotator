#include "config.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

namespace {

int g_failures = 0;

void Check(bool cond, const char* msg) {
    if (!cond) {
        std::fprintf(stderr, "FAIL: %s\n", msg);
        ++g_failures;
    }
}

bool Near(float a, float b, float eps = 1e-5f) {
    return std::fabs(a - b) <= eps;
}

}  // namespace

int main() {
    using namespace hoi4_rotator;

    int vk = -1;
    Check(ParseVirtualKey("Q", vk) && vk == 0x51, "ParseVirtualKey('Q')");
    Check(ParseVirtualKey("e", vk) && vk == 0x45, "ParseVirtualKey('e')");
    Check(ParseVirtualKey("Alt", vk) && vk == 0x12, "ParseVirtualKey('Alt')");
    Check(ParseVirtualKey("Home", vk) && vk == 0x24, "ParseVirtualKey('Home')");
    Check(ParseVirtualKey("F12", vk) && vk == 0x7B, "ParseVirtualKey('F12')");
    Check(ParseVirtualKey("None", vk) && vk == 0, "ParseVirtualKey('None')");
    Check(ParseVirtualKey("0x41", vk) && vk == 0x41, "ParseVirtualKey('0x41')");
    Check(!ParseVirtualKey("NotAKey", vk), "ParseVirtualKey invalid rejected");

    // Defaults on empty input.
    Config cfg;
    ParseConfigText("", cfg);
    Check(cfg.enabled == true, "default enabled");
    Check(cfg.vk_modifier == 0x12, "default modifier Alt");
    Check(cfg.vk_rotate_left == 0x51, "default left Q");
    Check(cfg.vk_rotate_right == 0x45, "default right E");
    Check(cfg.vk_reset == 0x24, "default reset Home");
    Check(cfg.enable_middle_drag == true, "default middle drag");
    Check(cfg.enable_alt_right_drag == true, "default alt right drag");
    Check(cfg.invert_mouse_drag == false, "default invert false");
    Check(Near(cfg.mouse_sensitivity, 0.005f), "default mouse sensitivity");
    Check(Near(cfg.key_speed_deg_per_sec, 90.0f), "default key speed");
    Check(cfg.camera_relative_pan == true, "default camera_relative_pan");
    Check(cfg.smooth_rotation == true, "default smooth_rotation");
    Check(Near(cfg.smooth_factor, 14.0f), "default smooth_factor");

    // Custom INI with UTF-8 BOM, comments, mixed case, and clamping.
    const std::string ini =
        "\xEF\xBB\xBF"
        "; comment line\n"
        "[General]\n"
        "enabled = false ; inline comment\n"
        "[Controls]\n"
        "modifier_key = Ctrl\n"
        "rotate_left_key = A\n"
        "rotate_right_key = D\n"
        "reset_key = F5\n"
        "enable_middle_drag = no\n"
        "enable_alt_right_drag = 0\n"
        "invert_mouse_drag = yes\n"
        "mouse_sensitivity = 0.01\n"
        "key_speed_deg_per_sec = 9999.0\n"
        "[Camera]\n"
        "camera_relative_pan = false\n"
        "smooth_rotation = off\n"
        "smooth_factor = 0.1\n";

    ParseConfigText(ini, cfg);
    Check(cfg.enabled == false, "custom enabled=false");
    Check(cfg.vk_modifier == 0x11, "custom modifier=Ctrl");
    Check(cfg.vk_rotate_left == 'A', "custom left=A");
    Check(cfg.vk_rotate_right == 'D', "custom right=D");
    Check(cfg.vk_reset == 0x74, "custom reset=F5");
    Check(cfg.enable_middle_drag == false, "custom middle_drag=no");
    Check(cfg.enable_alt_right_drag == false, "custom alt_right_drag=0");
    Check(cfg.invert_mouse_drag == true, "custom invert=yes");
    Check(Near(cfg.mouse_sensitivity, 0.01f), "custom mouse_sensitivity");
    Check(Near(cfg.key_speed_deg_per_sec, 720.0f), "clamped key_speed_deg_per_sec");
    Check(cfg.camera_relative_pan == false, "custom camera_relative_pan");
    Check(cfg.smooth_rotation == false, "custom smooth_rotation");
    Check(Near(cfg.smooth_factor, 1.0f), "clamped smooth_factor");

    // Missing file returns false and leaves defaults.
    Config missing_cfg;
    bool loaded = LoadConfigFile(L"nonexistent_hoi4_map_rotator_test.ini", missing_cfg);
    Check(!loaded, "missing file returns false");
    Check(missing_cfg.enabled == true, "missing file keeps defaults");

    if (g_failures == 0) {
        std::printf("test_config: PASS\n");
        return 0;
    }
    std::fprintf(stderr, "test_config: %d failure(s)\n", g_failures);
    return 1;
}
