#!/usr/bin/env python3
import pefile
import re

client_path = r"C:\Program Files (x86)\Steam\steamapps\common\Team Fortress 2\tf\bin\x64\client.dll"
pe = pefile.PE(client_path, fast_load=True)
text_section = [s for s in pe.sections if s.Name.startswith(b'.text')][0]
text_data = text_section.get_data()
vaddr = text_section.VirtualAddress

# In c_procedure_tf2_win64.h:
# find_signature(..., true) expects an instruction where [rip+disp] gives the target address.
# Let's find an instruction referencing RVA 0xFD8B50 with unique surrounding bytes!
target_rva = 0xFD8B50

# Pattern: 48 8B 05 ? ? ? ? (mov rax, [rip+disp])
# or 48 8B 0D ? ? ? ? (mov rcx, [rip+disp])
# Let's check all occurrences of rip-relative instructions pointing to target_rva:
candidates = []
for i in range(len(text_data) - 7):
    # check if instruction has disp32 pointing to target_rva
    # instructions typically: opcode ... disp32 at end
    # for 7-byte instruction: i+3 to i+7 is disp32
    # instr_len = 7
    disp = int.from_bytes(text_data[i+3:i+7], 'little', signed=True)
    if vaddr + i + 7 + disp == target_rva:
        opcode_prefix = text_data[i:i+3]
        if opcode_prefix in [b'\x48\x8B\x05', b'\x48\x8B\x0D', b'\x48\x8B\x15', b'\x48\x8D\x05', b'\x48\x8D\x0D']:
            candidates.append((i, text_data[i:i+7], opcode_prefix))

print(f"Found {len(candidates)} candidate instructions pointing to 0xFD8B50")

# For each candidate, let's see if 16-32 bytes around it form a unique signature
for off, ins, prefix in candidates[:15]:
    # take e.g. 20-30 bytes starting at off
    sig_len = 24
    if off + sig_len <= len(text_data):
        sample = text_data[off:off+sig_len]
        # wildcard the displacement [3:7]
        pat_bytes = sample[:3] + b'....' + re.escape(sample[7:])
        pat = re.compile(pat_bytes, re.DOTALL)
        matches = list(pat.finditer(text_data))
        if len(matches) == 1:
            print(f"Unique signature found at offset 0x{off:X} (RVA 0x{vaddr+off:X})!")
            hex_str = " ".join(f"{b:02X}" for b in sample[:3]) + " ? ? ? ? " + " ".join(f"{b:02X}" for b in sample[7:])
            c_str = "".join(f"\\x{b:02X}" for b in sample[:3]) + "\\x00\\x00\\x00\\x00" + "".join(f"\\x{b:02X}" for b in sample[7:])
            print(f"  IDA: {hex_str}")
            print(f"  C:   SIG(\"{c_str}\")")
            break
