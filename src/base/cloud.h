#pragma once

#if defined(INTERNAL_CHEAT)
#define SETTINGS_DATA_PAD 0x1000
#define RESERVE_SETTINGS(amount) PAD(SETTINGS_DATA_PAD * amount);

#define CONFIG_COMPRESS_COMBO_ONE_FROM XOR("3030303030303030303030303030303030303030303030303030303030303030")
#define CONFIG_COMPRESS_COMBO_ONE_TO XOR("X")

#define CONFIG_COMPRESS_COMBO_TWO_FROM XOR("XXXXXXXXXXXXXXXX")
#define CONFIG_COMPRESS_COMBO_TWO_TO XOR("Y")

#define CONFIG_COMPRESS_COMBO_THREE_FROM XOR("YYYYYYYY")
#define CONFIG_COMPRESS_COMBO_THREE_TO XOR("Z")

#define CONFIG_MAX_CB_SIZE 0x1E8480
#define CONFIG_CB_MAGIC HASH("THIS_IS_MY_RIJIN_CONFIG1")
struct s_config_clipboard_data{
  u32 size_of_me;
  u32 size_of_config;
  u32 size_of_both;
  u32 magic;
  u32 id;
  u32 game_hash;
  u32 version_number;
  i32 patched;
  i32 patched2;
  u32 config_data_hash;
  i8  config_data[1];
};

enum cloud_return_type{
  CLOUD_STATUS_OK = 1,
  CLOUD_STATUS_CHECK = -100,
  CLOUD_STATUS_DISABLED,
  CLOUD_STATUS_ALREADY_DOWNLOADED,
  CLOUD_STATUS_FETCH_FAILED,
  CLOUD_STATUS_RESPONSE_CORRUPTION,
  CLOUD_STATUS_LENGTH_MISMATCH,
  CLOUD_STATUS_VERSION_CHANGE,
};

namespace cloud{
  static u32  last_upload_hash = 0;
  static u32  last_upload_id = 0;
  static u32  last_download_hash = 0;
  static u32  last_download_id = 0;

  inline std::wstring read_response_type(i32 response){
    switch(response){
      default: break;
      case CLOUD_STATUS_DISABLED: return WXOR(L"Cloud config system is disabled.");
      case CLOUD_STATUS_ALREADY_DOWNLOADED: return WXOR(L"Already downloaded.");
      case CLOUD_STATUS_RESPONSE_CORRUPTION:
      case CLOUD_STATUS_FETCH_FAILED: return WXOR(L"Failed to fetch config.");
      case CLOUD_STATUS_LENGTH_MISMATCH: return WXOR(L"Cloud config length mismatch");
      case CLOUD_STATUS_VERSION_CHANGE: return WXOR(L"Config system was reset, please make a new config.");
    }

    return WXOR(L"UNK");
  }

  inline std::wstring get_config_folder(){
    wchar_t exe_path[MAX_PATH];
    memset(exe_path, 0, sizeof(exe_path));
    if(I(GetModuleFileNameW)(nullptr, exe_path, MAX_PATH)){
      int last_slash = -1;
      for(int i = 0; exe_path[i] != L'\0'; i++){
        if(exe_path[i] == L'\\'){
          last_slash = i;
        }
      }
      if(last_slash != -1){
        exe_path[last_slash + 1] = L'\0';
      }
    }
    std::wstring dir = exe_path;
    dir += WXOR(L"Rijin");
    if(!file::does_directory_exist(dir)){
      file::create_directory(dir);
    }
    dir += WXOR(L"\\");
    return dir;
  }

  inline std::wstring get_config_path(u32 id){
    std::wstring path = get_config_folder();
    if(id == 0){
      path += WXOR(L"default.cfg");
    }
    else if(id == 7){
      path += WXOR(L"playerlist.cfg");
    }
    else{
      path += WXOR(L"config_");
      wchar_t num[16];
      memset(num, 0, sizeof(num));
      u32 temp = id;
      int idx = 0;
      wchar_t rev[16];
      if(temp == 0){
        rev[idx++] = L'0';
      }
      else{
        while(temp > 0 && idx < 15){
          rev[idx++] = L'0' + (temp % 10);
          temp /= 10;
        }
      }
      for(int i = 0; i < idx; i++){
        num[i] = rev[idx - 1 - i];
      }
      num[idx] = L'\0';
      path += num;
      path += WXOR(L".cfg");
    }
    return path;
  }

  inline i32 upload(u32 id, void* in_buffer, u32 len, bool ignore_error = false){
    if(in_buffer == nullptr || len == 0){
      DBG("[-] config::save invalid buffer\n");
      return 0;
    }

    std::wstring path = get_config_path(id);
    uptr error = 0;
    if(!file::write_file(path, in_buffer, len, &error)){
      DBG("[-] config::save failed to write file: %ls (err: %lu)\n", path.c_str(), error);
      return 0;
    }

    DBG("[+] config::save success: %ls (%i bytes)\n", path.c_str(), len);
    return CLOUD_STATUS_OK;
  }

