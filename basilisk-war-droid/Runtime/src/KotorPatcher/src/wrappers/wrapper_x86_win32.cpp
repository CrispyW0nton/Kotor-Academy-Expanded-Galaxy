#include "wrapper_x86_win32.h"
#include "patcher.h"
#include <cstring>
#include <algorithm>

namespace KotorPatcher {
    namespace Wrappers {

        WrapperGenerator_x86_Win32::WrapperGenerator_x86_Win32() {
        }

        WrapperGenerator_x86_Win32::~WrapperGenerator_x86_Win32() {
            FreeAllWrappers();
        }

        void* WrapperGenerator_x86_Win32::AllocateExecutableMemory(size_t size) {
            void* mem = VirtualAlloc(
                nullptr,
                size,
                MEM_COMMIT | MEM_RESERVE,
                PAGE_EXECUTE_READWRITE
            );

            if (mem) {
                m_allocatedWrappers.push_back({ mem, size });
            }

            return mem;
        }

        void WrapperGenerator_x86_Win32::FreeAllWrappers() {
            for (const auto& wrapper : m_allocatedWrappers) {
                VirtualFree(wrapper.address, 0, MEM_RELEASE);
            }
            m_allocatedWrappers.clear();
        }

        void WrapperGenerator_x86_Win32::EmitBytes(BYTE*& code, const BYTE* bytes, size_t count) {
            memcpy(code, bytes, count);
            code += count;
        }

        void WrapperGenerator_x86_Win32::EmitByte(BYTE*& code, BYTE value) {
            *code++ = value;
        }

        void WrapperGenerator_x86_Win32::EmitWord(BYTE*& code, WORD value) {
            *reinterpret_cast<WORD*>(code) = value;
            code += 2;
        }

        void WrapperGenerator_x86_Win32::EmitDword(BYTE*& code, DWORD value) {
            *reinterpret_cast<DWORD*>(code) = value;
            code += 4;
        }

        DWORD WrapperGenerator_x86_Win32::CalculateRelativeOffset(void* from, void* to) {
            // For relative JMP/CALL: offset = target - (source + 5)
            // The +5 accounts for the instruction size (1 byte opcode + 4 byte offset)
            return reinterpret_cast<DWORD>(to) - (reinterpret_cast<DWORD>(from) + 5);
        }

        void* WrapperGenerator_x86_Win32::GenerateWrapper(const WrapperConfig& config) {
            return GenerateDetourWrapper(config);
        }

