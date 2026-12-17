# HOI4 Map Rotator

A native x64 DLL mod for Hearts of Iron IV that lets you rotate the campaign map camera around the vertical axis.

Hearts of Iron IV locks the camera to north-up. With this DLL in the game folder, you can spin the map freely with the mouse or keyboard while WASD, arrow keys, edge scrolling and province clicking all follow your current view.

It sits beside `hoi4.exe` as a `version.dll` proxy, so it works with vanilla and with any map or overhaul mod without touching game files or mod load order. Single player and local play only. Don't expect it to be allowed in competitive multiplayer lobbies, and use it at your own risk.

## Supported versions

It works with all mods on 64-bit Windows (DirectX 11). One DLL carries a table of known builds matched by PE timestamp and image size (with prologue verification), plus a byte-pattern scanner as fallback for unlisted builds.

| Release | Hearts of Iron IV | Store, platform | PE timestamp / image size | Verified |
|---|---|---|---|---|
| 1.1.0 | 1.20.2.1 (Operation Postern, checksum cd8b) | Steam, Windows x64 | `0x6B201DE4` / `0x038B5000` | by me |

At startup, the DLL reads `hoi4.exe`'s PE header (`TimeDateStamp` and `SizeOfImage`) and checks the known-builds table. When a build matches, it verifies the expected instruction bytes at each recorded address before hooking. If your build isn't in the table yet, it falls back to scanning `.text` for the five camera and panning patterns. Startup is all or nothing: if any hook site misses, fails verification or fails to install, every installed hook is rolled back cleanly, the mod logs what happened in `hoi4_map_rotator.log`, and the game runs unmodified. It never runs half on.

### Not on the list? Port it

Game patches can move or change the engine routines this mod hooks, and I can only verify builds I have. Every port you send in is a version everyone gets to play.

- Fork this repo, open it in your AI coding agent and give it [docs/PORTING.md](docs/PORTING.md). The agent runs the port tool, builds and tests. You play one short in-game check.
- Open a pull request ([CONTRIBUTING.md](CONTRIBUTING.md)). I check every port, and the next release covers your version with credit in [CHANGELOG.md](CHANGELOG.md).
- No agent? Open an [Unsupported Hearts of Iron IV version](https://github.com/VFacure/HOI4_Map_Rotator/issues/new?template=unsupported_version.yml) issue with `hoi4_map_rotator.log` from your game folder.

## Install

1. Close Hearts of Iron IV.
2. Download the release archive from [Releases](https://github.com/VFacure/HOI4_Map_Rotator/releases/latest) (or build from source below).
3. Copy `version.dll` and `hoi4_map_rotator.ini` into your Hearts of Iron IV folder, right beside `hoi4.exe` (on Steam: Manage -> Browse local files).
4. Start the game as usual.

To update, replace `version.dll` (keep your `hoi4_map_rotator.ini` unless you want the new defaults). To uninstall, close the game and delete `version.dll`, `hoi4_map_rotator.ini` and `hoi4_map_rotator.log`. Your saves load fine either way. **Do not overwrite an existing `version.dll` from another mod** — the two will conflict.

## Controls

Default bindings (editable in `hoi4_map_rotator.ini`):

| Action | Default |
|---|---|
| Rotate map (mouse) | Hold middle mouse button and drag horizontally |
| Rotate map (alternate mouse) | Hold Alt + right mouse button and drag horizontally |
| Rotate counter-clockwise | Alt + E |
| Rotate clockwise | Alt + R |
| Reset to north-up | Home |

## Configuration

Edit `hoi4_map_rotator.ini` in any text editor. Changes take effect the next time you start the game.

| Setting | Default | Description |
|---|---|---|
| `enabled` | `true` | Turn the mod on or off without removing `version.dll` |
| `modifier_key` | `Alt` | Modifier required for keyboard rotation (`Alt`, `Ctrl`, `Shift`, or `None`) |
| `rotate_left_key` | `E` | Key to rotate counter-clockwise |
| `rotate_right_key` | `R` | Key to rotate clockwise |
| `reset_key` | `Home` | Key to snap back to 0 degrees |
| `enable_middle_drag` | `true` | Allow middle-mouse horizontal drag rotation |
| `enable_alt_right_drag` | `true` | Allow Alt + right-mouse horizontal drag rotation |
| `invert_mouse_drag` | `false` | Reverse horizontal mouse drag direction |
| `mouse_sensitivity` | `0.005` | Mouse drag speed in radians per pixel (`0.0001` to `0.1`) |
| `key_speed_deg_per_sec` | `90.0` | Keyboard rotation speed in degrees per second (`5` to `720`) |
| `camera_relative_pan` | `true` | Rotate WASD, arrow and edge panning to match the camera yaw |
| `smooth_rotation` | `true` | Smoothly ease the camera toward the target angle |
| `smooth_factor` | `14.0` | Smoothing stiffness (`1` to `60`, higher is snappier) |

## Reporting bugs

Open a [Bug or crash](https://github.com/VFacure/HOI4_Map_Rotator/issues/new?template=bug_report.yml) issue and attach `hoi4_map_rotator.log` from your game folder along with your Hearts of Iron IV version number.

## Building

Requires an x64 LLVM-MinGW toolchain (`clang++` targeting `x86_64-w64-mingw32`) and Python 3 for the proxy export check and port tool.

```powershell
.\build.ps1 -Toolchain C:\path\to\llvm-mingw-ucrt-x86_64
.\test.ps1 -SkipBuild -GameExecutable "D:\SteamLibrary\steamapps\common\Hearts of Iron IV\hoi4.exe"
.\install.ps1 -GameDirectory "D:\SteamLibrary\steamapps\common\Hearts of Iron IV"
```

`build.ps1` writes `version.dll` and `hoi4_map_rotator.ini` into `build/`. `test.ps1` runs the config parser tests, checks all 17 forwarded `version.dll` exports against `C:\Windows\System32\version.dll`, and runs the offline known-build and pattern-scan checks against `hoi4.exe` without launching the game.

## What it does

Windows loads `version.dll` from the game folder instead of `C:\Windows\System32\version.dll`. All 17 system exports are forwarded straight to the system library by the linker (`src/version.def`). Inside `hoi4.exe`, the DLL resolves the Clausewitz camera, panning and input routines from its known-builds table or by byte-pattern scan, installs MinHook detours for yaw rotation and camera-relative panning, and leaves `hoi4.exe` untouched on disk. It contains no network or telemetry code; the only file it writes is `hoi4_map_rotator.log` beside itself.

## Credits

- Hooking library: [MinHook](https://github.com/TsudaKageyu/minhook) by Tsuda Kageyu (BSD 2-Clause license, see [THIRD-PARTY-NOTICES.txt](THIRD-PARTY-NOTICES.txt)).
- Hearts of Iron IV is a trademark of Paradox Interactive AB. This is an independent fan project and is not affiliated with or endorsed by Paradox Interactive.

## License

Project source code is released under the [MIT License](LICENSE).
