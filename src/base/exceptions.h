#pragma once

#if defined(INTERNAL_CHEAT)
namespace exceptions{
  static LONG handle_exception(EXCEPTION_RECORD* record, CONTEXT* registers, i8* game_name);

#if defined(__x86_64__)
  // RtlVirtualUnwind uses this layout from the module's .pdata. Loaded game
  // modules have it; the manually mapped cheat does not, so cheat frames fall
  // back to the stack-pointer walk and the raw scan below.
  struct s_runtime_function {
    u32 begin;
    u32 end;
    u32 unwind_info;
  };

  typedef s_runtime_function* (WINAPI* t_rtl_lookup_function_entry)(u64, u64*, void*);
  typedef void* (WINAPI* t_rtl_virtual_unwind)(u32, u64, u64, s_runtime_function*, CONTEXT*, void**, u64*, void*);

  static t_rtl_lookup_function_entry rtl_lookup_function_entry = nullptr;
  static t_rtl_virtual_unwind       rtl_virtual_unwind        = nullptr;

  static void init_unwind_imports(){
    if(rtl_lookup_function_entry != nullptr && rtl_virtual_unwind != nullptr)
      return;

    HMODULE ntdll = (HMODULE)I(GetModuleHandleA)(XOR("ntdll.dll"));
    if(ntdll == nullptr)
      return;

    rtl_lookup_function_entry = (t_rtl_lookup_function_entry)I(GetProcAddress)(ntdll, XOR("RtlLookupFunctionEntry"));
    rtl_virtual_unwind        = (t_rtl_virtual_unwind)I(GetProcAddress)(ntdll, XOR("RtlVirtualUnwind"));
  }
#endif

  // Copies rather than returns XOR pointers: a temporary xor_string has to stay
  // alive until the call that consumes it.
  static void get_exception_name(i8* out, u32 size, u32 code){
    switch(code){
      case EXCEPTION_ACCESS_VIOLATION:          format_a(out, size, XOR("%s"), XOR("ACCESS_VIOLATION"));          return;
      case EXCEPTION_ARRAY_BOUNDS_EXCEEDED:     format_a(out, size, XOR("%s"), XOR("ARRAY_BOUNDS_EXCEEDED"));     return;
      case EXCEPTION_DATATYPE_MISALIGNMENT:     format_a(out, size, XOR("%s"), XOR("DATATYPE_MISALIGNMENT"));     return;
      case EXCEPTION_FLT_DIVIDE_BY_ZERO:        format_a(out, size, XOR("%s"), XOR("FLT_DIVIDE_BY_ZERO"));        return;
      case EXCEPTION_FLT_INVALID_OPERATION:     format_a(out, size, XOR("%s"), XOR("FLT_INVALID_OPERATION"));     return;
      case EXCEPTION_FLT_STACK_CHECK:           format_a(out, size, XOR("%s"), XOR("FLT_STACK_CHECK"));           return;
      case EXCEPTION_ILLEGAL_INSTRUCTION:       format_a(out, size, XOR("%s"), XOR("ILLEGAL_INSTRUCTION"));       return;
      case EXCEPTION_IN_PAGE_ERROR:             format_a(out, size, XOR("%s"), XOR("IN_PAGE_ERROR"));             return;
      case EXCEPTION_INT_DIVIDE_BY_ZERO:        format_a(out, size, XOR("%s"), XOR("INT_DIVIDE_BY_ZERO"));        return;
      case EXCEPTION_INT_OVERFLOW:              format_a(out, size, XOR("%s"), XOR("INT_OVERFLOW"));              return;
      case EXCEPTION_INVALID_DISPOSITION:       format_a(out, size, XOR("%s"), XOR("INVALID_DISPOSITION"));       return;
      case EXCEPTION_NONCONTINUABLE_EXCEPTION:  format_a(out, size, XOR("%s"), XOR("NONCONTINUABLE_EXCEPTION"));  return;
      case EXCEPTION_PRIV_INSTRUCTION:          format_a(out, size, XOR("%s"), XOR("PRIV_INSTRUCTION"));          return;
      case EXCEPTION_STACK_OVERFLOW:            format_a(out, size, XOR("%s"), XOR("STACK_OVERFLOW"));            return;
      case 0xC0000374:                          format_a(out, size, XOR("%s"), XOR("HEAP_CORRUPTION"));           return;
      case 0xC0000409:                          format_a(out, size, XOR("%s"), XOR("STACK_BUFFER_OVERRUN"));      return;
      default:                                  format_a(out, size, XOR("%s"), XOR("UNKNOWN"));                   return;
    }
  }