  inline i32 download(u32 id, void* out_buffer, u32 out_max_len, u32 wanted_version_number, bool ignore_error = false, u32* out_response_len = nullptr){
    if(out_buffer == nullptr || out_max_len <= sizeof(u32)){
      return 0;
    }

    std::wstring path = get_config_path(id);
    if(!file::does_file_exist(path)){
      DBG("[-] config::load file not found: %ls\n", path.c_str());
      return 0;
    }

    i32 file_len = 0;
    uptr error = 0;
    void* buffer = file::read_file(path, file_len, &error);
    if(buffer == nullptr || file_len <= 0){
      DBG("[-] config::load failed to read file: %ls\n", path.c_str());
      return 0;
    }

    if((u32)file_len < sizeof(u32) || (u32)file_len > out_max_len){
      DBG("[-] config::load length mismatch: %i / %i\n", file_len, out_max_len);
      free(buffer);
      return 0;
    }

    if(*(u32*)buffer != wanted_version_number){
      DBG("[-] config::load version mismatch: %i != %i\n", *(u32*)buffer, wanted_version_number);
      free(buffer);
      return 0;
    }

    memcpy(out_buffer, buffer, file_len);
    if(out_response_len != nullptr)
      *out_response_len = file_len;

    free(buffer);
    DBG("[+] config::load success: %ls (%i bytes)\n", path.c_str(), file_len);
    return CLOUD_STATUS_OK;
  }

  inline bool from_clipboard(u32 version_number, u32 game_hash, void* out_buffer, u32 out_max_len){
    if(!game_hash || out_buffer == nullptr)
      return false;

    if(!I(OpenClipboard)(nullptr)){
      DBG("[-] from_clipboard: general failure\n");
      return false;
    }

    void* data = I(GetClipboardData)(CF_TEXT);
    if(data == nullptr){
      DBG("[-] from_clipboard: no text data\n");
      return false;
    }

    i8* str = (i8*)(I(GlobalLock)(data));
    if(str == nullptr){
      DBG("[-] from_clipboard: invalid clipboard string\n");
      return false;
    }

    I(GlobalUnlock)(data);
    I(CloseClipboard)();

    u32 len = strlen(str);
    if(!len || len > CONFIG_MAX_CB_SIZE){
      DBG("[-] from_clipboard: invalid strlen %i\n", len);
      return false;
    }

    std::string config_code = str;

    config_code = str_utils::str_replace_all(config_code, CONFIG_COMPRESS_COMBO_THREE_TO, CONFIG_COMPRESS_COMBO_THREE_FROM);
    config_code = str_utils::str_replace_all(config_code, CONFIG_COMPRESS_COMBO_TWO_TO, CONFIG_COMPRESS_COMBO_TWO_FROM);
    config_code = str_utils::str_replace_all(config_code, CONFIG_COMPRESS_COMBO_ONE_TO, CONFIG_COMPRESS_COMBO_ONE_FROM);


    // De-XOR string here?
    s_config_clipboard_data* header_data = (s_config_clipboard_data*)utils::hex_to_bytes(config_code.c_str());
    if(header_data == nullptr){
      DBG("[-] from_clipboard: parsing of clipboard data failed (invalid)\n");
      return false;
    }

    // maybe we can catch noobs in the act.
    if(header_data->patched2 != 0 || header_data->patched != 0){
      DBG("[-] from_clipboard: i've been messed with sadly\n");
      free(header_data);
      return false;
    }

    // Since some people are going to try and crash people's games lets prevent that from happening.
    if(header_data->size_of_me != sizeof(s_config_clipboard_data)){
      DBG("[-] from_clipboard: size_of_me mismatch %i - %i\n", header_data->size_of_me, sizeof(s_config_clipboard_data));
      free(header_data);
      return false;
    }

    if(header_data->size_of_config >= CONFIG_MAX_CB_SIZE){
      DBG("[-] from_clipboard: size_of_config too large %i\n", header_data->size_of_config);
      free(header_data);
      return false;
    }
    
    // Just another sanity check. 
    if(header_data->magic != CONFIG_CB_MAGIC){
      DBG("[-] from_clipboard: header mismatch %X != %X\n", header_data->magic, CONFIG_CB_MAGIC);
      free(header_data);
      return false;
    }

    // We'll hardcode the game type inside the cheat itself.
    if(header_data->game_hash != game_hash){
      DBG("[-] from_clipboard: game hash mismatch %X != %X\n", header_data->game_hash, game_hash);
      free(header_data);
      return false;
    }

    if(header_data->size_of_both != (header_data->size_of_me + header_data->size_of_config)){
      DBG("[-] from_clipboard: size_of_both is not eql to size_of_me + size_of_config\n");
      free(header_data);
      return false;
    }

    if(!header_data->config_data[0]){
      DBG("[-] from_clipboard: invalid config data str\n");
      free(header_data);
      return false;
    }

    void* config = utils::hex_to_bytes(header_data->config_data);
    if(config == nullptr){
      DBG("[-] from_clipboard: parsing of config data failed (invalid)\n");
      free(header_data);
      return false;
    }

    i32 v = *(u32*)config;
    if(v != header_data->version_number){
      DBG("[-] from_clipboard: config version mismatch! %i != %i\n", v, header_data->version_number);
      free(header_data);
      free(config);
      return false;
    }

    u32 config_hash = HASH_RT(header_data->config_data);
    if(config_hash != header_data->config_data_hash){
      DBG("[-] from_clipboard: config data hash mismatch %X != %X\n", config_hash, header_data->config_data_hash);
      free(header_data);
      free(config);
      return false;
    }

    // Everything at this point has been sanity checked.
    memcpy(out_buffer, config, out_max_len);

    free(header_data);
    free(config);

    return true;
  }

