#!/usr/bin/env python3
"""Scan a hoi4.exe binary for HOI4 Map Rotator hook sites and update the known-builds table.

Usage:
    python tools/port.py <path/to/hoi4.exe> [--version 1.20.2.1] [--label "..."] [--write]
    python tools/port.py --regen
    python tools/port.py --check

Modes:
  (default)  Scan the given hoi4.exe, verify all 5 hook sites uniquely, and print its
             PE fingerprint (TimeDateStamp, SizeOfImage) and RVAs.
  --write    Also add or update the build entry in ported_addresses.json and regenerate
             src/known_builds.h.
  --regen    Regenerate src/known_builds.h directly from ported_addresses.json without
             needing a hoi4.exe on disk.
  --check    Verify that src/known_builds.h matches ported_addresses.json (exit 0 if
             in sync, 1 otherwise).
"""
from __future__ import annotations

import argparse
import hashlib
import json
import re
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
PATTERNS_H = ROOT / "src" / "patterns.h"
PORTED_JSON = ROOT / "ported_addresses.json"
KNOWN_BUILDS_H = ROOT / "src" / "known_builds.h"

SITE_ORDER = [
    ("CMapCamera::Update", "rva_map_camera_update"),
    ("CCamera::UpdateMatrices", "rva_ccamera_update_matrices"),
    ("CMapCamera::ComputePanDelta", "rva_compute_pan_delta"),
    ("CMapCamera::UpdateGroundFrustum", "rva_update_ground_frustum"),
    ("CMapCamera::UpdateWrapCameras", "rva_update_wrap_cameras"),
]


def load_patterns_from_header(header_path: Path) -> dict[str, str]:
    """Parse PatternSpec definitions from src/patterns.h."""
    text = header_path.read_text(encoding="utf-8")
    specs: dict[str, str] = {}
    pattern = re.compile(
        r'PatternSpec\s+\w+\s*=\s*\{\s*"([^"]+)"\s*,\s*((?:"[^"]*"\s*)+),\s*(?:true|false)'
    )
    for match in pattern.finditer(text):
        name = match.group(1)
        sig = " ".join(re.findall(r'"([^"]*)"', match.group(2)))
        specs[name] = sig
    return specs


def compile_pattern(sig: str) -> re.Pattern[bytes]:
    parts: list[bytes] = []
    for tok in sig.split():
        if "?" in tok:
            parts.append(b".")
        else:
            parts.append(re.escape(bytes([int(tok, 16)])))
    return re.compile(b"".join(parts), re.DOTALL)


def parse_pe_x64(exe_path: Path) -> dict:
    """Parse x64 PE headers and extract .text section bytes using stdlib only."""
    data = exe_path.read_bytes()
    if len(data) < 0x40 or data[:2] != b"MZ":
        raise ValueError(f"{exe_path}: not a valid PE file (missing MZ header)")

    e_lfanew = struct.unpack_from("<I", data, 0x3C)[0]
    if e_lfanew + 24 > len(data) or data[e_lfanew : e_lfanew + 4] != b"PE\x00\x00":
        raise ValueError(f"{exe_path}: invalid PE signature")

    machine, num_sections, timestamp, _, _, opt_header_size, _ = struct.unpack_from(
        "<HHIIIHH", data, e_lfanew + 4
    )
    if machine != 0x8664:
        raise ValueError(f"{exe_path}: expected x64 PE (0x8664), got 0x{machine:04X}")

    opt_off = e_lfanew + 24
    opt_magic = struct.unpack_from("<H", data, opt_off)[0]
    if opt_magic != 0x20B:
        raise ValueError(f"{exe_path}: expected PE32+ optional header (0x20B), got 0x{opt_magic:04X}")

    image_base = struct.unpack_from("<Q", data, opt_off + 24)[0]
    size_of_image = struct.unpack_from("<I", data, opt_off + 56)[0]

    sec_off = opt_off + opt_header_size
    text_sec = None
    for i in range(num_sections):
        off = sec_off + i * 40
        raw_name = data[off : off + 8]
        name = raw_name.split(b"\x00", 1)[0].decode("ascii", errors="replace")
        vsize, vaddr, raw_size, raw_ptr = struct.unpack_from("<IIII", data, off + 8)
        if name == ".text":
            text_sec = {
                "virtual_size": vsize,
                "virtual_address": vaddr,
                "raw_size": raw_size,
                "raw_ptr": raw_ptr,
                "bytes": data[raw_ptr : raw_ptr + raw_size],
            }
            break

    if text_sec is None:
        raise ValueError(f"{exe_path}: .text section not found")

    return {
        "pe_timestamp": timestamp,
        "size_of_image": size_of_image,
        "image_base": image_base,
        "file_size": len(data),
        "sha256": hashlib.sha256(data).hexdigest(),
        "text": text_sec,
    }


