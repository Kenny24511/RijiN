#!/usr/bin/env python3
"""
Update Rijin TF2 signatures with Amalgam signatures
"""

import re

# Mapping of Rijin signature names to Amalgam signatures
# Format: "rijin_name": ("amalgam_sig", is_rip_relative)
SIGNATURE_MAP = {
    # Critical signatures
    "gamerules_addr": ("48 8B 0D ? ? ? ? 48 85 C9 74 ? E8 ? ? ? ? 84 C0 74 ? 48 8D 15 ? ? ? ? 49 8B CC", True),
    
    # CreateMove return addresses
    "ctfplayer_createmove_retaddr1": ("84 C0 75 ? BA ? ? ? ? 48 8D 8E ? ? ? ? E8 ? ? ? ? 84 C0 75 ? 45 32 FF", False),
    "ctfplayer_createmove_retaddr2": ("84 C0 74 ? 4C 8B C3", False),
    "ctfplayer_createmove_retaddr3": ("84 C0 75 ? BA ? ? ? ? 48 8D 8E ? ? ? ? E8 ? ? ? ? 84 C0 75 ? 45 32 FF", False),
    
    # Input/Control
    "input": ("48 8B 0D ? ? ? ? 48 8D 15 ? ? ? ? 48 8B 01 FF 50 ? 0F 2E C6 74 ? 48 8B 05 ? ? ? ? F3 44 0F 58 58", True),
    
    # ShouldDraw return addresses
    "ctfplayer_shoulddraw_retaddr1": ("84 C0 74 ? 32 C0 48 8B 74 24", False),
    "ctfwearable_shoulddraw_retaddr1": ("84 C0 0F 85 ? ? ? ? 41 BF", False),
    
    # Input
    "ctfinput_applymouse_retaddr1": ("84 C0 74 ? F3 0F 10 9B", False),
    
    # Damage feedback (refined to be unique)
    "displaydmgfeedback_retaddr1": ("84 C0 0F 84 ? ? ? ? 48 8B 06 48 8B CE FF 90 ? ? ? ? 49 8B 16 49 8B CE 8B D8 FF 92 ? ? ? ? 3B C3 74", False),
    "displaydmgfeedback_retaddr4": ("F3 0F 10 0B F3 0F 10 53 ? F3 0F 10 43 ? F3 0F 10 18", False),
    
    # Fire event
    "ctfplayer_fireevent_retaddr1": ("84 C0 74 ? 45 33 C9 C6 44 24 ? ? 4C 8B C6", False),
    
    # Max speed
    "tf2_getmaxspeed": ("40 53 41 56 41 57 48 81 EC ? ? ? ? 48 83 3D", False),
    
    # Player shared
    "ctfplayershared_addcond": ("48 8B C4 55 53 48 8D 68 ? 48 81 EC ? ? ? ? FF CA", False),
    "ctfplayershared_removecond": ("40 56 57 41 56 48 83 EC ? 45 0F B6 F0", False),
    
    # Rendering
    "view_render_beams_interface": ("48 8B 0D ? ? ? ? F3 0F 11 45 ? F3 0F 10 43", True),
    
    # KeyValues
    "keyvalues_init": ("40 53 48 83 EC ? 48 8B D9 FF 15 ? ? ? ? 8B D3", False),
    "keyvalues_setint": ("40 53 48 83 EC ? 41 8B D8 41 B0", False),
    "keyvalues_setname": ("FF 15 ? ? ? ? 89 03 48 8B C3 48 83 C4", True),
    "keyvalues_setfloat": ("48 83 EC ? 0F 29 74 24 ? 41 B0", False),
    
    # Team
    "get_team_check_scoreboard_retaddr1": ("83 F8 ? 75 ? 8B 84 24", False),
    "get_team_status_panel_retaddr1": ("4C 8B 07 83 F8", False),
    
    # Steam friends
    "is_steam_friend_get_player_info_retaddr1": ("48 8B 9C 24 ? ? ? ? 84 C0 74 ? 83 7C 24", False),
    
    # Player functions
    "ctfplayer_canmoveduringtaunt": ("40 53 48 83 EC ? 48 8B D9 48 8B 0D ? ? ? ? 48 85 C9 74 ? E8", False),
    "ctfplayer_hastheflag": ("48 89 5C 24 ? 48 89 6C 24 ? 48 89 74 24 ? 48 89 7C 24 ? 41 56 48 83 EC ? 44 8B 89", False),
    
    # Voice
    "get_client_voice_manager": ("48 83 EC ? 48 8B 05 ? ? ? ? 48 85 C0 0F 85 ? ? ? ? B9", False),
    "set_player_blocked_state": ("48 89 74 24 ? 57 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 8B F2 48 8B F9 83 78 ? ? 74", False),
    "is_player_blocked": ("40 53 48 81 EC ? ? ? ? 48 8B D9 4C 8D 44 24", False),
    
    # Weapon
    "is_crit_boosted": ("48 89 5C 24 ? 57 48 83 EC ? 48 8B D9 0F 29 7C 24", False),
    "medigun_find_and_heal_target_retaddr1": ("48 8B E8 83 FB ? 0F 85", False),
    "md5_pseudorandom": ("89 4C 24 ? 55 48 8B EC 48 81 EC", False),
    "prediction_random_seed": ("8B 0D ? ? ? ? E8 ? ? ? ? 8B C8", True),
    "get_ammo_count": ("48 89 5C 24 ? 57 48 83 EC ? 48 63 DA 48 8B F9 83 FB", False),
    
    # Attributes
    "attrib_hook_value_float": ("4C 8B DC 49 89 5B ? 49 89 6B ? 56 57 41 54 41 56 41 57 48 83 EC ? 48 8B 3D ? ? ? ? 4C 8D 35", False),
    "attrib_hook_value_int": ("4C 8B DC 49 89 5B ? 49 89 6B ? 49 89 73 ? 57 41 54 41 55 41 56 41 57 48 83 EC ? 48 8B 3D ? ? ? ? 4C 8D 35", False),
    
    # Weapon info
    "look_weapon_info_slot": ("48 8B D1 48 8D 0D ? ? ? ? E9 ? ? ? ? CC 48 89 5C 24 ? 48 89 6C 24", False),
    "file_weapon_info_from_handle": ("66 3B 0D ? ? ? ? 73", False),
    "get_class_name": ("40 56 48 83 EC ? C6 05", False),
    
    # HUD
    "get_hud_element_addr": ("48 89 5C 24 ? 48 89 6C 24 ? 48 89 74 24 ? 57 48 83 EC ? 33 DB 48 8B EA 48 8B F9 39 59", False),
    "hud_element_addr": ("48 8D 0D ? ? ? ? E8 ? ? ? ? 48 8B D8 48 85 C0 74 ? 48 8B 0D ? ? ? ? 48 8D 15", True),
    "get_max_buffed_health_addr": ("48 89 5C 24 ? 48 89 74 24 ? 57 48 83 EC ? 48 8B F1 41 0F B6 D8", False),
    "chatprintf_retaddr1": ("4C 8B B4 24 ? ? ? ? C6 87", False),
    
    # Damage feedback
    "displaydmgfeedback_isplayerclass_retaddr1": ("84 C0 0F 84 ? ? ? ? 48 8B CE E8 ? ? ? ? 49 3B C7", False),
    
    # Shared object cache
    "shared_object_cache_addr": ("48 8B 0D ? ? ? ? 48 85 C9 74 ? BA ? ? ? ? E8 ? ? ? ? 48 85 C0 74 ? 8B 48 ? 85 C9 74 ? 48 8B 40 ? FF C9", True),
    "find_base_type_cache_addr": ("48 89 5C 24 ? 48 89 74 24 ? 57 48 83 EC ? 0F B7 59 ? BE", False),
    
    # Entity
    "c_entity_sphere_query": ("40 53 48 83 EC ? 48 8B D9 C7 44 24 ? ? ? ? ? 33 C9", False),
    "get_projectile_fire_setup": ("48 8B C4 55 48 8D A8 ? ? ? ? 48 81 EC ? ? ? ? 0F 29 78", False),
    "ctrace_filter_simple": ("48 8D 05 ? ? ? ? 48 89 51 ? 48 89 01 48 8B C1 44 89 41", False),
    "dispatch_particle_effect": ("48 8B C4 48 89 58 ? 48 89 70 ? 48 89 78 ? 4C 89 70 ? 55 48 8D 68 ? 48 81 EC ? ? ? ? 41 8B 70", False),
    "collision_property_calcnearestpoint": ("48 89 5C 24 ? 57 48 83 EC ? 49 8B D8 48 8B F9 4C 8D 44 24", False),
    
    # Animations
    "update_clientside_animations": ("48 89 5C 24 ? 57 48 83 EC ? 48 8B D9 E8 ? ? ? ? 48 8B F8 48 85 C0 74 ? 48 8B 00 48 8B CF FF 90 ? ? ? ? 84 C0 75 ? 33 FF 48 3B DF", False),
    
    # Particles
    "cnewparticle_get_effect_name_addr": ("48 8B 49 ? 48 85 C9 74 ? 48 81 C1 ? ? ? ? E9", False),
    "csniperdot_clientthink_retaddr1": ("4C 8D 44 24 ? 48 8B CE 48 8D 15 ? ? ? ? E8 ? ? ? ? 4C 8D 44 24 ? 84 C0", False),
    "cnewparticle_effect_render_retaddr": ("48 8B 03 BA ? ? ? ? 48 8B CB FF 90 ? ? ? ? 48 8B 03 48 8B CB FF 90 ? ? ? ? 8B AC 24", False),
    
    # Viewport
    "viewportpanel_interface_addr": ("48 8B 0D ? ? ? ? 48 8D 94 24 ? ? ? ? 85 C0", True),
    
    # Disguise
    "cdisguisestatus_paint_retaddr": ("84 C0 75 ? 40 32 F6 40 38 B3", False),
    "cdisguisestatus_shoulddraw_retaddr": ("84 C0 74 ? 48 83 C3 ? 48 8B CB", False),
    
    # HUD player class
    "ctfhudplayerclass_onthink_retaddr": ("84 C0 74 ? BA ? ? ? ? 49 8D 8E ? ? ? ? E8 ? ? ? ? 84 C0 75", False),
    "ctfhudplayerclass_update_model_panel_retaddr": ("44 0F B6 E0 84 C0 74", False),
    "load_itempreset_incond_retaddr": ("84 C0 0F 85 ? ? ? ? 83 3B", False),
    
    # Inventory
    "updateinvequippedstate_retaddr": ("B0 ? E9 ? ? ? ? CC CC CC CC CC CC CC CC CC CC CC CC CC CC 85 D2", False),
    
    # Spread
    "get_spread_angles_addr": ("48 89 5C 24 ? 48 89 74 24 ? 57 48 83 EC ? 0F 29 74 24 ? 48 8B DA 48 8B F9 E8 ? ? ? ? 48 8B C8", False),
    
    # Party
    "ctfpartyclient_func_addr": ("48 8B 05 ? ? ? ? C3 CC CC CC CC CC CC CC CC 48 89 5C 24 ? 48 89 74 24 ? 48 89 7C 24 ? 41 56", False),
    "ctf_firebullet_retaddr1": ("48 8B D8 48 85 C0 74 ? 48 8B C8 E8 ? ? ? ? 48 8B 4B", False),
    "iclientfriends_getfriendrelationship_retaddr1": ("83 F8 ? 0F 85 ? ? ? ? 83 7C 24", False),
    "iclientfriends_getfriendrelationship_retaddr2": ("BB ? ? ? ? 83 F8 ? 74 ? 41 8B DC 48 8D 4C 24 ? E8 ? ? ? ? 48 8B D0 48 8D 0D ? ? ? ? 44 8B CB 44 8B C6 FF 15 ? ? ? ? 48 8B 54 24", False),
    
    # Sequence
    "nil_seq_desc_addr": ("48 8D 05 ? ? ? ? 48 8B 74 24 ? 48 83 C4 ? 5F C3 44 8B CE", True),
    
    # Wearable
    "get_equip_wearable_for_loadout_slot_addr": ("48 89 5C 24 ? 48 89 6C 24 ? 48 89 74 24 ? 48 89 7C 24 ? 41 54 41 56 41 57 48 83 EC ? 44 8B B9", False),
    
    # Setup bones
    "setup_bones_base_entity_teleport_retaddr": ("84 C0 75 ? 41 0F B6 86", False),
    
    # Engine pause
    "engineclient_ispaused_retaddr": ("84 C0 75 ? C6 05", False),
    
    # Velocity
    "baseentity_calculate_abs_velocity_addr": ("40 57 48 81 EC ? ? ? ? F7 81", False),
    
    # Set abs
    "set_abs_origin": ("48 89 5C 24 ? 57 48 83 EC ? 48 8B FA 48 8B D9 E8 ? ? ? ? F3 0F 10 83 ? ? ? ? 0F 2E 07", False),
    "set_abs_angles": ("48 89 5C 24 ? 57 48 81 EC ? ? ? ? 48 8B FA 48 8B D9 E8 ? ? ? ? F3 0F 10 83", False),
    
    # ViewModel
    "shoulddraw_viewmodel_retaddr1": ("84 C0 74 ? 32 C0 48 83 C4 ? C3", False),
    
    # Steam friends
    "is_steam_friend_get_player_info_retaddr1": ("48 8B 9C 24 ? ? ? ? 84 C0 74 ? 83 7C 24", False),
    "update_player_avatar_get_player_info_retaddr2": ("84 C0 0F 84 ? ? ? ? 83 7C 24 ? ? 0F 84 ? ? ? ? 48 89 AC 24", False),
    
    # Random
    "shared_random_int_addr": ("48 89 5C 24 ? 57 48 83 EC ? 8B FA 41 8B D8", False),
}