  static void write_register(i8* buf, i8* register_name, void* p){
  #if defined(INTERNAL_CHEAT)
    // The cheat image is mapped manually, so GetModuleFileNameA cannot name it.
    // Attribute it against gen_internal's range before consulting VirtualQuery.
    if(gen_internal != nullptr && gen_internal->base_address_start64 != 0 && gen_internal->base_address_end64 > gen_internal->base_address_start64){
      uptr start = (uptr)gen_internal->base_address_start64;
      uptr end   = (uptr)gen_internal->base_address_end64;
      uptr addr  = (uptr)p;
      if(addr >= start && addr < end){
        format_append_a(buf, IDEAL_WORKING_BUF_SIZE, XOR("%s: RijiN+%X\n"), register_name, (u32)(addr - start));
        return;
      }
    }
  #endif

    // VirtualQuery gives a 64-bit AllocationBase; MODULEENTRY32 truncated RVAs
    // in x64 processes and made the printed offsets meaningless.
    MEMORY_BASIC_INFORMATION mi = {};
    if(I(VirtualQuery)(p, &mi, sizeof(mi)) == sizeof(mi) && mi.State == MEM_COMMIT && mi.AllocationBase != nullptr){
      i8 module_path[MAX_PATH] = {};
      if(I(GetModuleFileNameA)((HMODULE)mi.AllocationBase, module_path, MAX_PATH) != 0){
        i8* name = module_path;
        for(i8* p = module_path; *p != 0; p++)
          if(*p == '\\')
            name = p + 1;
        format_append_a(buf, IDEAL_WORKING_BUF_SIZE, XOR("%s: %s+%X\n"), register_name, name, (u32)((uptr)p - (uptr)mi.AllocationBase));
        return;
      }

      // Trampoline/hook caves are private executable allocations, not modules.
      if(mi.Type == MEM_PRIVATE && (mi.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY))){
        format_append_a(buf, IDEAL_WORKING_BUF_SIZE, XOR("%s: anon-exec+%X\n"), register_name, (u32)((uptr)p - (uptr)mi.AllocationBase));
        return;
      }
    }
    format_append_a(buf, IDEAL_WORKING_BUF_SIZE, XOR("%s: %p\n"), register_name, p);
  }

  // x64 code often doesn't use RBP as a frame pointer, so the BP walk above can
  // produce garbage. Scan the raw stack for qwords, including values that point
  // into the manually mapped cheat or a private executable trampoline, and write
  // both the raw value and the best attribution we can find.
  static void write_stack_scan(void* sp){
    if(sp == nullptr || !utils::is_memory_valid(sp, MEMORY_READ))
      return;

    HANDLE ef = I(CreateFileA)("D:\\rijin_crash.log", GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if(ef == INVALID_HANDLE_VALUE)
      return;

    I(SetFilePointer)(ef, 0, nullptr, FILE_END);

    static i8 line[256];
    u32 written = 0;
    format_a(line, sizeof(line), XOR("STACK SCAN (RSP=%p):\n"), sp);
    I(WriteFile)(ef, line, strlen(line), &written, nullptr);

    u32 printed = 0;
    for(u32 off = 0; off < 0x1000 && printed < 96; off += sizeof(uptr)){
      uptr addr = (uptr)sp + off;
      if(!utils::is_memory_valid(addr, MEMORY_READ))
        break;

      uptr val = *(uptr*)addr;
      if(val < 0x10000)
        continue;

      i8 desc[192] = {};
      bool have_desc = false;

      // Manually mapped cheat image.
      if(gen_internal != nullptr && gen_internal->base_address_start64 != 0 && gen_internal->base_address_end64 > gen_internal->base_address_start64){
        uptr start = (uptr)gen_internal->base_address_start64;
        uptr end   = (uptr)gen_internal->base_address_end64;
        if(val >= start && val < end){
          format_a(desc, sizeof(desc), XOR("RijiN+%X"), (u32)(val - start));
          have_desc = true;
        }
      }

      if(!have_desc){
        MEMORY_BASIC_INFORMATION mi = {};
        if(I(VirtualQuery)((void*)val, &mi, sizeof(mi)) == sizeof(mi) && mi.State == MEM_COMMIT && mi.AllocationBase != nullptr){
          i8 module_path[MAX_PATH] = {};
          if(I(GetModuleFileNameA)((HMODULE)mi.AllocationBase, module_path, MAX_PATH) != 0){
            i8* name = module_path;
            for(i8* p = module_path; *p != 0; p++)
              if(*p == '\\')
                name = p + 1;

            format_a(desc, sizeof(desc), XOR("%s+%X"), name, (u32)(val - (uptr)mi.AllocationBase));
            have_desc = true;
          }
          else if(mi.Type == MEM_PRIVATE && (mi.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY))){
            format_a(desc, sizeof(desc), XOR("anon-exec+%X"), (u32)(val - (uptr)mi.AllocationBase));
            have_desc = true;
          }
        }
      }

      if(have_desc)
        format_a(line, sizeof(line), XOR("  +%03X: %p  %s\n"), off, (void*)val, desc);
      else
        format_a(line, sizeof(line), XOR("  +%03X: %p\n"), off, (void*)val);

      I(WriteFile)(ef, line, strlen(line), &written, nullptr);
      printed++;
    }

    I(WriteFile)(ef, "\n---\n", 5, &written, nullptr);
    I(CloseHandle)(ef);
  }

  static void show_stack(i8* buf, void* bp, void* sp, const bool leaf){
    if(bp == nullptr)
      return;

    if(!utils::is_memory_valid(sp, MEMORY_READ))
      return;

    format_append_a(buf, IDEAL_WORKING_BUF_SIZE, XOR("\nCALLSTACK:\n"));
    for(i32 i = 1; i < 128; i++){

      if(utils::is_memory_valid(bp, MEMORY_READ)                      ||
         utils::is_memory_valid((uptr)bp + sizeof(uptr), MEMORY_READ) ||
         utils::is_memory_valid((uptr)bp + (sizeof(uptr) * 2), MEMORY_READ)){

        uptr* ret_addr_ptr = (uptr*)((uptr)bp + sizeof(uptr));
        if(*ret_addr_ptr != 0){
          write_register(buf, XOR("BP-"), (void*)*ret_addr_ptr);

          sp = (bp + (sizeof(uptr) * 2));
          bp = (bp + (sizeof(uptr)));
          continue;
        }
      }


      if(utils::is_memory_valid(sp, MEMORY_READ)                      ||
         utils::is_memory_valid((uptr)sp + sizeof(uptr), MEMORY_READ)){
         uptr* ret_addr_ptr = (uptr*)sp;
         if(*ret_addr_ptr != 0){
           write_register(buf, XOR("SP-"), (void*)*ret_addr_ptr);

           sp += sizeof(uptr);
           continue;
         }
      }


      break;
    }
  }