        void* WrapperGenerator_x86_Win32::GenerateDetourWrapper(const WrapperConfig& config) {
            // Estimate wrapper size
            // Base: ~100 bytes, +10 per excluded register
            size_t estimatedSize = 128 + (config.excludeFromRestore.size() * 10);

            BYTE* wrapperMem = static_cast<BYTE*>(AllocateExecutableMemory(estimatedSize));
            if (!wrapperMem) {
                OutputDebugStringA("[Wrapper] Failed to allocate wrapper memory\n");
                return nullptr;
            }

            BYTE* code = wrapperMem;  // Current write position

            // ===== PROLOGUE: Save CPU State =====

            if (config.preserveRegisters) {
                // PUSHAD: Push all general-purpose registers
                // Order: EAX, ECX, EDX, EBX, ESP, EBP, ESI, EDI
                EmitByte(code, 0x60);  // PUSHAD
            }

            if (config.preserveFlags) {
                // PUSHFD: Push EFLAGS register
                EmitByte(code, 0x9C);  // PUSHFD
            }

            // ===== CALCULATE STACK LAYOUT =====
            // At this point, the stack layout is:
            // [ESP+0]  = EFLAGS (if preserveFlags)
            // [ESP+4]  = EDI    \
            // [ESP+8]  = ESI     |
            // [ESP+12] = EBP     |
            // [ESP+16] = (ESP)   | PUSHAD saved these (32 bytes total)
            // [ESP+20] = EBX     |
            // [ESP+24] = EDX     |
            // [ESP+28] = ECX     |
            // [ESP+32] = EAX    /
            // [ESP+36] = Return address (from game's CALL to hook)
            // [ESP+40] = Original stack data (parameters, etc.)

            // Calculate total bytes we've pushed onto the stack
            int savedStateSize = 0;
            if (config.preserveFlags) savedStateSize += 4;      // PUSHFD
            if (config.preserveRegisters) savedStateSize += 32; // PUSHAD

            // EBX is the established KPM callback ABI pointer to the saved
            // PUSHAD/PUSHFD frame. Naked epilogue callbacks (notably cloth)
            // read the original game EBP from this frame and may consume it
            // without returning to the generated wrapper.
            EmitByte(code, 0x89);  // MOV EBX, ESP
            EmitByte(code, 0xE3);

            // ===== EXTRACT AND PUSH PARAMETERS =====
            // If the hook has parameters defined, extract them and push onto stack
            // Parameters are pushed in reverse order for __cdecl (right-to-left)

            if (!config.parameters.empty()) {
                // Push parameters in reverse order (last parameter first)
                int pushCount = 0;
                for (int i = static_cast<int>(config.parameters.size()) - 1; i >= 0; i--) {
                    const auto& param = config.parameters[i];
                    ExtractAndPushParameter(code, param, savedStateSize, pushCount);
                    pushCount++;
                }
            }

            // ===== CALL PATCH FUNCTION =====
            // Now ESP points to the original stack layout (if no params)
            // Or has parameters pushed (if params specified)

            // CALL patch_function
            EmitByte(code, 0xE8);  // CALL rel32
            // Note: code now points one byte AFTER the 0xE8 opcode
            // CalculateRelativeOffset needs the address of the opcode itself
            DWORD callOffset = CalculateRelativeOffset(code - 1, config.patchFunction);
            EmitDword(code, callOffset);

            // ===== CLEAN UP PARAMETERS =====
            // For __cdecl, caller cleans up the stack
            if (!config.parameters.empty()) {
                int paramBytes = static_cast<int>(config.parameters.size()) * 4;
                if (paramBytes <= 127) {
                    EmitByte(code, 0x83);  // ADD ESP, imm8
                    EmitByte(code, 0xC4);
                    EmitByte(code, static_cast<BYTE>(paramBytes));
                } else {
                    EmitByte(code, 0x81);  // ADD ESP, imm32
                    EmitByte(code, 0xC4);
                    EmitDword(code, paramBytes);
                }
            }

            // ===== EPILOGUE: Restore CPU State =====

            // PUSHAD's saved ESP cell is deliberately ignored by POPAD. For
            // every other excluded register, replace the saved value with the
            // callback's live value, then let POPAD perform the one correct
            // architectural restore. The former manual POP sequence executed
            // POP ESP and could redirect the restore into the caller's stack.
            if (config.preserveRegisters && !config.excludeFromRestore.empty()) {
                const int registerBase = config.preserveFlags ? 4 : 0;
                auto emitStoreSavedRegister = [&](BYTE registerCode, BYTE offset) {
                    // MOV [EBX + disp8], r32
                    EmitByte(code, 0x89);
                    EmitByte(code, static_cast<BYTE>(0x43 | (registerCode << 3)));
                    EmitByte(code, offset);
                };

                for (const auto& excluded : config.excludeFromRestore) {
                    if (_stricmp(excluded.c_str(), "edi") == 0) {
                        emitStoreSavedRegister(7, static_cast<BYTE>(registerBase + 0));
                    }
                    else if (_stricmp(excluded.c_str(), "esi") == 0) {
                        emitStoreSavedRegister(6, static_cast<BYTE>(registerBase + 4));
                    }
                    else if (_stricmp(excluded.c_str(), "ebp") == 0) {
                        emitStoreSavedRegister(5, static_cast<BYTE>(registerBase + 8));
                    }
                    // EBX is reserved as the saved-frame ABI pointer and is
                    // therefore always restored to its original game value.
                    else if (_stricmp(excluded.c_str(), "edx") == 0) {
                        emitStoreSavedRegister(2, static_cast<BYTE>(registerBase + 20));
                    }
                    else if (_stricmp(excluded.c_str(), "ecx") == 0) {
                        emitStoreSavedRegister(1, static_cast<BYTE>(registerBase + 24));
                    }
                    else if (_stricmp(excluded.c_str(), "eax") == 0) {
                        emitStoreSavedRegister(0, static_cast<BYTE>(registerBase + 28));
                    }
                    // ESP has no restorable PUSHAD slot. POPAD always skips it.
                }
            }

            // A normal cdecl callback returns with EBX still pointing at the
            // saved frame. Parameter cleanup has already occurred, but this is
            // also the defensive restore used by the historical wrapper ABI.
            EmitByte(code, 0x89);  // MOV ESP, EBX
            EmitByte(code, 0xDC);

            if (config.preserveFlags) {
                // POPFD: Restore EFLAGS
                EmitByte(code, 0x9D);  // POPFD
            }

            if (config.preserveRegisters) {
                EmitByte(code, 0x61);  // POPAD (skips its saved ESP cell)
            }

            // ===== RETURN TO ORIGINAL CODE =====

            if (config.returnAfterCallback) {
                // The detour is installed at a function entry and the patch
                // callback completely supplies that function's behavior. At
                // this point ESP is back at the caller's return address.
                if (config.returnStackBytes == 0) {
                    EmitByte(code, 0xC3);  // RET
                }
                else {
                    EmitByte(code, 0xC2);  // RET imm16
                    EmitWord(code, config.returnStackBytes);
                }

                char debugMsg[256];
                sprintf_s(
                    debugMsg,
                    "[Wrapper] Returning after callback with stack cleanup %u bytes\n",
                    static_cast<unsigned>(config.returnStackBytes));
                OutputDebugStringA(debugMsg);
            }
            else if (config.skipOriginalBytes) {
                // Skip executing original bytes - jump directly back to continue execution
                // This is used when fully replacing behavior rather than augmenting it
                void* returnAddress = reinterpret_cast<void*>(
                    config.hookAddress + static_cast<DWORD>(config.originalBytes.size())
                );
                EmitByte(code, 0xE9);  // JMP rel32
                DWORD returnOffset = CalculateRelativeOffset(code - 1, returnAddress);
                EmitDword(code, returnOffset);

                char debugMsg[256];
                sprintf_s(debugMsg, "[Wrapper] Skipping original bytes, jumping directly to 0x%08X\n",
                    reinterpret_cast<DWORD>(returnAddress));
                OutputDebugStringA(debugMsg);
            } else {
                // Execute the original bytes (instructions we overwrote with JMP)
                // These were specified in the patch config to align with instruction boundaries
                if (config.originalBytes.empty()) {
                    OutputDebugStringA("[Wrapper] ERROR: No original bytes provided for DETOUR hook\n");
                    return nullptr;
                }

                // Emit the original bytes to execute the overwritten instructions
                EmitBytes(code, config.originalBytes.data(), config.originalBytes.size());

                // Jump back to hookAddress + original_bytes_size to continue normal execution
                void* returnAddress = reinterpret_cast<void*>(
                    config.hookAddress + static_cast<DWORD>(config.originalBytes.size())
                );
                EmitByte(code, 0xE9);  // JMP rel32
                DWORD returnOffset = CalculateRelativeOffset(code - 1, returnAddress);
                EmitDword(code, returnOffset);
            }

            // Flush instruction cache
            FlushInstructionCache(GetCurrentProcess(), wrapperMem, code - wrapperMem);

            char debugMsg[256];
            sprintf_s(debugMsg, "[Wrapper] Generated DETOUR wrapper at 0x%08X (%d bytes)\n",
                reinterpret_cast<DWORD>(wrapperMem), static_cast<int>(code - wrapperMem));
            OutputDebugStringA(debugMsg);

            return wrapperMem;
        }

