#pragma once

class c_server{
public:
  c_net_request_license request;
  bool                   init_hwid      = false;
  bool                   is_hwid_filled = false;
  s_mac_address_info     mac_address_info;
  s_arp_mac_address_info arp_mac_address_info;
  s_cpu_brand_info       cpu_brand_info;

  ALWAYSINLINE inline c_net_receive_info* get_serverinfo(){
#if defined(DEV_MODE)
    // In DEV_MODE, return nullptr - server info is not needed
    DBG("[!] DEV_MODE: Skipping server info request (not needed)\n");
    return nullptr;
#else
    c_net_fragment request{};
    request.cmd = XOR32(c_net_receive_info_cmd);

    return (c_net_receive_info*)request.transmit();
#endif
  }
  
  ALWAYSINLINE inline c_net_receive_license* request_license(up_data up, bool* did_time_out = nullptr){
#if defined(DEV_MODE)
    // In DEV_MODE, create fake license without contacting server
    DBG("[!] DEV_MODE: Creating fake license...\n");
    
    static c_net_receive_license fake_license = {};
    static bool fake_license_initialized = false;
    
    if(!fake_license_initialized){
      fake_license_initialized = true;
      
      // Initialize fake license structure
      fake_license.objects_size = 2; // GMod + TF2
      fake_license.license_expire_seconds = 3600; // 1 hour for testing
      
      // Object 0: Garry's Mod 64-bit
      fake_license.objects[0].pos = 0;
      I(strcpy)(fake_license.objects[0].name, XOR("Garry's Mod 64-bit"));
      fake_license.objects[0].name_hash = HASH("Garry's Mod 64-bit");
      I(strcpy)(fake_license.objects[0].short_name, XOR("GMod"));
      fake_license.objects[0].target_hash = HASH("gmod.exe");
      fake_license.objects[0].appid = 4000;
      fake_license.objects[0].d3dx = 9;
      fake_license.objects[0].runs_on_stub = true;
      fake_license.objects[0].vac_mode = false;
      fake_license.objects[0].vac_pos = 0;
      fake_license.objects[0].hypervisor = false;
      fake_license.objects[0].spoofer = false;
      fake_license.objects[0].disabled = false;
      fake_license.objects[0].beta = false;
      fake_license.objects[0].expire = 0;
      I(strcpy)(fake_license.objects[0].expire_str, XOR("Never"));
      
      // Object 1: Team Fortress 2 64-bit
      fake_license.objects[1].pos = 1;
      I(strcpy)(fake_license.objects[1].name, XOR("Team Fortress 2 64-bit"));
      fake_license.objects[1].name_hash = HASH("Team Fortress 2 64-bit");
      I(strcpy)(fake_license.objects[1].short_name, XOR("TF2"));
      fake_license.objects[1].target_hash = HASH("tf_win64.exe");
      fake_license.objects[1].appid = 440;
      fake_license.objects[1].d3dx = 9;
      fake_license.objects[1].runs_on_stub = false; // Direct injection
      fake_license.objects[1].vac_mode = false;     // DEV_MODE: Use -insecure flag instead of VAC bypass
      fake_license.objects[1].vac_pos = 0;
      fake_license.objects[1].hypervisor = false;
      fake_license.objects[1].spoofer = false;
      fake_license.objects[1].disabled = false;
      fake_license.objects[1].beta = false;
      fake_license.objects[1].expire = 0;
      I(strcpy)(fake_license.objects[1].expire_str, XOR("Never"));
      
      DBG("[+] DEV_MODE: Fake license created with %d objects\n", fake_license.objects_size);
    }
    
    return &fake_license;
#else
    static i32 max_tries = 0;
    if(max_tries++ > 5)
      return nullptr;

    DBG("[!] contacting license server...\n");

    VM_FAST_START();
    if(!request.client_version){
      DBG("[!] c_net_receive_license init.\n");
      request = {};
      request.client_version = XOR32(BUILD_VERSION);

      I(memcpy)(request.username, &up.username, XOR32(sizeof(request.username)));
      I(memcpy)(request.password, &up.password, XOR32(sizeof(request.password)));
    }
    VM_FAST_STOP();


    if(!init_hwid){
      DBG("[!] Fetching HWID details...\n");
      init_hwid = true;
      if(!hwid->get_mac_address(mac_address_info))
        return nullptr;

      if(!hwid->get_arp_mac_address(arp_mac_address_info))
        return nullptr;

      if(!hwid->get_cpu_brand_name(cpu_brand_info))
        return nullptr;

      hwid->get_steam_ids(request.steam_id_list);
      hwid->get_steamids_from_activeuser_key(request.steam_id_list);
      hwid->get_steamids_from_userdata_folder(request.steam_id_list);
      hwid->get_steamids_from_config_folder(request.steam_id_list);
      hwid->get_steamids_from_loginusers_file(request.steam_id_list);
      hwid->get_steamids_from_appmanifest_files(request.steam_id_list);

      request.hwid_mac_address_hash     = mac_address_info.hash;
      request.hwid_arp_mac_address_hash = arp_mac_address_info.hash;
      I(strcpy)((i8*)&request.hwid_cpu_brand_name[0], (i8*)&cpu_brand_info.data);

      is_hwid_filled = true;
    }

    if(!init_hwid || !is_hwid_filled)
      return nullptr;

    c_net_receive_license* ret = (c_net_receive_license*)request.transmit(false, did_time_out, true);

    if(ret == nullptr)
      return ret;

    DBG("[+] obtained license!\n");

    return ret;
#endif
  }