#if defined(__x86_64__)
  static void write_unwind_stack(i8* buf, CONTEXT* registers){
    init_unwind_imports();

    if(rtl_lookup_function_entry == nullptr || rtl_virtual_unwind == nullptr){
      show_stack(buf, (void*)registers->Rbp, (void*)registers->Rsp, true);
      return;
    }

    format_append_a(buf, IDEAL_WORKING_BUF_SIZE, XOR("\nCALLSTACK:\n"));

    CONTEXT context = *registers;
    for(i32 frame = 0; frame < 48; frame++){
      u64 rip = context.Rip;
      if(rip < 0x10000)
        break;

      i8 label[16] = {};
      format_a(label, sizeof(label), XOR("  #%02i"), frame);
      write_register(buf, label, (void*)rip);

      u64 image_base = 0;
      s_runtime_function* fn = rtl_lookup_function_entry(rip, &image_base, nullptr);
      if(fn == nullptr){
        // Leaf function (or a manually mapped cheat function): the return
        // address is normally at [rsp].
        if(!utils::is_memory_valid((void*)context.Rsp, MEMORY_READ))
          break;

        u64 ret = *(u64*)context.Rsp;
        context.Rip = ret;
        context.Rsp += sizeof(u64);
        continue;
      }

      void* handler_data = nullptr;
      u64 establisher_frame = 0;
      rtl_virtual_unwind(0, image_base, rip, fn, &context, &handler_data, &establisher_frame, nullptr);

      // If unwinding made no progress, stop instead of printing the same frame
      // 48 times.
      if(context.Rip == rip)
        break;
    }
  }
