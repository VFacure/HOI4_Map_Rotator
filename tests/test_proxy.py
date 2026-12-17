"""Offline PE export and live forwarding verification for build/version.dll."""

import ctypes
import struct
import sys
from pathlib import Path


def parse_pe_exports(dll_path: Path):
    data = dll_path.read_bytes()
    if data[:2] != b"MZ":
        raise RuntimeError(f"{dll_path}: missing MZ header")
    pe_off = struct.unpack_from("<I", data, 0x3C)[0]
    if data[pe_off : pe_off + 4] != b"PE\x00\x00":
        raise RuntimeError(f"{dll_path}: missing PE signature")
    machine, nsec = struct.unpack_from("<HH", data, pe_off + 4)
    if machine != 0x8664:
        raise RuntimeError(f"{dll_path}: expected x64 (0x8664), got 0x{machine:x}")
    opt_sz = struct.unpack_from("<H", data, pe_off + 20)[0]
    opt_off = pe_off + 24
    magic = struct.unpack_from("<H", data, opt_off)[0]
    if magic != 0x20B:
        raise RuntimeError(f"{dll_path}: expected PE32+ (0x20b), got 0x{magic:x}")

    dd_off = opt_off + 112
    exp_rva, exp_sz = struct.unpack_from("<II", data, dd_off)
    if exp_rva == 0 or exp_sz == 0:
        raise RuntimeError(f"{dll_path}: no export directory")

    secs = [
        struct.unpack_from("<8sIIII", data, opt_off + opt_sz + i * 40)
        for i in range(nsec)
    ]

    def rva_to_off(rva: int) -> int:
        for _, vsz, va, rsz, rptr in secs:
            if va <= rva < va + max(vsz, rsz):
                return rptr + (rva - va)
        raise RuntimeError(f"{dll_path}: unmapped RVA 0x{rva:x}")

    eo = rva_to_off(exp_rva)
    _, _, _, _, _, base, nfunc, nname, afunc, aname, aord = struct.unpack_from(
        "<IIHHIIIIIII", data, eo
    )
    func_rvas = struct.unpack_from(f"<{nfunc}I", data, rva_to_off(afunc))
    name_rvas = struct.unpack_from(f"<{nname}I", data, rva_to_off(aname))
    ords = struct.unpack_from(f"<{nname}H", data, rva_to_off(aord))

    exports = {}
    for nr, ord_idx in zip(name_rvas, ords):
        no = rva_to_off(nr)
        name = data[no : data.index(b"\x00", no)].decode("ascii")
        frva = func_rvas[ord_idx]
        forwarder = None
        if exp_rva <= frva < exp_rva + exp_sz:
            fo = rva_to_off(frva)
            forwarder = data[fo : data.index(b"\x00", fo)].decode("ascii")
        exports[base + ord_idx] = (name, forwarder)
    return exports


def main() -> int:
    if len(sys.argv) < 2:
        print("Usage: test_proxy.py <path-to-built-version.dll>", file=sys.stderr)
        return 2

    built_dll = Path(sys.argv[1]).resolve()
    sys_dll = Path(r"C:\Windows\System32\version.dll")
    if not built_dll.is_file():
        print(f"FAIL: built DLL not found: {built_dll}", file=sys.stderr)
        return 1

    sys_exports = parse_pe_exports(sys_dll)
    built_exports = parse_pe_exports(built_dll)

    if len(built_exports) != len(sys_exports):
        print(
            f"FAIL: export count mismatch: built={len(built_exports)} vs system={len(sys_exports)}",
            file=sys.stderr,
        )
        return 1

    for ordinal, (sys_name, _) in sorted(sys_exports.items()):
        if ordinal not in built_exports:
            print(f"FAIL: missing ordinal @{ordinal} ({sys_name})", file=sys.stderr)
            return 1
        b_name, b_fwd = built_exports[ordinal]
        if b_name != sys_name:
            print(
                f"FAIL: ordinal @{ordinal} name mismatch: built={b_name} vs system={sys_name}",
                file=sys.stderr,
            )
            return 1
        expected_fwd = f"C:\\Windows\\System32\\version.{sys_name}"
        if b_fwd != expected_fwd:
            print(
                f"FAIL: ordinal @{ordinal} ({b_name}) forwarder={b_fwd!r}, expected {expected_fwd!r}",
                file=sys.stderr,
            )
            return 1

    # Load the built proxy DLL in this non-hoi4 process and verify live forwarding.
    mod = ctypes.WinDLL(str(built_dll))
    get_size = mod.GetFileVersionInfoSizeW
    get_size.argtypes = [ctypes.c_wchar_p, ctypes.POINTER(ctypes.c_uint32)]
    get_size.restype = ctypes.c_uint32
    dummy = ctypes.c_uint32(0)
    size = get_size(r"C:\Windows\System32\kernel32.dll", ctypes.byref(dummy))
    if size == 0:
        print("FAIL: forwarded GetFileVersionInfoSizeW returned 0 for kernel32.dll", file=sys.stderr)
        return 1

    print(
        f"test_proxy: PASS ({len(built_exports)} exports verified, forwarded GetFileVersionInfoSizeW={size} bytes)"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