  c_net_receive_image_resource* request_image_resource(c_net_receive_license* license, u32 object_pos){
    assert(license != nullptr);

#if defined(DEV_MODE)
    // In DEV_MODE, return nullptr - icons are not needed for testing
    DBG("[!] DEV_MODE: Skipping image resource request (not needed for testing)\n");
    return nullptr;
#else
    c_net_request_image_resource request{};
    request.cmd = XOR32(c_net_request_image_resource_cmd);
    I(memcpy)(request.key, license->key, XOR32(sizeof(request.key)));
    request.object_pos = object_pos;

    return (c_net_receive_image_resource*)request.transmit();
#endif
  }
  
  ALWAYSINLINE c_net_receive_stub* request_stub(c_net_receive_license* license){
    assert(license != nullptr);
    
#if defined(DEV_MODE)
    // In DEV_MODE, load stub.dll from disk
    DBG("[!] DEV_MODE: Loading stub.dll from disk...\n");
    
    // Try multiple paths for stub.dll
    const wchar_t* stub_paths[] = {
      WXOR(L"stub.dll"),
      WXOR(L"build\\x64\\stub.dll"),
      WXOR(L"src\\build\\x64\\stub.dll"),
      WXOR(L"src\\loader\\loader_server\\bin\\stub.dll")
    };
    
    void* dll_data = nullptr;
    i32 dll_size = 0;
    
    for(u32 i = 0; i < sizeof(stub_paths) / sizeof(wchar_t*); i++){
      uptr last_error_code = 0;
      dll_data = file::read_file(stub_paths[i], dll_size, &last_error_code);
      
      if(dll_data != nullptr){
        DBG("[+] DEV_MODE: Loaded stub.dll from %ls (size: %d bytes)\n", stub_paths[i], dll_size);
        break;
      }
    }
    
    if(dll_data == nullptr){
      DBG("[-] DEV_MODE: Failed to load stub.dll from any path!\n");
      DBG("[-] DEV_MODE: Tried paths:\n");
      for(u32 i = 0; i < sizeof(stub_paths) / sizeof(wchar_t*); i++){
        DBG("[-]   %ls\n", stub_paths[i]);
      }
      return nullptr;
    }
    
    // Allocate c_net_receive_stub structure with DLL data
    u32 total_size = sizeof(c_net_receive_stub) + dll_size;
    c_net_receive_stub* fake_stub = (c_net_receive_stub*)I(malloc)(total_size);
    
    if(fake_stub == nullptr){
      I(free)(dll_data);
      DBG("[-] DEV_MODE: Failed to allocate memory for fake_stub\n");
      return nullptr;
    }
    
    memset(fake_stub, 0, total_size);
    
    // Copy DLL data into the structure
    I(memcpy)(fake_stub->data, dll_data, dll_size);
    I(free)(dll_data);
    
    fake_stub->len = dll_size;
    
    DBG("[+] DEV_MODE: Created fake stub structure (size: %d bytes)\n", dll_size);
    return fake_stub;
#else
    c_net_request_stub request{};
    request.cmd = XOR32(c_net_request_stub_cmd);
    I(memcpy)(request.key, license->key, XOR32(sizeof(request.key)));

    return (c_net_receive_stub*)request.transmit();
#endif
  }
};

CLASS_EXTERN(c_server, server);