#endif

  static void write_exception(EXCEPTION_RECORD* record, CONTEXT* registers, i8* game_name){
    if(record == nullptr || registers == nullptr)
      return;

    static i8 buf[IDEAL_WORKING_BUF_SIZE] = {};
    i8 code_name[48] = {};
    get_exception_name(code_name, sizeof(code_name), record->ExceptionCode);
    appendA(buf, XOR("RijiN has caught an exception in %s - %s\nCode: %X (%s)\n\n"), game_name, XOR(BUILD_VERSION_STR), record->ExceptionCode, code_name);

    appendA(buf, XOR("CFlags: %X, EFlags: %X\n"), registers->ContextFlags, registers->EFlags);

    // Description of what actually faulted: access violations carry the
    // read/write/execute kind in [0] and the offending address in [1].
    if(record->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && record->NumberParameters >= 2){
      const i8* access = XOR("unknown");
      if(record->ExceptionInformation[0] == 0) access = XOR("read");
      else if(record->ExceptionInformation[0] == 1) access = XOR("write");
      else if(record->ExceptionInformation[0] == 8) access = XOR("execute");
      appendA(buf, XOR("Access: %s at %p\n"), access, (void*)record->ExceptionInformation[1]);
    }

  #if defined(__x86_64__)
    if(utils::is_memory_valid((void*)registers->Rip, MEMORY_READ)){
      const u8* ip = (const u8*)registers->Rip;
      appendA(buf, XOR("Bytes: %02X %02X %02X %02X %02X %02X %02X %02X\n"),
        ip[0], ip[1], ip[2], ip[3], ip[4], ip[5], ip[6], ip[7]);
    }
  #endif

    #if defined(__x86_64__)
      write_register(buf, XOR("RIP"), registers->Rip);
      write_register(buf, XOR("RAX"), registers->Rax);
      write_register(buf, XOR("RCX"), registers->Rcx);
      write_register(buf, XOR("RDX"), registers->Rdx);
      write_register(buf, XOR("RBX"), registers->Rbx);
      write_register(buf, XOR("RSP"), registers->Rsp);
      write_register(buf, XOR("RBP"), registers->Rbp);
      write_register(buf, XOR("RSI"), registers->Rsi);
      write_register(buf, XOR("RDI"), registers->Rdi);

      write_register(buf, XOR("\nR8"), registers->R8);
      write_register(buf, XOR("R9"), registers->R9);
      write_register(buf, XOR("R10"), registers->R10);
      write_register(buf, XOR("R11"), registers->R11);
      write_register(buf, XOR("R12"), registers->R12);
      write_register(buf, XOR("R13"), registers->R13);
      write_register(buf, XOR("R14"), registers->R14);
      write_register(buf, XOR("R15"), registers->R15);

      write_unwind_stack(buf, registers);
    #else
      write_register(buf, XOR("EIP"), registers->Eip);
      write_register(buf, XOR("EAX"), registers->Eax);
      write_register(buf, XOR("ECX"), registers->Ecx);
      write_register(buf, XOR("EDX"), registers->Edx);
      write_register(buf, XOR("EBX"), registers->Ebx);
      write_register(buf, XOR("ESP"), registers->Esp);
      write_register(buf, XOR("EBP"), registers->Ebp);
      write_register(buf, XOR("ESI"), registers->Esi);
      write_register(buf, XOR("EDI"), registers->Edi);

      show_stack(buf, registers->Ebp, registers->Esp, true);
    #endif

    // dev diagnostic: write the exact report to disk before it gets encrypted for the server
    {
      HANDLE ef = I(CreateFileA)("D:\\rijin_crash.log", GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
      if(ef != INVALID_HANDLE_VALUE){
        I(SetFilePointer)(ef, 0, nullptr, FILE_END);
        u32 written = 0;
        I(WriteFile)(ef, buf, strlen(buf), &written, nullptr);
        I(WriteFile)(ef, "\n---\n", 5, &written, nullptr);
        I(CloseHandle)(ef);
      }
    }

    write_stack_scan(registers->Rsp);

    // This is totally "Safe".
    static c_net_request_exception_str* ex_msg = (c_net_request_exception_str*)malloc(sizeof(c_net_request_exception_str) + IDEAL_WORKING_BUF_SIZE);

    ex_msg->magic  = XOR32(NET_FRAGMENT_MAGIC);
    ex_msg->cmd    = XOR32(c_net_request_exception_str_cmd);
    ex_msg->status = XOR32(NET_FRAGMENT_OK);
    ex_msg->len    = XOR32(sizeof(c_net_request_exception_str)) + IDEAL_WORKING_BUF_SIZE - XOR32(sizeof(c_net_fragment));

    // ex_msg->buffer is a flexible array member, so formatA's sizeof is zero.
    // Pass the actual working size instead.
    format_a(ex_msg->buffer, IDEAL_WORKING_BUF_SIZE, XOR("%s"), buf);
    ex_msg->buffer_len = strlen(buf);
    ex_msg->transmit(true);

  #if defined(INTERNAL_CHEAT) && !defined(VAC_BYPASS_MODULE)
    MessageBoxA(nullptr, buf, nullptr, XOR32(MB_ICONERROR) | XOR32(MB_SETFOREGROUND));
  #endif
  }

  static bool from_handler(_EXCEPTION_POINTERS* ex_info, i8* game_name){
    if(ex_info == nullptr)
      return true;

    if(ex_info->ExceptionRecord == nullptr || ex_info->ContextRecord == nullptr)
      return true;

    return handle_exception(ex_info->ExceptionRecord, ex_info->ContextRecord, game_name)  == EXCEPTION_CONTINUE_SEARCH;
  }

  static bool from_eh(EXCEPTION_RECORD* record, CONTEXT* registers, i8* game_name){
    if(record == nullptr || registers == nullptr)
      return true;

    return handle_exception(record, registers, game_name) == EXCEPTION_CONTINUE_SEARCH;
  }

  static LONG handle_exception(EXCEPTION_RECORD* record, CONTEXT* registers, i8* game_name){
    ul64 code = record->ExceptionCode;
    switch(code){
      default: break;
      case 0x406D1388: // thread naming
      case 0x40010006: // DBG_CONTROL_C
      case 0xE06D7363: // C++ exception
      case 0x4001000A: // Thread suspended
      case EXCEPTION_BREAKPOINT:
      case EXCEPTION_INT_DIVIDE_BY_ZERO:
        return EXCEPTION_CONTINUE_SEARCH;
    }

    write_exception(record, registers, game_name);

    // Always let the process try and handle their own damn exceptions.
    return EXCEPTION_CONTINUE_SEARCH;
  }

};
#endif


