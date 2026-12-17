#include "config.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <sstream>
#include <string>

namespace hoi4_rotator {
namespace {

std::string Trim(const std::string& s) {
    std::size_t start = 0;
    while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start]))) {
        ++start;
    }
    std::size_t end = s.size();
    while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1]))) {
        --end;
    }
    return s.substr(start, end - start);
}

std::string ToLower(std::string s) {
    for (char& c : s) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return s;
}

std::string StripInlineComment(const std::string& s) {
    for (std::size_t i = 0; i < s.size(); ++i) {
        if (s[i] == ';' || s[i] == '#') {
            return s.substr(0, i);
        }
    }
    return s;
}

bool ParseBool(const std::string& text, bool& out) {
    const std::string v = ToLower(Trim(text));
    if (v == "1" || v == "true" || v == "yes" || v == "on") {
        out = true;
        return true;
    }
    if (v == "0" || v == "false" || v == "no" || v == "off") {
        out = false;
        return true;
    }
    return false;
}

bool ParseFloat(const std::string& text, float& out) {
    const std::string v = Trim(text);
    if (v.empty()) {
        return false;
    }
    char* end = nullptr;
    float parsed = std::strtof(v.c_str(), &end);
    if (!end || end == v.c_str() || *end != '\0') {
        return false;
    }
    out = parsed;
    return true;
}

}  // namespace

bool ParseVirtualKey(const std::string& text, int& out_vk) {
    const std::string v = ToLower(Trim(text));
    if (v.empty()) {
        return false;
    }
    if (v == "none" || v == "disabled" || v == "0") {
        out_vk = 0;
        return true;
    }

    // Single ASCII letter A-Z or digit 0-9.
    if (v.size() == 1) {
        unsigned char ch = static_cast<unsigned char>(v[0]);
        if (ch >= 'a' && ch <= 'z') {
            out_vk = static_cast<int>('A' + (ch - 'a'));
            return true;
        }
        if (ch >= '0' && ch <= '9') {
            out_vk = static_cast<int>(ch);
            return true;
        }
    }

    // Function keys F1-F24.
    if (v.size() >= 2 && v[0] == 'f' && std::isdigit(static_cast<unsigned char>(v[1]))) {
        char* end = nullptr;
        long fnum = std::strtol(v.c_str() + 1, &end, 10);
        if (end && *end == '\0' && fnum >= 1 && fnum <= 24) {
            out_vk = VK_F1 + static_cast<int>(fnum - 1);
            return true;
        }
    }

    // Common named keys.
    if (v == "alt" || v == "menu" || v == "vk_menu") { out_vk = VK_MENU; return true; }
    if (v == "lalt" || v == "vk_lmenu") { out_vk = VK_LMENU; return true; }
    if (v == "ralt" || v == "vk_rmenu") { out_vk = VK_RMENU; return true; }
    if (v == "ctrl" || v == "control" || v == "vk_control") { out_vk = VK_CONTROL; return true; }
    if (v == "lctrl" || v == "vk_lcontrol") { out_vk = VK_LCONTROL; return true; }
    if (v == "rctrl" || v == "vk_rcontrol") { out_vk = VK_RCONTROL; return true; }
    if (v == "shift" || v == "vk_shift") { out_vk = VK_SHIFT; return true; }
    if (v == "lshift" || v == "vk_lshift") { out_vk = VK_LSHIFT; return true; }
    if (v == "rshift" || v == "vk_rshift") { out_vk = VK_RSHIFT; return true; }
    if (v == "home" || v == "vk_home") { out_vk = VK_HOME; return true; }
    if (v == "end" || v == "vk_end") { out_vk = VK_END; return true; }
    if (v == "insert" || v == "ins" || v == "vk_insert") { out_vk = VK_INSERT; return true; }
    if (v == "delete" || v == "del" || v == "vk_delete") { out_vk = VK_DELETE; return true; }
    if (v == "pageup" || v == "pgup" || v == "vk_prior") { out_vk = VK_PRIOR; return true; }
    if (v == "pagedown" || v == "pgdn" || v == "vk_next") { out_vk = VK_NEXT; return true; }
    if (v == "space" || v == "vk_space") { out_vk = VK_SPACE; return true; }
    if (v == "tab" || v == "vk_tab") { out_vk = VK_TAB; return true; }
    if (v == "backspace" || v == "vk_back") { out_vk = VK_BACK; return true; }
    if (v == "numpad0") { out_vk = VK_NUMPAD0; return true; }
    if (v == "numpad1") { out_vk = VK_NUMPAD1; return true; }
    if (v == "numpad2") { out_vk = VK_NUMPAD2; return true; }
    if (v == "numpad3") { out_vk = VK_NUMPAD3; return true; }
    if (v == "numpad4") { out_vk = VK_NUMPAD4; return true; }
    if (v == "numpad5") { out_vk = VK_NUMPAD5; return true; }
    if (v == "numpad6") { out_vk = VK_NUMPAD6; return true; }
    if (v == "numpad7") { out_vk = VK_NUMPAD7; return true; }
    if (v == "numpad8") { out_vk = VK_NUMPAD8; return true; }
    if (v == "numpad9") { out_vk = VK_NUMPAD9; return true; }
    if (v == "left" || v == "vk_left") { out_vk = VK_LEFT; return true; }
    if (v == "right" || v == "vk_right") { out_vk = VK_RIGHT; return true; }
    if (v == "up" || v == "vk_up") { out_vk = VK_UP; return true; }
    if (v == "down" || v == "vk_down") { out_vk = VK_DOWN; return true; }
    if (v == "comma" || v == ",") { out_vk = VK_OEM_COMMA; return true; }
    if (v == "period" || v == ".") { out_vk = VK_OEM_PERIOD; return true; }
    if (v == "lbracket" || v == "[") { out_vk = VK_OEM_4; return true; }
    if (v == "rbracket" || v == "]") { out_vk = VK_OEM_6; return true; }

    // Hex (0xNN) or decimal VK code.
    char* end = nullptr;
    int base = (v.size() > 2 && v[0] == '0' && v[1] == 'x') ? 16 : 10;
    long code = std::strtol(v.c_str(), &end, base);
    if (end && *end == '\0' && code >= 0 && code <= 0xFF) {
        out_vk = static_cast<int>(code);
        return true;
    }

    return false;
}

