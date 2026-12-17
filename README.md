# HOI4 Map Rotator

A native x64 DLL mod for Hearts of Iron IV that lets you rotate the campaign map camera around the vertical axis.

Hearts of Iron IV locks the camera to north-up. With this DLL in the game folder, you can spin the map freely with the mouse or keyboard while WASD, arrow keys, edge scrolling and province clicking all follow your current view.

It sits beside `hoi4.exe` as a `version.dll` proxy, so it works with vanilla and with any map or overhaul mod without touching game files or mod load order. Single player and local play only — do not expect it to be allowed in competitive multiplayer lobbies, and use it at your own risk.

## Supported versions

- Hearts of Iron IV (64-bit Windows, DirectX 11).
- No exact executable hash is required. The DLL finds the camera, panning and mouse-picking code by instruction patterns at startup. If a future game patch changes those instructions, the mod turns itself off, logs which pattern missed in `hoi4_map_rotator.log`, and lets the game run unmodified until I update it.

## Install

1. Close Hearts of Iron IV.
2. Download the release archive from [Releases](https://github.com/VFacure/HOI4_Map_Rotator/releases/latest) (or build from source below).
3. Copy `version.dll` and `hoi4_map_rotator.ini` into your Hearts of Iron IV folder, right beside `hoi4.exe` (for example `SteamLibrary\steamapps\common\Hearts of Iron IV\`).
4. Start the game as usual.

To uninstall, close the game and delete `version.dll` (and `hoi4_map_rotator.ini` / `hoi4_map_rotator.log` if you no longer want them). If you already use another mod that provides a `version.dll`, **do not overwrite it** — the two will conflict.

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

If rotation does not activate or something behaves oddly, open an issue on GitHub and attach `hoi4_map_rotator.log` from your game folder along with your Hearts of Iron IV version number.

## Building

Requires an x64 LLVM-MinGW toolchain (`clang++` targeting `x86_64-w64-mingw32`) and Python 3 for the proxy export check.

```powershell
.\build.ps1 -Toolchain C:\path\to\llvm-mingw-ucrt-x86_64
.\test.ps1 -SkipBuild -GameExecutable "D:\SteamLibrary\steamapps\common\Hearts of Iron IV\hoi4.exe"
.\install.ps1 -GameDirectory "D:\SteamLibrary\steamapps\common\Hearts of Iron IV"
```

`build.ps1` writes `version.dll` and `hoi4_map_rotator.ini` into `build/`. `test.ps1` runs the config parser tests, checks all 17 forwarded `version.dll` exports against `C:\Windows\System32\version.dll`, and runs the offline pattern scanner against `hoi4.exe` without launching the game.

## What it does

Windows loads `version.dll` from the game folder instead of `C:\Windows\System32\version.dll`. All 17 system exports are forwarded straight to the system library by the linker (`src/version.def`). When loaded inside `hoi4.exe`, the DLL scans the executable in memory for the Clausewitz camera and input routines, installs MinHook detours for yaw rotation and camera-relative panning, and leaves `hoi4.exe` untouched on disk. It contains no network or telemetry code; the only file it writes is `hoi4_map_rotator.log` beside itself.

## Credits

- Hooking library: [MinHook](https://github.com/TsudaKageyu/minhook) by Tsuda Kageyu (BSD 2-Clause license, see [THIRD-PARTY-NOTICES.txt](THIRD-PARTY-NOTICES.txt)).
- Hearts of Iron IV is a trademark of Paradox Interactive AB. This is an independent fan project and is not affiliated with or endorsed by Paradox Interactive.

## License

Project source code is released under the [MIT License](LICENSE).