def detect_version_and_label(exe_path: Path, given_version: str | None, given_label: str | None) -> tuple[str, str]:
    """Read version/label from launcher-settings.json beside hoi4.exe if not provided."""
    version = given_version
    label = given_label
    settings_path = exe_path.parent / "launcher-settings.json"
    if settings_path.exists():
        try:
            doc = json.loads(settings_path.read_text(encoding="utf-8-sig"))
            if not label and doc.get("version"):
                label = str(doc["version"]).strip()
            if not version:
                raw = str(doc.get("rawVersion") or doc.get("version") or "")
                m = re.search(r"(\d+\.\d+\.\d+(?:\.\d+)?)", raw)
                if m:
                    version = m.group(1)
        except (OSError, ValueError):
            pass

    if not version:
        version = "unknown"
    if not label:
        label = f"Hearts of Iron IV {version}"
    return version, label


def scan_executable(exe_path: Path, specs: dict[str, str]) -> tuple[dict, dict[str, int], list[str]]:
    """Parse PE and scan all required sites. Returns (pe_info, rvas, errors)."""
    pe_info = parse_pe_x64(exe_path)
    text_bytes = pe_info["text"]["bytes"]
    text_va = pe_info["text"]["virtual_address"]
    rvas: dict[str, int] = {}
    errors: list[str] = []

    for site_name, _ in SITE_ORDER:
        sig = specs.get(site_name)
        if not sig:
            errors.append(f"{site_name}: missing from src/patterns.h")
            continue
        rx = compile_pattern(sig)
        matches = [m.start() for m in rx.finditer(text_bytes)]
        if len(matches) != 1:
            errors.append(f"{site_name}: expected 1 unique match, found {len(matches)}")
            continue
        rvas[site_name] = text_va + matches[0]

    return pe_info, rvas, errors


def _parse_hex_u32(value: str | int) -> int:
    if isinstance(value, int):
        return value
    return int(str(value), 0)


def _c_escape(text: str) -> str:
    return text.replace("\\", "\\\\").replace('"', '\\"')


def render_known_builds_header(data: dict) -> str:
    """Render src/known_builds.h from ported_addresses.json."""
    builds = data.get("builds", [])
    lines = [
        "#pragma once",
        "",
        "// Generated from ported_addresses.json by tools/port.py -- do not hand-edit.",
        "// Runtime matching uses PE TimeDateStamp + SizeOfImage (never a single-hash gate),",
        "// with prologue verification and automatic .text pattern-scan fallback for unknown builds.",
        "",
        "#include <cstddef>",
        "#include <cstdint>",
        "",
        "namespace hoi4_rotator {",
        "",
        "struct KnownBuildEntry {",
        "    const char* version;",
        "    const char* label;",
        "    uint32_t pe_timestamp;",
        "    uint32_t size_of_image;",
        "    uint32_t rva_map_camera_update;",
        "    uint32_t rva_ccamera_update_matrices;",
        "    uint32_t rva_compute_pan_delta;",
        "    uint32_t rva_update_ground_frustum;",
        "    uint32_t rva_update_wrap_cameras;",
        "};",
        "",
        "inline constexpr KnownBuildEntry kKnownBuilds[] = {",
    ]

    for entry in builds:
        version = _c_escape(str(entry["version"]))
        label = _c_escape(str(entry["label"]))
        ts = _parse_hex_u32(entry["pe_timestamp"])
        soi = _parse_hex_u32(entry["size_of_image"])
        rvas = entry["rvas"]
        lines.append("    {")
        lines.append(f'        "{version}",')
        lines.append(f'        "{label}",')
        lines.append(f"        0x{ts:08X}u,")
        lines.append(f"        0x{soi:08X}u,")
        for idx, (site_name, field_name) in enumerate(SITE_ORDER):
            rva_val = _parse_hex_u32(rvas[site_name])
            comma = "," if idx + 1 < len(SITE_ORDER) else ""
            lines.append(f"        0x{rva_val:08X}u{comma}  // {site_name} ({field_name})")
        lines.append("    },")

    lines.extend(
        [
            "};",
            "",
            "inline constexpr size_t kKnownBuildCount = sizeof(kKnownBuilds) / sizeof(kKnownBuilds[0]);",
            "",
            "inline const KnownBuildEntry* FindKnownBuild(uint32_t pe_timestamp, uint32_t size_of_image) {",
            "    for (size_t i = 0; i < kKnownBuildCount; ++i) {",
            "        if (kKnownBuilds[i].pe_timestamp == pe_timestamp &&",
            "            kKnownBuilds[i].size_of_image == size_of_image) {",
            "            return &kKnownBuilds[i];",
            "        }",
            "    }",
            "    return nullptr;",
            "}",
            "",
            "}  // namespace hoi4_rotator",
            "",
        ]
    )
    return "\n".join(lines)


def load_ported_json(path: Path) -> dict:
    if not path.exists():
        return {"schema": 1, "builds": []}
    return json.loads(path.read_text(encoding="utf-8"))


def upsert_build_entry(data: dict, new_entry: dict) -> tuple[dict, str]:
    builds = list(data.get("builds", []))
    new_key = (_parse_hex_u32(new_entry["pe_timestamp"]), _parse_hex_u32(new_entry["size_of_image"]))
    action = "added"
    replaced = False
    for i, existing in enumerate(builds):
        key = (_parse_hex_u32(existing["pe_timestamp"]), _parse_hex_u32(existing["size_of_image"]))
        if key == new_key:
            builds[i] = new_entry
            action = "updated"
            replaced = True
            break
    if not replaced:
        builds.append(new_entry)
    return {"schema": data.get("schema", 1), "builds": builds}, action


