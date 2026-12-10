#!/usr/bin/env python3
"""
Extract all TF2 signatures from Amalgam project
"""

import re
import os
from pathlib import Path

def extract_amalgam_signatures(amalgam_root):
    """Extract all MAKE_SIGNATURE definitions from Amalgam"""
    signatures = {}
    
    # Pattern: MAKE_SIGNATURE(name, "dll", "signature", offset);
    pattern = r'MAKE_SIGNATURE\(([^,]+),\s*"([^"]+)",\s*"([^"]+)",\s*0x([0-9A-Fa-f]+)\);'
    
    # Search in all .cpp and .h files
    for root, dirs, files in os.walk(amalgam_root):
        for file in files:
            if file.endswith(('.cpp', '.h')):
                filepath = os.path.join(root, file)
                try:
                    with open(filepath, 'r', encoding='utf-8', errors='ignore') as f:
                        content = f.read()
                        matches = re.findall(pattern, content)
                        for match in matches:
                            name, dll, sig, offset = match
                            name = name.strip()
                            # Only keep client.dll and engine.dll signatures
                            if dll in ['client.dll', 'engine.dll']:
                                signatures[name] = {
                                    'dll': dll,
                                    'signature': sig,
                                    'offset': offset,
                                    'file': filepath
                                }
                except Exception as e:
                    print(f"Error reading {filepath}: {e}")
    
    return signatures

def main():
    amalgam_root = "Amalgam-master/Amalgam/src"
    
    print("[*] Extracting signatures from Amalgam...")
    sigs = extract_amalgam_signatures(amalgam_root)
    
    print(f"\n[+] Found {len(sigs)} signatures\n")
    
    # Print signatures grouped by DLL
    client_sigs = {k: v for k, v in sigs.items() if v['dll'] == 'client.dll'}
    engine_sigs = {k: v for k, v in sigs.items() if v['dll'] == 'engine.dll'}
    
    print(f"=== CLIENT.DLL ({len(client_sigs)} signatures) ===")
    for name in sorted(client_sigs.keys()):
        sig = client_sigs[name]
        print(f"{name}")
        print(f"  Sig: {sig['signature']}")
        print(f"  Offset: 0x{sig['offset']}")
        print()
    
    print(f"\n=== ENGINE.DLL ({len(engine_sigs)} signatures) ===")
    for name in sorted(engine_sigs.keys()):
        sig = engine_sigs[name]
        print(f"{name}")
        print(f"  Sig: {sig['signature']}")
        print(f"  Offset: 0x{sig['offset']}")
        print()

if __name__ == "__main__":
    main()
