# Changelog

## 1.1.0

- Known-builds table matched by PE `TimeDateStamp` and `SizeOfImage` with prologue verification, keeping the `.text` byte-pattern scanner as a fallback for unlisted builds.
- All-or-nothing hook startup: if any of the five camera or panning hooks fails to locate, verify or install, every installed hook is rolled back cleanly and the game runs unmodified.
- Default keyboard rotation keys changed to `Alt+E` and `Alt+R` (`Alt+Q` opened the focus tree).
- Added `tools/port.py`, `docs/PORTING.md`, `CONTRIBUTING.md`, and GitHub issue and pull request templates for community ports.

## 1.0.0

- Initial release: x64 `version.dll` proxy for Hearts of Iron IV with camera yaw rotation, camera-relative panning, intact province picking, INI configuration, and offline tests.
