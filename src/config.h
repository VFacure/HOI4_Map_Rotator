#pragma once

#include "camera_hooks.h"

#include <string>

namespace hoi4_rotator {

// Parses a virtual-key name ("Q", "Alt", "Home", "F5", "None", "0x51", etc.).
// Returns true on success and stores the VK code (0 for "None") in `out_vk`.
bool ParseVirtualKey(const std::string& text, int& out_vk);

// Parses INI content into `out_cfg` (starting from default values).
// Unknown keys are ignored; malformed values leave the field at its default.
void ParseConfigText(const std::string& ini_text, Config& out_cfg);

// Loads `hoi4_map_rotator.ini` from `path`. Returns true if the file was found
// and read; returns false (with defaults populated in `out_cfg`) otherwise.
bool LoadConfigFile(const std::wstring& path, Config& out_cfg);

}  // namespace hoi4_rotator
