import re
import sys
import pefile
from capstone import Cs, CS_ARCH_X86, CS_MODE_64

EXE_PATH = sys.argv[1] if len(sys.argv) > 1 else r"D:\SteamLibrary\steamapps\common\Hearts of Iron IV\hoi4.exe"
PATTERNS_H = r"C:\Users\Vinicius Facure\Desktop\Projects\HOI4_Map_Rotator\src\patterns.h"

with open(PATTERNS_H, "r", encoding="utf-8") as f:
    src = f.read()

# Extract PatternSpec definitions from src/patterns.h
specs = []
for m in re.finditer(r'PatternSpec\s+(\w+)\s*=\s*\{\s*"([^"]+)"\s*,\s*((?:"[^"]*"\s*)+),\s*(true|false)', src):
    var, name, sig_block, req = m.groups()
    sig = " ".join(re.findall(r'"([^"]*)"', sig_block))
    specs.append((name, sig, req == "true"))

pe = pefile.PE(EXE_PATH, fast_load=True)
image_base = pe.OPTIONAL_HEADER.ImageBase
text_sec = next(s for s in pe.sections if s.Name.startswith(b".text"))

with open(EXE_PATH, "rb") as f:
    f.seek(text_sec.PointerToRawData)
    text_bytes = f.read(text_sec.SizeOfRawData)

md = Cs(CS_ARCH_X86, CS_MODE_64)

def compile_sig(sig):
    parts = []
    for tok in sig.split():
        if "?" in tok:
            parts.append(b".")
        else:
            parts.append(re.escape(bytes([int(tok, 16)])))
    return re.compile(b"".join(parts), re.DOTALL)

all_ok = True
print(f"Verifying {len(specs)} patterns from src/patterns.h against {EXE_PATH}")
for name, sig, req in specs:
    rx = compile_sig(sig)
    matches = [m.start() for m in rx.finditer(text_bytes)]
    if len(matches) != 1:
        print(f"[FAIL] {name}: {len(matches)} matches (expected 1)")
        all_ok = False
        continue
    off = matches[0]
    rva = text_sec.VirtualAddress + off
    va = image_base + rva
    print(f"\n[OK] {name}: 1 unique match at RVA=0x{rva:08X} (VA=0x{va:X})")
    for i, ins in enumerate(md.disasm(text_bytes[off:off + 64], va)):
        if i >= 6:
            break
        hx = " ".join(f"{b:02X}" for b in ins.bytes)
        print(f"     0x{ins.address:X}: {hx:26s} {ins.mnemonic:8s} {ins.op_str}")

sys.exit(0 if all_ok else 1)
