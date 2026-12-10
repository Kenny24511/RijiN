# TF2 64-bit Signature Finder
# Load this script in IDA Pro after loading client.dll or engine.dll

import idc
import idaapi
import idautils
import ida_bytes
import ida_search

def bytes_to_sig(ea, length=32):
    """Convert bytes at address to signature string with wildcards for addresses"""
    sig = ""
    for i in range(length):
        byte = ida_bytes.get_byte(ea + i)
        
        # Check if this looks like part of an address (heuristic)
        # In x64, addresses often appear in specific instruction patterns
        if i > 0:
            prev_byte = ida_bytes.get_byte(ea + i - 1)
            # Common x64 patterns: 48 8B 05/0D/15/1D/25/2D/35/3D (mov reg, [rip+offset])
            if prev_byte in [0x05, 0x0D, 0x15, 0x1D, 0x25, 0x2D, 0x35, 0x3D]:
                # Next 4 bytes are likely an offset, wildcard them
                if i <= length - 4:
                    sig += "\\x00\\x00\\x00\\x00"
                    continue
        
        sig += f"\\x{byte:02X}"
    
    return sig

def find_string_xref(string_text):
    """Find where a string is referenced"""
    ea = ida_search.find_text(0, 0, 0, string_text, ida_search.SEARCH_DOWN)
    if ea == idaapi.BADADDR:
        return None
    
    # Find xrefs to this string
    xrefs = list(idautils.XrefsTo(ea))
    if xrefs:
        return xrefs[0].frm
    return None

# Example: Find globaldata signature
print("=== TF2 Signature Finder ===\n")

# List of strings to search for and their corresponding signature names
signatures_to_find = [
    ("Pitch: %6.1f   Yaw: %6.1f %38s", "input"),
    ("CHudUpgradePanel", "ctfplayer_createmove_area"),
    ("sapper_sentry1_fx", "ctfplayershared_addcond_area"),
    ("damage_prevented", "ctfplayershared_removecond"),
    ("sprites/physbeam.vmt", "view_render_beams_interface_area"),
    ("use_action_slot_item_server", "keyvalues_init_area"),
    ("achievementID", "keyvalues_setint_area"),
]

print("Searching for signatures based on strings...\n")

for string_text, sig_name in signatures_to_find:
    print(f"Looking for: {sig_name}")
    print(f"  String: '{string_text}'")
    
    xref_ea = find_string_xref(string_text)
    if xref_ea:
        func_ea = idaapi.get_func(xref_ea)
        if func_ea:
            func_start = func_ea.start_ea
            sig = bytes_to_sig(func_start, 32)
            print(f"  Found at: {hex(func_start)}")
            print(f"  Signature: SIG(\"{sig}\")")
        else:
            print(f"  Found xref at {hex(xref_ea)} but couldn't find function")
    else:
        print(f"  String not found!")
    print()

print("\n=== Manual signature extraction ===")
print("To manually extract a signature:")
print("1. Find the function you want")
print("2. Note its address")
print("3. Run: bytes_to_sig(0xADDRESS, 32)")
print("\nExample: bytes_to_sig(0x140001000, 32)")