        // ===== Parameter Extraction =====

        void WrapperGenerator_x86_Win32::ExtractAndPushParameter(BYTE*& code, const ParameterInfo& param, int savedStateSize, int pushCount = 0) {
            const bool registersSaved = savedStateSize >= 32;
            const int registerBase = registersSaved ? savedStateSize - 32 : 0;
            const int OFFSET_EDI = registerBase + 0;
            const int OFFSET_ESI = registerBase + 4;
            const int OFFSET_EBP = registerBase + 8;
            const int OFFSET_ESP = registerBase + 12;
            const int OFFSET_EBX = registerBase + 16;
            const int OFFSET_EDX = registerBase + 20;
            const int OFFSET_ECX = registerBase + 24;
            const int OFFSET_EAX = registerBase + 28;

            // Original stack data is addressed relative to the ESP that existed
            // when the hook's entry JMP ran. At a normal function entry:
            //   [original ESP+0] = caller return address
            //   [original ESP+4] = first stack argument
            // `savedStateSize` converts from the wrapper's current ESP back to
            // that original ESP. Earlier extracted parameters add another four
            // bytes each and are accounted for with `pushCount` below.
            const int STACK_OFFSET_TO_ORIGINAL_DATA = savedStateSize;

            std::string source = param.source;

            // Convert to lowercase for comparison
            std::transform(source.begin(), source.end(), source.begin(), ::tolower);

            // Brackets mean "load the value at this address". Without brackets,
            // an ESP-relative source intentionally passes the address itself.
            // This distinction is required for entry hooks: `esp+4` passes a
            // pointer to the first argument slot, while `[esp+4]` passes arg 1.
            bool dereference = source.size() >= 2
                && source.front() == '[' && source.back() == ']';
            if (dereference) {
                source = source.substr(1, source.size() - 2);
                source.erase(
                    std::remove_if(source.begin(), source.end(), ::isspace),
                    source.end());
            }

            auto emitRegisterValue = [&](BYTE registerCode, int savedOffset) {
                if (registersSaved) {
                    // EBX remains anchored to the saved frame while earlier
                    // extracted parameters are pushed below it.
                    EmitByte(code, 0x8B);
                    if (savedOffset >= -128 && savedOffset <= 127) {
                        EmitByte(code, 0x4B);
                        EmitByte(code, static_cast<BYTE>(savedOffset));
                    }
                    else {
                        EmitByte(code, 0x8B);
                        EmitDword(code, savedOffset);
                    }
                }
                else if (registerCode == 1) {
                    // ECX already contains the requested value.
                }
                else {
                    // MOV ECX, r32
                    EmitByte(code, 0x8B);
                    EmitByte(code, static_cast<BYTE>(0xC8 | registerCode));
                }
                if (dereference) {
                    // MOV ECX, [ECX]
                    EmitByte(code, 0x8B);
                    EmitByte(code, 0x09);
                }
                EmitByte(code, 0x51);  // PUSH ECX
            };

            // We use ECX as our temp register for reading values
            // ECX is caller-saved in __cdecl, so it's safe to clobber

            // Check if source is a register (read from saved state)
            if (source == "eax") {
                emitRegisterValue(0, OFFSET_EAX);
            }
            else if (source == "ebx") {
                emitRegisterValue(3, OFFSET_EBX);
            }
            else if (source == "ecx") {
                emitRegisterValue(1, OFFSET_ECX);
            }
            else if (source == "edx") {
                emitRegisterValue(2, OFFSET_EDX);
            }
            else if (source == "esi") {
                emitRegisterValue(6, OFFSET_ESI);
            }
            else if (source == "edi") {
                emitRegisterValue(7, OFFSET_EDI);
            }
            else if (source == "ebp") {
                emitRegisterValue(5, OFFSET_EBP);
            }
            else if (source == "esp") {
                emitRegisterValue(4, OFFSET_ESP);
            }
            // Check if source is a stack offset like "esp+0", "esp+4", etc.
            else if (source.find("esp+") == 0 || source.find("esp-") == 0) {
                // Parse the user-specified offset from the parameter source
                int userOffset = 0;
                try {
                    userOffset = std::stoi(source.substr(4));
                } catch (...) {
                    OutputDebugStringA(("[Wrapper] Invalid stack offset: " + source + "\n").c_str());
                    return;
                }

                // Calculate the actual offset from current ESP
                // ESP still points to saved state, so we need to account for:
                // 1. The saved state size (PUSHAD + PUSHFD)
                // 2. The return address (+4)
                // 3. The user's requested offset
                // 4. 4 times the number of push instructions before this one
                int actualOffset = STACK_OFFSET_TO_ORIGINAL_DATA + userOffset + pushCount * 4;

                const BYTE opcode = dereference ? 0x8B : 0x8D;  // MOV or LEA
                if (actualOffset == 0) {
                    EmitByte(code, opcode);
                    EmitByte(code, 0x0C);  // ECX, [ESP]
                    EmitByte(code, 0x24);  // SIB: [ESP]
                }
                else if (actualOffset >= -128 && actualOffset <= 127) {
                    EmitByte(code, opcode);
                    EmitByte(code, 0x4C);  // ECX, [ESP + disp8]
                    EmitByte(code, 0x24);  // SIB: [ESP]
                    EmitByte(code, static_cast<BYTE>(actualOffset));
                }
                else {
                    EmitByte(code, opcode);
                    EmitByte(code, 0x8C);  // ECX, [ESP + disp32]
                    EmitByte(code, 0x24);  // SIB: [ESP]
                    EmitDword(code, actualOffset);
                }
                EmitByte(code, 0x51);  // PUSH ECX
            }
            else {
                OutputDebugStringA(("[Wrapper] Unsupported parameter source: " + source + "\n").c_str());
            }
        }

        // ===== Factory Function =====

        // Global instance
        static WrapperGenerator_x86_Win32 g_wrapperGenerator;

        WrapperGeneratorBase* GetWrapperGenerator() {
            return &g_wrapperGenerator;
        }

    } // namespace Wrappers
} // namespace KotorPatcher
