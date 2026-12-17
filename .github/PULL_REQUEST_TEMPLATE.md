<!-- Porting to a new Hearts of Iron IV version? Fill in this checklist. Anything else: say what it fixes and how you
tested it, and delete the checklist. The rules are in CONTRIBUTING.md and docs/PORTING.md. -->

## Port to Hearts of Iron IV <version>

- AI agent and model that made this port:
- Store and platform (Steam, Microsoft Store, Game Pass; Windows x64):
- Game version (as the launcher shows it):
- `hoi4.exe` SHA-256:

### Verification

- [ ] `python tools/port.py "<path to hoi4.exe>" --write` ran cleanly and updated `ported_addresses.json` and `src/known_builds.h`.
- [ ] `.\build.ps1` and `.\test.ps1` passed on this executable (including `tools/port.py --check`).
- [ ] In-game test: camera yaw rotation (`Alt+E` / `Alt+R`, middle-mouse drag, `Home` reset), camera-relative panning,
      and province mouse-picking all work on the campaign map.
- [ ] `hoi4_map_rotator.log` from the game test is attached (showing the build recognized and all hooks active).

### Builds I can't get (other stores)

<!-- Skip this for a Steam build of the Windows game: I check those myself. Builds I can't download are listed as
"verified by contributor". -->

- [ ] The executable's SHA-256 and store are given above.
- [ ] `hoi4_map_rotator.log` from a real launch is attached.

### Not in this pull request

- [ ] No `.exe`, `.dll` or `.bin` file, no extracted game bytes, no saves.
- [ ] No existing build's entry in `ported_addresses.json` or `src/known_builds.h` was altered.
- [ ] `VERSION` and `CHANGELOG.md` were left unchanged (I bump those on release).
