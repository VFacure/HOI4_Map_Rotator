# Porting guide for coding agents

The project: https://github.com/VFacure/HOI4_Map_Rotator. If you were handed only this page, clone it first.

You're porting HOI4 Map Rotator to a `hoi4.exe` build that isn't in its known-builds table yet, for a person who will open a pull request. Read this whole page before running anything.

## How the DLL finds its hooks

`version.dll` hooks five Clausewitz engine routines inside `hoi4.exe`:

- `CMapCamera::Update`
- `CCamera::UpdateMatrices`
- `CMapCamera::ComputePanDelta`
- `CMapCamera::UpdateGroundFrustum`
- `CMapCamera::UpdateWrapCameras`

At startup, the DLL reads `hoi4.exe`'s PE `TimeDateStamp` and `SizeOfImage` and checks `src/known_builds.h`, which is generated from `ported_addresses.json`. If the build matches an entry, it verifies the expected instruction bytes at each recorded RVA before hooking. If the build isn't in the table, it falls back to scanning `.text` with the byte patterns in `src/patterns.h`.

Startup is all or nothing. If any hook site can't be located, fails verification, or fails to install, every installed hook is rolled back and the mod turns itself off cleanly. `hoi4.exe` on disk is never modified.

## The rules

1. **Exact, or off.** Never add an entry to `ported_addresses.json` by copying RVAs from another build, never loosen a pattern to match multiple sites, and never edit a test's expectation to make it pass. Every RVA must be verified uniquely against the target `hoi4.exe`.
2. Never commit the game: no `.exe`, `.dll` or `.bin` file, no extracted bytes or disassembly, and no saves. The repo only holds PE fingerprints, RVAs, pattern definitions and source code.
3. Change only the port. Leave existing entries in `ported_addresses.json` alone, and don't change `VERSION`, `CHANGELOG.md`, or hook behaviour unless a game update genuinely changed a routine's calling convention or struct layout. If a routine's code actually changed (not just moved), stop and explain it to the person before editing `src/camera_hooks.cpp` or `src/patterns.h`.
4. Don't start the game. The in-game test belongs to the person (step 5). Never open a visible window.
5. Stop and ask the person when a pattern doesn't match uniquely, when `tools/port.py` fails and its error doesn't say why, or when any offline test fails. "I couldn't locate `CMapCamera::Update` because its prologue changed" is a good result.

## The steps

Work from the repo root in PowerShell.

1. Dry-run the port tool against the target executable to verify all five patterns match uniquely:

   ```powershell
   python tools/port.py "C:\path\to\Hearts of Iron IV\hoi4.exe"
   ```

   If all five sites match uniquely, write the entry to `ported_addresses.json` and regenerate `src/known_builds.h`:

   ```powershell
   python tools/port.py "C:\path\to\Hearts of Iron IV\hoi4.exe" --write
   ```

   `tools/port.py` reads the game version and label from `launcher-settings.json` beside `hoi4.exe` (or pass `--version "<version>" --label "<label>"`). You can also run `python tools/port.py --regen` to regenerate `src/known_builds.h` from `ported_addresses.json`, and `python tools/port.py --check` to verify both files are in sync.

   If `tools/port.py` reports a missing or ambiguous pattern, stop and inspect the mismatch before changing anything. Do not hand-edit `src/known_builds.h`; always regenerate it with `tools/port.py`.

2. Build the DLL and offline test binaries:

   ```powershell
   .\build.ps1
   ```

   Pass `-Toolchain C:\path\to\llvm-mingw-ucrt-x86_64` if `clang++` isn't on `PATH` or `LLVM_MINGW`.

3. Run the offline test suite against the target executable:

   ```powershell
   .\test.ps1 -SkipBuild -GameExecutable "C:\path\to\Hearts of Iron IV\hoi4.exe"
   ```

   Every test must pass: `tools/port.py --check`, config parser unit tests, all 17 forwarded `version.dll` exports, known-build lookup and prologue verification, and unique pattern-scan matches on `hoi4.exe`.

4. Check `git status` and `git diff`. Confirm that only `ported_addresses.json`, `src/known_builds.h` (and any necessary pattern update) are changed, and that no binary files or game data are staged.

5. Ask the person to run the in-game test:
   - Copy `build\version.dll` and `build\hoi4_map_rotator.ini` into their Hearts of Iron IV folder beside `hoi4.exe` (or run `.\install.ps1 -GameDirectory "<path>"`).
   - Launch the game, load a campaign or start a new game, test `Alt+E` / `Alt+R`, middle-mouse drag, `Home` reset, WASD panning while rotated, and clicking provinces while rotated.
   - Close the game and hand back `hoi4_map_rotator.log` from the game folder.

6. Confirm `hoi4_map_rotator.log` shows the new build matched in the known-builds table and all five hooks installed cleanly. Then open the pull request using the PR template.

## What the pull request contains

- `ported_addresses.json` with the new build entry added (existing entries untouched).
- Regenerated `src/known_builds.h`.
- Any necessary `src/patterns.h` or `src/camera_hooks.cpp` adjustment, explained in the PR description.
- `hoi4_map_rotator.log` from the in-game test attached in the PR description.

## What happens next

If the build is a Steam Windows version, I download that exact `hoi4.exe`, verify its SHA-256 and PE fingerprint, rerun `tools/port.py` and `test.ps1`, and play-test it before merging. Builds from stores I don't own are reviewed from the diff and log and listed as *verified by contributor* ([CONTRIBUTING.md](../CONTRIBUTING.md#how-i-accept-a-port)).