  inline bool to_clipboard(u32 version_number, u32 game_hash, void* in_buffer, u32 in_max_len, std::string* out_str, bool set_clipboard = true){
    if(in_buffer == nullptr || out_str == nullptr){
      DBG("[-] to_clipboard: invalid parameters\n");
      return false;
    }

    if(!game_hash){
      DBG("[-] to_clipboard: invalid game hash\n");
      return false;
    }

    DBG("[!] Generating code: %X %i\n", in_buffer, in_max_len);
    std::string config_code = utils::bytes_to_hex((u8*)in_buffer, in_max_len);
    if(config_code.empty()){
      DBG("[-] to_clipboard: failed to generate code\n");
      return false;
    }

    if(config_code.length() >= 0xF4240){
      DBG("[-] to_clipboard: data size exceeds 1 MB\n");
      return false;
    }

    s_config_clipboard_data* header_data = (s_config_clipboard_data*)malloc(sizeof(s_config_clipboard_data) + config_code.length() + 1);
    if(header_data == nullptr){
      DBG("[-] to_clipboard: out of memory\n");
      return false;
    }

    // Setup the sizes!
    header_data->size_of_me     = XOR32(sizeof(s_config_clipboard_data));

    header_data->magic          = CONFIG_CB_MAGIC;
    header_data->game_hash      = game_hash;
    header_data->version_number = version_number;

    header_data->patched  = 0;
    header_data->patched2 = 0;

    header_data->size_of_config   = config_code.length() + 1;
    header_data->size_of_both     = header_data->size_of_me + header_data->size_of_config;

    header_data->config_data_hash = HASH_RT((i8*)config_code.c_str());

    memcpy(&header_data->config_data, config_code.c_str(), header_data->size_of_config);

    std::string master_code = utils::bytes_to_hex((u8*)header_data, header_data->size_of_both);
    master_code = str_utils::str_replace_all(master_code, CONFIG_COMPRESS_COMBO_ONE_FROM, CONFIG_COMPRESS_COMBO_ONE_TO);
    master_code = str_utils::str_replace_all(master_code, CONFIG_COMPRESS_COMBO_TWO_FROM, CONFIG_COMPRESS_COMBO_TWO_TO);
    master_code = str_utils::str_replace_all(master_code, CONFIG_COMPRESS_COMBO_THREE_FROM, CONFIG_COMPRESS_COMBO_THREE_TO);
    if(master_code.empty()){
      DBG("[-] to_clipboard: master_code was empty\n");
      free(header_data);
      return false;
    }
   
    if(set_clipboard){
      if(!I(OpenClipboard)(nullptr)){
        DBG("[-] to_clipboard: (clipboard) general failure\n");
        free(header_data);
        return false;
      }

      if(!I(EmptyClipboard)()){
        DBG("[-] to_clipboard: (clipboard) empty\n");
        free(header_data);
        return false;
      }

      u32 str_len = master_code.length() + 1;
      i8* handle = (i8*)I(GlobalAlloc)(GMEM_MOVEABLE, str_len);
      if(handle == nullptr){
        DBG("[-] to_clipboard: failed to alloc clipboard data (out of memory)\n");
        free(header_data);
        return false;
      }

      memcpy(I(GlobalLock)(handle), master_code.c_str(), master_code.length());
      I(GlobalUnlock)(handle);
      {
        if(I(SetClipboardData)(CF_TEXT, handle) == nullptr){
          DBG("[-] to_clipboard: failed to set data: %X\n", GetLastError());
          free(header_data);
          return false;
        }
        
        I(CloseClipboard)();
      }

      I(GlobalFree)(handle);
    }

    // Didn't really have to this but, just increase we wanted the code for whatever reason. Or maybe we just wanted to calculate it.
    *out_str = master_code;

    return true;
  }
}
#endif