# Simple TF2 Signature Extractor
# Usage: 
# 1. Find function manually in IDA
# 2. Note the address
# 3. Run: extract_sig(0xADDRESS)

import idc
import ida_bytes

def extract_sig(ea, length=32):
    """Extract signature from address with automatic wildcarding"""
    sig = ""
    i = 0
    while i < length:
        byte = ida_bytes.get_byte(ea + i)
        
        # Check for common x64 RIP-relative addressing patterns
        if i > 0:
            prev_byte = ida_bytes.get_byte(ea + i - 1)
            
            # Pattern: 48 8B 0D/05/15/1D/25/2D/35/3D [4 byte offset]
            # These are mov reg, [rip+offset] instructions
            if prev_byte in [0x05, 0x0D, 0x15, 0x1D, 0x25, 0x2D, 0x35, 0x3D]:
                sig += "\\x00\\x00\\x00\\x00"
                i += 4
                continue
            
            # Pattern: E8/E9 [4 byte offset] (call/jmp relative)
            if prev_byte in [0xE8, 0xE9] and i == 1:
                sig += "\\x00\\x00\\x00\\x00"
                i += 4
                continue
        
        sig += f"\\x{byte:02X}"
        i += 1
    
    return sig

def find_by_string(search_str):
    """Find function containing a string"""
    print(f"\nSearching for string: '{search_str}'")
    
    # Search for string
    ea = idc.find_text(idc.get_inf_attr(idc.INF_MIN_EA), idc.SEARCH_DOWN, 0, 0, search_str)
    
    if ea == idc.BADADDR:
        print("  String not found!")
        return None
    
    print(f"  String found at: {hex(ea)}")
    
    # Find xrefs
    xref = idc.get_first_dref_to(ea)
    if xref == idc.BADADDR:
        xref = idc.get_first_cref_to(ea)
    
    if xref == idc.BADADDR:
        print("  No xrefs found!")
        return None
    
    print(f"  Xref at: {hex(xref)}")
    
    # Get function start
    func_start = idc.get_func_attr(xref, idc.FUNCATTR_START)
    if func_start == idc.BADADDR:
        print("  Couldn't find function!")
        return None
    
    print(f"  Function starts at: {hex(func_start)}")
    sig = extract_sig(func_start, 32)
    print(f"  Signature: SIG(\"{sig}\")")
    
    return func_start

# Quick test
print("=== TF2 Simple Signature Extractor ===\n")
print("Usage examples:")
print("  extract_sig(0x140001000)  - Extract sig from address")
print("  find_by_string('text')    - Find function by string\n")

# Try to find some common signatures
test_strings = [
    "Pitch: %6.1f   Yaw: %6.1f",
    "CHudUpgradePanel",
    "sapper_sentry1_fx",
]

print("Attempting to find some signatures automatically...\n")
for s in test_strings:
    try:
        find_by_string(s)
    except Exception as e:
        print(f"  Error: {e}")

print("\n=== Ready for manual extraction ===")
print("Example: extract_sig(here())  - Extract sig from current cursor position")