# Engine.dll signatures
ENGINE_SIGNATURE_MAP = {
    "client_state": ("48 8D 0D ? ? ? ? E8 ? ? ? ? 48 8D 54 24 ? 48 8D 0D ? ? ? ? FF 15 ? ? ? ? 48 8B 0D", True),
    "baseclientstate_processstringcmd_retaddr1": ("B0 ? 48 83 C4 ? 5B C3 48 8B 4A", False),
    "cl_move_test_dil_addr": ("40 84 FF 0F 84 ? ? ? ? 8B 05", False),
    "cl_move_send_packet_false_addr": ("40 32 FF 83 3D", False),
    "cl_runprediction": ("4C 8B DC 49 89 5B ? 57 48 83 EC ? 48 8B 1D ? ? ? ? 33 FF 49 89 7B ? 48 8B 03 48 85 C0 74 ? 48 8D 0D ? ? ? ? 45 33 C9 49 89 4B ? 49 8D 53 ? 48 8D 0D ? ? ? ? 45 33 C0 49 89 4B ? 48 8D 0D ? ? ? ? 49 89 4B ? 48 8D 0D ? ? ? ? C7 44 24 ? ? ? ? ? 49 89 4B ? 48 8B C8 49 89 7B ? FF 90 ? ? ? ? 48 8B 7C 24 ? 48 8B 1D ? ? ? ? 83 3D", False),
}

