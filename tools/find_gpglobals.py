#!/usr/bin/env python3
import pefile
import re

client_path = r"C:\Program Files (x86)\Steam\steamapps\common\Team Fortress 2\tf\bin\x64\client.dll"
pe = pefile.PE(client_path, fast_load=True)
text_section = [s for s in pe.sections if s.Name.startswith(b'.text')][0]
text_data = text_section.get_data()
vaddr = text_section.VirtualAddress

# In CHLClient::Init:
# pGlobals is passed in r8 (3rd arg in x64 Windows: rcx, rdx, r8, r9)
# mov [rip+disp], r8 or mov cs:gpGlobals, r8 (4C 89 05 ? ? ? ?)
# Let's search for strings in CHLClient::Init:
# e.g. "VClient017" or export "CreateInterface"
# Or search where CHLClient::Init is:
# In CHLClient vtable, Init is index 0 or 1.
# Also let's search for string "CHLClient::Init" or similar if present.

# Alternatively, search for instructions accessing curtime:
# movss xmm0, dword ptr [rax+0Ch]
# or mov rax, [rip+gpGlobals] ; movss xmm0, dword ptr [rax+0Ch]
# 48 8B 05 ? ? ? ? F3 0F 10 40 0C
pat1 = re.compile(b'\x48\x8B\x05....\xF3\x0F\x10\x40\x0C', re.DOTALL)
matches1 = list(pat1.finditer(text_data))
print(f"Pattern 'mov rax, [rip+disp]; movss xmm0, [rax+0Ch]': {len(matches1)} matches")
for m in matches1:
    off = m.start()
    disp = int.from_bytes(text_data[off+3:off+7], 'little', signed=True)
    target = vaddr + off + 7 + disp
    print(f"  Match at 0x{off:X} (RVA 0x{vaddr+off:X}), gpGlobals ptr RVA: 0x{target:X}")

# Also pattern with other registers:
# 48 8B 0D ? ? ? ? F3 0F 10 41 0C (rcx)
pat2 = re.compile(b'\x48\x8B\x0D....\xF3\x0F\x10\x41\x0C', re.DOTALL)
matches2 = list(pat2.finditer(text_data))
print(f"Pattern with rcx: {len(matches2)} matches")
for m in matches2:
    off = m.start()
    disp = int.from_bytes(text_data[off+3:off+7], 'little', signed=True)
    target = vaddr + off + 7 + disp
    print(f"  Match at 0x{off:X} (RVA 0x{vaddr+off:X}), gpGlobals ptr RVA: 0x{target:X}")

# 48 8B 05 ? ? ? ? F3 0F 10 ? 0C (any reg)
# 48 8B (05|0D|15|1D)
pat3 = re.compile(b'(\x48\x8B[\x05\x0D\x15\x1D\x35\x3D]....)\xF3[\x0F\x44]\x10[\x40-\x7F]\x0C', re.DOTALL)
matches3 = list(pat3.finditer(text_data))
print(f"Pattern any reg: {len(matches3)} matches")
targets = {}
for m in matches3:
    off = m.start()
    disp = int.from_bytes(text_data[off+3:off+7], 'little', signed=True)
    target = vaddr + off + 7 + disp
    targets[target] = targets.get(target, 0) + 1
for t, count in sorted(targets.items(), key=lambda x: -x[1])[:5]:
    print(f"  gpGlobals ptr target RVA: 0x{t:X} (referenced {count} times)")