void ParseConfigText(const std::string& ini_text, Config& out_cfg) {
    out_cfg = Config{};
    std::istringstream stream(ini_text);
    std::string line;
    while (std::getline(stream, line)) {
        // Strip UTF-8 BOM if present on first line.
        if (line.size() >= 3 &&
            static_cast<unsigned char>(line[0]) == 0xEF &&
            static_cast<unsigned char>(line[1]) == 0xBB &&
            static_cast<unsigned char>(line[2]) == 0xBF) {
            line.erase(0, 3);
        }
        std::string cleaned = Trim(StripInlineComment(line));
        if (cleaned.empty() || cleaned.front() == '[') {
            continue;
        }
        const std::size_t eq = cleaned.find('=');
        if (eq == std::string::npos) {
            continue;
        }
        const std::string key = ToLower(Trim(cleaned.substr(0, eq)));
        const std::string val = Trim(cleaned.substr(eq + 1));

        bool bval = false;
        float fval = 0.0f;
        int vkval = 0;

        if (key == "enabled") {
            if (ParseBool(val, bval)) out_cfg.enabled = bval;
        } else if (key == "rotate_left_key") {
            if (ParseVirtualKey(val, vkval)) out_cfg.vk_rotate_left = vkval;
        } else if (key == "rotate_right_key") {
            if (ParseVirtualKey(val, vkval)) out_cfg.vk_rotate_right = vkval;
        } else if (key == "reset_key") {
            if (ParseVirtualKey(val, vkval)) out_cfg.vk_reset = vkval;
        } else if (key == "modifier_key") {
            if (ParseVirtualKey(val, vkval)) out_cfg.vk_modifier = vkval;
        } else if (key == "enable_middle_drag") {
            if (ParseBool(val, bval)) out_cfg.enable_middle_drag = bval;
        } else if (key == "enable_alt_right_drag") {
            if (ParseBool(val, bval)) out_cfg.enable_alt_right_drag = bval;
        } else if (key == "invert_mouse_drag") {
            if (ParseBool(val, bval)) out_cfg.invert_mouse_drag = bval;
        } else if (key == "mouse_sensitivity") {
            if (ParseFloat(val, fval)) {
                out_cfg.mouse_sensitivity = std::clamp(fval, 0.0001f, 0.1f);
            }
        } else if (key == "key_speed_deg_per_sec") {
            if (ParseFloat(val, fval)) {
                out_cfg.key_speed_deg_per_sec = std::clamp(fval, 5.0f, 720.0f);
            }
        } else if (key == "camera_relative_pan") {
            if (ParseBool(val, bval)) out_cfg.camera_relative_pan = bval;
        } else if (key == "smooth_rotation") {
            if (ParseBool(val, bval)) out_cfg.smooth_rotation = bval;
        } else if (key == "smooth_factor") {
            if (ParseFloat(val, fval)) {
                out_cfg.smooth_factor = std::clamp(fval, 1.0f, 60.0f);
            }
        }
    }
}

bool LoadConfigFile(const std::wstring& path, Config& out_cfg) {
    out_cfg = Config{};
    HANDLE file = CreateFileW(
        path.c_str(),
        GENERIC_READ,
        FILE_SHARE_READ | FILE_SHARE_WRITE,
        nullptr,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return false;
    }

    LARGE_INTEGER size{};
    bool ok = GetFileSizeEx(file, &size) && size.QuadPart >= 0 && size.QuadPart <= 65536;
    std::string content;
    if (ok && size.QuadPart > 0) {
        content.resize(static_cast<std::size_t>(size.QuadPart));
        DWORD read = 0;
        ok = ReadFile(file, content.data(), static_cast<DWORD>(content.size()), &read, nullptr) &&
             read == content.size();
    }
    CloseHandle(file);

    if (!ok) {
        return false;
    }
    ParseConfigText(content, out_cfg);
    return true;
}

}  // namespace hoi4_rotator