def convert_sig_to_c_format(sig_str):
    """Convert space-separated hex to C SIG() format with 0x00 as wildcard byte"""
    bytes_list = sig_str.split()
    formatted = ''.join(r'\x00' if b == '?' else r'\x' + b for b in bytes_list)
    return f'SIG("{formatted}")'

def update_signature(filepath, sig_name, new_sig, is_rip_relative):
    with open(filepath, 'r', encoding='utf-8') as f:
        content = f.read()
    
    sig_c_format = convert_sig_to_c_format(new_sig)
    
    pattern1 = rf'add_signature\(HASH\("{re.escape(sig_name)}"\),\s*SIG\([^)]+\),\s*(true|false)\);'
    pattern2 = rf'add_signature\(HASH\("{re.escape(sig_name)}"\),\s*SIG\([^)]+\)\);'
    
    replacement = f'add_signature(HASH("{sig_name}"), {sig_c_format}, {str(is_rip_relative).lower()});'
    replacement = replacement.replace('\\', '\\\\')
    
    new_content, count = re.subn(pattern1, replacement, content)
    if count == 0:
        new_content, count = re.subn(pattern2, replacement, content)
    
    if count > 0:
        with open(filepath, 'w', encoding='utf-8') as f:
            f.write(new_content)
        return True
    return False

def main():
    import os
    filepath = "src/loader/loader_stub/load_procedures/c_procedure_tf2_win64.h"
    if not os.path.exists(filepath):
        filepath = "../src/loader/loader_stub/load_procedures/c_procedure_tf2_win64.h"
    
    print("[*] Updating TF2 signatures from Amalgam...\n")
    
    updated_count = 0
    for sig_name, (sig_value, is_rip) in SIGNATURE_MAP.items():
        if update_signature(filepath, sig_name, sig_value, is_rip):
            updated_count += 1
            
    engine_updated = 0
    for sig_name, (sig_value, is_rip) in ENGINE_SIGNATURE_MAP.items():
        if update_signature(filepath, sig_name, sig_value, is_rip):
            engine_updated += 1
            
    print(f"[+] Total signatures updated: {updated_count + engine_updated}")

if __name__ == "__main__":
    main()
