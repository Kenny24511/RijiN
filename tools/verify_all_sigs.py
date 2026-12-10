#!/usr/bin/env python3
import os
import sys
import re
import pefile

TF2_PATH = r"C:\Program Files (x86)\Steam\steamapps\common\Team Fortress 2"
MODULE_PATHS = {
    "client.dll": os.path.join(TF2_PATH, "tf", "bin", "x64", "client.dll"),
    "engine.dll": os.path.join(TF2_PATH, "bin", "x64", "engine.dll"),
    "materialsystem.dll": os.path.join(TF2_PATH, "bin", "x64", "materialsystem.dll"),
    "studiorender.dll": os.path.join(TF2_PATH, "bin", "x64", "studiorender.dll"),
    "vstdlib.dll": os.path.join(TF2_PATH, "bin", "x64", "vstdlib.dll"),
    "vgui2.dll": os.path.join(TF2_PATH, "bin", "x64", "vgui2.dll"),
    "serverbrowser.dll": os.path.join(TF2_PATH, "bin", "x64", "ServerBrowser.dll"),
}

loaded_modules = {}

def get_module_data(mod_name):
    mod_key = mod_name.lower()
    if mod_key in loaded_modules:
        return loaded_modules[mod_key]
    
    path = MODULE_PATHS.get(mod_key)
    if not path or not os.path.exists(path):
        return None
    
    pe = pefile.PE(path, fast_load=True)
    text_data = None
    for section in pe.sections:
        name = section.Name.decode('utf-8', errors='ignore').strip('\x00')
        if name == ".text":
            text_data = section.get_data()
            break
    
    if text_data is None:
        with open(path, "rb") as f:
            text_data = f.read()
            
    loaded_modules[mod_key] = text_data
    return text_data

def c_sig_to_regex(sig_str):
    # Convert \x48, \x00, \x?, etc. into regex bytes
    # Tokenize
    tokens = []
    i = 0
    while i < len(sig_str):
        if sig_str[i:i+2] == '\\x':
            # Check if followed by ?
            if i+2 < len(sig_str) and sig_str[i+2] == '?':
                tokens.append(b'.')
                i += 3
            else:
                hex_str = sig_str[i+2:i+4]
                try:
                    val = int(hex_str, 16)
                    if val == 0:
                        tokens.append(b'.')
                    else:
                        tokens.append(re.escape(bytes([val])))
                    i += 4
                except ValueError:
                    tokens.append(b'.')
                    i += 3
        else:
            val = ord(sig_str[i])
            if val == 0:
                tokens.append(b'.')
            else:
                tokens.append(re.escape(bytes([val])))
            i += 1
    return b"".join(tokens)

def parse_header_entries():
    h_path = r"src\loader\loader_stub\load_procedures\c_procedure_tf2_win64.h"
    with open(h_path, "r", encoding="utf-8", errors="ignore") as f:
        content = f.read()
        
    entries = []
    current_module = "client.dll"
    
    for line in content.splitlines():
        line_clean = line.strip()
        mod_m = re.search(r'set_module\(HASH\("([^"]+)"\)\)', line)
        if mod_m:
            current_module = mod_m.group(1).lower()
            
        sig_m = re.search(r'add_signature\(HASH\("([^"]+)"\),\s*SIG\("([^"]+)"\)(?:,\s*(true|false))?\)', line)
        if sig_m:
            name = sig_m.group(1)
            sig = sig_m.group(2)
            disp = sig_m.group(3) == "true"
            entries.append(("signature", current_module, name, sig, disp, line))
            continue
            
        hook_m = re.search(r'add_hook\(HASH\("([^"]+)"\),\s*SIG\("([^"]+)"\)(?:,\s*(true|false))?\)', line)
        if hook_m:
            name = hook_m.group(1)
            sig = hook_m.group(2)
            disp = hook_m.group(3) == "true"
            entries.append(("hook", current_module, name, sig, disp, line))
            continue
            
    return entries

def main():
    entries = parse_header_entries()
    print(f"Loaded {len(entries)} entries from c_procedure_tf2_win64.h\n")
    
    passed = 0
    failed = []
    ambiguous = []
    
    for kind, mod, name, sig, disp, line in entries:
        data = get_module_data(mod)
        if data is None:
            print(f"[-] {mod} not found for {name}")
            failed.append((name, mod, "Module not loaded", sig))
            continue
            
        regex_pat = c_sig_to_regex(sig)
        compiled = re.compile(regex_pat, re.DOTALL)
        matches = [m.start() for m in compiled.finditer(data)]
        
        if len(matches) == 1:
            passed += 1
            print(f"[+] {name} ({mod}): 1 match at 0x{matches[0]:X}")
        elif len(matches) == 0:
            print(f"[-] {name} ({mod}): 0 matches! (sig len={len(regex_pat)})")
            failed.append((name, mod, "0 matches", sig))
        else:
            print(f"[?] {name} ({mod}): {len(matches)} matches! (ambiguous)")
            ambiguous.append((name, mod, f"{len(matches)} matches", sig))
            
    print(f"\n==========================================")
    print(f"SUMMARY:")
    print(f"  Passed: {passed}")
    print(f"  Failed: {len(failed)}")
    print(f"  Ambiguous: {len(ambiguous)}")
    print(f"==========================================")
    
    if failed:
        print("\nFAILED SIGNATURES:")
        for name, mod, reason, sig in failed:
            print(f"  [{mod}] {name}: {reason}")
            
    if ambiguous:
        print("\nAMBIGUOUS SIGNATURES:")
        for name, mod, reason, sig in ambiguous:
            print(f"  [{mod}] {name}: {reason}")

if __name__ == "__main__":
    main()
