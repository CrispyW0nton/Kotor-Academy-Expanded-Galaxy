#pragma once
// Included inside kja_s1_invocation after the unchanged Runtime and entry plan. One private backend, fixed
// address/length/entry. No caller-supplied address or payload.
struct FixedS1Memory {
    DWORD original_protection = 0;
    bool protection_saved = false;
    static void branch(unsigned char (&out)[5]) noexcept {
        out[0] = 0xe9;
        const uint32_t delta = uint32_t(reinterpret_cast<uintptr_t>(&S::detour)) - uint32_t(S::site_address) - 5;
        std::memcpy(out + 1, &delta, 4);
    }
    bool matches(size_t index, bool original) const noexcept {
        if (index || !runtime.on_thread() || !runtime.exact || runtime.busy) return false;
        unsigned char bytes[5];
        branch(bytes);
        __try {
            return !std::memcmp(reinterpret_cast<const void*>(S::site_address), original ? S::stolen : bytes, 5);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
    }
    bool write(size_t index, bool restore) noexcept {
        if (index || !runtime.on_thread() || !runtime.exact || runtime.busy) return false;
        unsigned char bytes[5];
        branch(bytes);
        DWORD old = 0, ignored = 0;
        bool copied = false;
        if (!VirtualProtect(reinterpret_cast<void*>(S::site_address), 5, PAGE_EXECUTE_READWRITE, &old)) return false;
        if (!protection_saved) {
            original_protection = old;
            protection_saved = true;
        }
        __try {
            std::memcpy(reinterpret_cast<void*>(S::site_address), restore ? S::stolen : bytes, 5);
            copied = true;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            copied = false;
        }
        const bool protected_ok =
            VirtualProtect(reinterpret_cast<void*>(S::site_address), 5, original_protection, &ignored) != 0;
        const bool flushed =
            FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(S::site_address), 5) != 0;
        return copied && protected_ok && flushed;
    }
};
inline FixedS1Memory s1_memory{};
inline kja_s1_transaction::State s1_transaction{};
inline bool shared_owner_current(const Admission& a, const EntryPlan& p) noexcept {
    if (!kja_headreg::current_registry()) return false;
    __try {
        for (unsigned i = 0; i < 3; ++i) {
            const auto& site = kja_headtex_native::sites[i];
            if (site.address != p.shared_sites[i] || site.size != p.shared_sizes[i]) return false;
            const auto* expected = kja_headtex_native::installed ? site.after : site.before;
            if (std::memcmp(reinterpret_cast<const void*>(site.address), expected, site.size) ||
                std::memcmp(expected, a.headtex_bytes[i], site.size))
                return false;
        }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline void transaction_log(const char* text) noexcept {
    if (kja_headtex_native::logger) kja_headtex_native::logger(text);
}