def main() -> int:
    parser = argparse.ArgumentParser(
        description="Scan hoi4.exe for HOI4 Map Rotator hook sites and maintain known builds."
    )
    parser.add_argument("exe", nargs="?", help="Path to hoi4.exe")
    parser.add_argument("--version", help="Game version string (e.g. 1.20.2.1); auto-detected if omitted")
    parser.add_argument("--label", help="Human-readable game build label; auto-detected if omitted")
    parser.add_argument(
        "--write",
        action="store_true",
        help="Write/update ported_addresses.json and regenerate src/known_builds.h",
    )
    parser.add_argument(
        "--regen",
        action="store_true",
        help="Regenerate src/known_builds.h from ported_addresses.json without scanning an exe",
    )
    parser.add_argument(
        "--check",
        action="store_true",
        help="Check that src/known_builds.h is in sync with ported_addresses.json",
    )
    args = parser.parse_args()

    if args.regen:
        data = load_ported_json(PORTED_JSON)
        header = render_known_builds_header(data)
        KNOWN_BUILDS_H.write_text(header, encoding="utf-8", newline="\n")
        print(f"Regenerated {KNOWN_BUILDS_H} ({len(data.get('builds', []))} build(s)).")
        return 0

    if args.check:
        data = load_ported_json(PORTED_JSON)
        expected = render_known_builds_header(data)
        if not KNOWN_BUILDS_H.exists():
            print(f"[FAIL] {KNOWN_BUILDS_H} does not exist. Run: python tools/port.py --regen", file=sys.stderr)
            return 1
        actual = KNOWN_BUILDS_H.read_text(encoding="utf-8").replace("\r\n", "\n")
        if actual != expected:
            print(
                f"[FAIL] {KNOWN_BUILDS_H} is out of sync with {PORTED_JSON}. "
                f"Run: python tools/port.py --regen",
                file=sys.stderr,
            )
            return 1
        print(f"[OK] {KNOWN_BUILDS_H} is in sync with {PORTED_JSON} ({len(data.get('builds', []))} build(s)).")
        return 0

    if not args.exe:
        parser.error("Provide a path to hoi4.exe, or pass --regen / --check.")

    exe_path = Path(args.exe)
    if not exe_path.is_file():
        print(f"[FAIL] Executable not found: {exe_path}", file=sys.stderr)
        return 1

    specs = load_patterns_from_header(PATTERNS_H)
    try:
        pe_info, rvas, errors = scan_executable(exe_path, specs)
    except ValueError as exc:
        print(f"[FAIL] {exc}", file=sys.stderr)
        return 1

    version, label = detect_version_and_label(exe_path, args.version, args.label)

    print(f"Executable:    {exe_path}")
    print(f"Version:       {version}")
    print(f"Label:         {label}")
    print(f"TimeDateStamp: 0x{pe_info['pe_timestamp']:08X}")
    print(f"SizeOfImage:   0x{pe_info['size_of_image']:08X}")
    print(f"ImageBase:     0x{pe_info['image_base']:016X}")
    print(f"SHA-256:       {pe_info['sha256']}")
    print("")

    text_bytes = pe_info["text"]["bytes"]
    text_va = pe_info["text"]["virtual_address"]
    for site_name, _ in SITE_ORDER:
        if site_name in rvas:
            rva = rvas[site_name]
            va = pe_info["image_base"] + rva
            off = rva - text_va
            prologue = " ".join(f"{b:02X}" for b in text_bytes[off : off + 8])
            print(f"  [OK]   {site_name:<34s} RVA=0x{rva:08X}  VA=0x{va:X}  bytes={prologue}")
        else:
            print(f"  [FAIL] {site_name:<34s} NOT RESOLVED UNIQUELY")

    if errors:
        print("\nErrors:", file=sys.stderr)
        for err in errors:
            print(f"  - {err}", file=sys.stderr)
        return 1

    print("\nAll 5 hook sites resolved uniquely.")

    if args.write:
        entry = {
            "version": version,
            "label": label,
            "pe_timestamp": f"0x{pe_info['pe_timestamp']:08X}",
            "size_of_image": f"0x{pe_info['size_of_image']:08X}",
            "rvas": {name: f"0x{rvas[name]:08X}" for name, _ in SITE_ORDER},
        }
        data = load_ported_json(PORTED_JSON)
        updated, action = upsert_build_entry(data, entry)
        PORTED_JSON.write_text(json.dumps(updated, indent=2) + "\n", encoding="utf-8", newline="\n")
        header = render_known_builds_header(updated)
        KNOWN_BUILDS_H.write_text(header, encoding="utf-8", newline="\n")
        print(f"Entry {action} in {PORTED_JSON} and regenerated {KNOWN_BUILDS_H}.")

    return 0


if __name__ == "__main__":
    sys.exit(main())
