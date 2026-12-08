extern "C" void __cdecl KJA_OnCastControllersApplied(uintptr_t bp) {
    // Patcher preserves GPR/EFLAGS; always restore x87/SSE across SEH too.
    __declspec(align(16)) unsigned char fp_state[512];
    _fxsave(fp_state);
    __try {
        if (!initialized || failed || GetCurrentThreadId() != game_thread) return;
        __try {
            uint32_t gob = 0;
            kja_cast_source::Key key;
            if (bp < 0x210 || !kja_pose::copy_read(bp - 0x210, &gob, 4))
                cast_receipts.clear();
            else if (gob == cast_observer.context.gob) {
                if (cast_source_key(key))
                    kja_cast_receipt::capture(
                        cast_receipts, cast_observer, frame, uint32_t(bp), key,
                        [](uint32_t p, void* dst, size_t n) { return kja_pose::copy_read(p, dst, n); });
                else
                    cast_receipts.clear();
            }
            // CRUSHOBS_INSERT: independent NPC receipt, same completed native call.
            kja_crush_native::controllers(uint32_t(bp), frame);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            cast_receipts.clear();
        }
    } __finally {
        _fxrstor(fp_state);
    }
}
