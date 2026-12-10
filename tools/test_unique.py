#!/usr/bin/env python3
import pefile
import re

client_path = r"C:\Program Files (x86)\Steam\steamapps\common\Team Fortress 2\tf\bin\x64\client.dll"
pe = pefile.PE(client_path, fast_load=True)
s = [s for s in pe.sections if s.Name.startswith(b'.text')][0]
data = s.get_data()
vaddr = s.VirtualAddress
target_rva = 0xFD8B50

# Let's find clean unique instructions pointing to 0xFD8B50
for i in range(len(data) - 30):
    disp = int.from_bytes(data[i+3:i+7], 'little', signed=True)
    if vaddr + i + 7 + disp == target_rva:
        prefix = data[i:i+3]
        if prefix == b'\x48\x8B\x05': # mov rax, [rip+disp]
            # test window of 16-24 bytes
            for length in [16, 20, 24]:
                sample = data[i:i+length]
                # regex: 3 bytes prefix + 4 wildcard bytes + rest exact
                regex = re.escape(sample[:3]) + b'....' + re.escape(sample[7:])
                matches = list(re.finditer(regex, data, re.DOTALL))
                if len(matches) == 1:
                    print(f"Unique match at text 0x{i:X} (RVA 0x{vaddr+i:X}), length={length}")
                    c_sig = "".join(f"\\x{b:02X}" for b in sample[:3]) + "\\x00\\x00\\x00\\x00" + "".join(f"\\x{b:02X}" for b in sample[7:])
                    print(f"C sig: SIG(\"{c_sig}\")")
                    exit(0)
