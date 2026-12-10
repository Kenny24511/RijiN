#!/usr/bin/env python3
"""
Script to update TF2 signatures in Rijin from Amalgam signatures
"""

import re

# Amalgam signatures extracted from Signatures.cpp
amalgam_sigs = {
    "input": r'SIG("\x48\x8B\x0D\x00\x00\x00\x00\x48\x8D\x15\x00\x00\x00\x00\x48\x8B\x01\xFF\x50\x00\x0F\x2E\xC6\x74\x00\x48\x8B\x05\x00\x00\x00\x00\xF3\x44\x0F\x58\x58")',
    "ctfplayershared_addcond": r'SIG("\x48\x8B\xC4\x55\x53\x48\x8D\x68\x00\x48\x81\xEC\x00\x00\x00\x00\xFF\xCA")',
    "ctfplayershared_removecond": r'SIG("\x40\x56\x57\x41\x56\x48\x83\xEC\x00\x45\x0F\xB6\xF0")',
    "view_render_beams_interface": r'SIG("\x48\x8B\x0D\x00\x00\x00\x00\xF3\x0F\x11\x45\x00\xF3\x0F\x10\x43")',
    "keyvalues_init": r'SIG("\x40\x53\x48\x83\xEC\x00\x48\x8B\xD9\xFF\x15\x00\x00\x00\x00\x8B\xD3")',
    "keyvalues_setint": r'SIG("\x40\x53\x48\x83\xEC\x00\x41\x8B\xD8\x41\xB0")',
    "gamerules_addr": r'SIG("\x48\x8B\x0D\x00\x00\x00\x00\x48\x85\xC9\x74\x00\xE8\x00\x00\x00\x00\x84\xC0\x74\x00\x48\x8D\x15\x00\x00\x00\x00\x49\x8B\xCC")',
}

def update_signature_in_file(filepath, sig_name, new_sig, is_rip_relative):
    """Update a single signature in the file"""
    with open(filepath, 'r', encoding='utf-8') as f:
        content = f.read()
    
    # Pattern to match add_signature lines
    # Example: add_signature(HASH("input"), SIG("..."), true);
    pattern = rf'add_signature\(HASH\("{re.escape(sig_name)}"\),\s*SIG\([^)]+\),\s*(true|false)\);'
    
    replacement = f'add_signature(HASH("{sig_name}"), {new_sig}, {str(is_rip_relative).lower()});'
    
    new_content = re.sub(pattern, replacement, content)
    
    if new_content != content:
        with open(filepath, 'w', encoding='utf-8') as f:
            f.write(new_content)
        return True
    return False

def main():
    filepath = "src/loader/loader_stub/load_procedures/c_procedure_tf2_win64.h"
    
    # Signatures that use RIP-relative addressing (true parameter)
    rip_relative_sigs = {
        "input", "view_render_beams_interface", "gamerules_addr"
    }
    
    updated_count = 0
    for sig_name, sig_value in amalgam_sigs.items():
        is_rip = sig_name in rip_relative_sigs
        if update_signature_in_file(filepath, sig_name, sig_value, is_rip):
            print(f"[+] Updated: {sig_name}")
            updated_count += 1
        else:
            print(f"[-] Failed to update: {sig_name}")
    
    print(f"\n[*] Updated {updated_count}/{len(amalgam_sigs)} signatures")

if __name__ == "__main__":
    main()
