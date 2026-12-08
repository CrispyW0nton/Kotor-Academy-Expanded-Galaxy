#pragma once

#include <windows.h>
#include <array>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <cwchar>

namespace kja_k1class {
static_assert(sizeof(void*) == 4, "K1CLASS01 is for the pinned x86 host");
constexpr uintptr_t image_base = 0x00400000;
constexpr uintptr_t constants_va = 0x0099b198;
constexpr uintptr_t table_va = 0x00a80140;
constexpr size_t page_size = 0x1000;
struct Span {
    uintptr_t va;
    size_t size;
    std::array<uint8_t, 10> before;
    std::array<uint8_t, 10> after;
};

// Whole x86 instructions are checked. The operands refer to the class-ID byte array or carry a full 32-bit StrRef. Only
// the selection UI uses these sites.
constexpr Span text[] = {
    {0x008fa900, 7, {0x0f, 0xb6, 0x0d, 0x9c, 0xb1, 0x99, 0}, {0x0f, 0xb6, 0x0d, 0x9a, 0xb1, 0x99, 0}},
    {0x008fa920, 5, {0x68, 0x62, 0x01, 0, 0}, {0x68, 0x87, 0, 0, 0}},
    {0x008fa9eb, 7, {0x0f, 0xb6, 0x0d, 0x9d, 0xb1, 0x99, 0}, {0x0f, 0xb6, 0x0d, 0x99, 0xb1, 0x99, 0}},
    {0x008faa0b, 5, {0x68, 0x63, 0x01, 0, 0}, {0x68, 0x85, 0, 0, 0}},
    {0x008faadc, 5, {0x68, 0x61, 0x01, 0, 0}, {0x68, 0x86, 0, 0, 0}},
    {0x00984b93, 5, {0xa0, 0x9c, 0xb1, 0x99, 0}, {0xa0, 0x9a, 0xb1, 0x99, 0}},
    {0x00984bab,
     10,
     {0xc7, 0x05, 0x44, 0x01, 0xa8, 0, 0x9f, 0xbb, 0, 0},
     {0xc7, 0x05, 0x44, 0x01, 0xa8, 0, 0x6d, 0x7d, 0, 0}},
    {0x00984bb5, 6, {0x8a, 0x0d, 0x9d, 0xb1, 0x99, 0}, {0x8a, 0x0d, 0x99, 0xb1, 0x99, 0}},
    {0x00984bcf,
     10,
     {0xc7, 0x05, 0x4c, 0x01, 0xa8, 0, 0xa0, 0xbb, 0, 0},
     {0xc7, 0x05, 0x4c, 0x01, 0xa8, 0, 0x6e, 0x7d, 0, 0}},
    {0x00984bd9, 6, {0x8a, 0x15, 0x9b, 0xb1, 0x99, 0}, {0x8a, 0x15, 0x98, 0xb1, 0x99, 0}},
    {0x00984bf3,
     10,
     {0xc7, 0x05, 0x54, 0x01, 0xa8, 0, 0xa1, 0xbb, 0, 0},
     {0xc7, 0x05, 0x54, 0x01, 0xa8, 0, 0x6f, 0x7d, 0, 0}},
    {0x00984bfd, 5, {0xa0, 0x9b, 0xb1, 0x99, 0}, {0xa0, 0x98, 0xb1, 0x99, 0}},
    {0x00984c15,
     10,
     {0xc7, 0x05, 0x5c, 0x01, 0xa8, 0, 0xa1, 0xbb, 0, 0},
     {0xc7, 0x05, 0x5c, 0x01, 0xa8, 0, 0x6f, 0x7d, 0, 0}},
    {0x00984c1f, 6, {0x8a, 0x0d, 0x9d, 0xb1, 0x99, 0}, {0x8a, 0x0d, 0x99, 0xb1, 0x99, 0}},
    {0x00984c39,
     10,
     {0xc7, 0x05, 0x64, 0x01, 0xa8, 0, 0xa0, 0xbb, 0, 0},
     {0xc7, 0x05, 0x64, 0x01, 0xa8, 0, 0x6e, 0x7d, 0, 0}},
    {0x00984c43, 6, {0x8a, 0x15, 0x9c, 0xb1, 0x99, 0}, {0x8a, 0x15, 0x9a, 0xb1, 0x99, 0}},
    {0x00984c5d,
     10,
     {0xc7, 0x05, 0x6c, 0x01, 0xa8, 0, 0x9f, 0xbb, 0, 0},
     {0xc7, 0x05, 0x6c, 0x01, 0xa8, 0, 0x6d, 0x7d, 0, 0}},
};

// CRT-populated descriptors, in engine portrait order.
constexpr uint8_t stock_classes[] = {4, 5, 3, 3, 5, 4};
constexpr uint8_t k1_classes[] = {2, 1, 0, 0, 1, 2};
constexpr uint8_t stock_description_low[] = {0x9f, 0xa0, 0xa1, 0xa1, 0xa0, 0x9f};
constexpr uint8_t k1_description_low[] = {0x6d, 0x6e, 0x6f, 0x6f, 0x6e, 0x6d};
constexpr uint8_t class_constants[] = {0, 1, 2, 3, 4, 5};

struct Result {
    const char* status;
    uintptr_t va = 0;
};

inline Result attach_result{"inactive"};

inline uint8_t* at(void* image, uintptr_t va) {
    return static_cast<uint8_t*>(image) + (va - image_base);
}

inline bool readable(void* image, uintptr_t va, size_t size, DWORD type, bool executable = false) {
    const auto start = at(image, va);
    MEMORY_BASIC_INFORMATION info{};
    if (!VirtualQuery(start, &info, sizeof(info)) || info.AllocationBase != image || info.Type != type ||
        info.State != MEM_COMMIT || (info.Protect & PAGE_GUARD) ||
        start + size > static_cast<uint8_t*>(info.BaseAddress) + info.RegionSize)
        return false;
    const DWORD prot = info.Protect & 0xff;
    const bool rx = prot == PAGE_EXECUTE_READ || prot == PAGE_EXECUTE_READWRITE || prot == PAGE_EXECUTE_WRITECOPY;
    return rx || (!executable && (prot == PAGE_READONLY || prot == PAGE_READWRITE || prot == PAGE_WRITECOPY));
}

constexpr std::array<Span, 12> runtime_spans() {
    std::array<Span, 12> spans{};
    for (size_t i = 0; i < 6; ++i) {
        const bool female = i >= 3;
        spans[i * 2] = {table_va + i * 8,
                        3,
                        {stock_classes[i], uint8_t(female), uint8_t(female ? 0x53 : 0x55)},
                        {k1_classes[i], uint8_t(female), uint8_t(female ? 0x53 : 0x55)}};
        spans[i * 2 + 1] = {
            table_va + i * 8 + 4, 4, {stock_description_low[i], 0xbb, 0, 0}, {k1_description_low[i], 0x7d, 0, 0}};
    }
    return spans;
}

struct Page {
    uintptr_t va;
    DWORD writable;
    DWORD original = 0;
    bool changed = false;
};

inline bool restore_pages(void* image, Page* pages, size_t count) {
    bool ok = true;
    while (count) {
        auto& page = pages[--count];
        if (!page.changed) continue;
        DWORD unused = 0;
        if (VirtualProtect(at(image, page.va), page_size, page.original, &unused)) {
            page.changed = false;
        } else {
            ok = false;
        }
    }
    return ok;
}

inline Result apply(void* image, DWORD type) {
    SYSTEM_INFO system{};
    GetSystemInfo(&system);
    if (system.dwPageSize != page_size) return {"refused_page_size"};
    if (!readable(image, constants_va, sizeof(class_constants), type) ||
        std::memcmp(at(image, constants_va), class_constants, sizeof(class_constants)) != 0) {
        return {"refused_class_constants", constants_va};
    }
    for (const auto& span : text) {
        if (!readable(image, span.va, span.size, type, true) ||
            std::memcmp(at(image, span.va), span.before.data(), span.size) != 0) {
            return {"refused_text_preimage", span.va};
        }
    }

    constexpr auto data = runtime_spans();
    constexpr std::array<uint8_t, 48> zero{};
    if (!readable(image, table_va, zero.size(), type)) return {"refused_table_page", table_va};
    const bool before_crt = std::memcmp(at(image, table_va), zero.data(), zero.size()) == 0;
    if (!before_crt) {
        for (const auto& span : data) {
            if (std::memcmp(at(image, span.va), span.before.data(), span.size) != 0) {
                return {"refused_table_preimage", span.va};
            }
        }
    }

    Page pages[] = {
        {0x008fa000, PAGE_EXECUTE_READWRITE}, {0x00984000, PAGE_EXECUTE_READWRITE}, {0x00a80000, PAGE_READWRITE}};
    const size_t page_count = before_crt ? 2 : 3;
    for (size_t i = 0; i < page_count; ++i) {
        auto& page = pages[i];
        if (!VirtualProtect(at(image, page.va), page_size, page.writable, &page.original)) {
            const bool restored = restore_pages(image, pages, page_count);
            return {restored ? "refused_page_protection" : "fault_page_protection", page.va};
        }
        page.changed = true;
    }

    const auto write = [image](const auto& spans, bool replacement) {
        for (const auto& span : spans) {
            const auto& bytes = replacement ? span.after : span.before;
            std::memcpy(at(image, span.va), bytes.data(), span.size);
        }
    };
    const auto verify = [image](const auto& spans, bool replacement) -> uintptr_t {
        for (const auto& span : spans) {
            const auto& bytes = replacement ? span.after : span.before;
            if (std::memcmp(at(image, span.va), bytes.data(), span.size)) return span.va;
        }
        return 0;
    };
    const auto flush = [image, &pages]() {
        const auto process = GetCurrentProcess();
        const bool first = FlushInstructionCache(process, at(image, pages[0].va), page_size) != FALSE;
        const bool second = FlushInstructionCache(process, at(image, pages[1].va), page_size) != FALSE;
        return first && second;
    };

    write(text, true);
    if (!before_crt) write(data, true);
    uintptr_t failed = verify(text, true);
    if (!failed && !before_crt) failed = verify(data, true);
    const bool committed = !failed && flush();
    if (committed && restore_pages(image, pages, page_count)) {
        return {before_crt ? "installed_before_crt" : "installed_after_crt"};
    }

    // Restore the verified preimages if byte readback, cache flush or page restoration failed. Reopen any page
    // successfully closed before failure.
    for (size_t i = 0; i < page_count; ++i) {
        auto& page = pages[i];
        if (page.changed) continue;
        DWORD unused = 0;
        if (!VirtualProtect(at(image, page.va), page_size, page.writable, &unused)) {
            restore_pages(image, pages, page_count);
            return {"fault_rollback_page", page.va};
        }
        page.changed = true;
    }
    write(text, false);
    if (!before_crt) write(data, false);
    const bool rolled_back = !verify(text, false) && (before_crt || !verify(data, false)) && flush();
    const bool protections_restored = restore_pages(image, pages, page_count);
    return {rolled_back && protections_restored ? "refused_rolled_back" : "fault_rollback", failed};
}

// The registrar has already verified the executable and bound this INI to the DLL directory.
inline bool matches_ini(const wchar_t* ini) {
    wchar_t campaign[8]{};
    GetPrivateProfileStringW(L"kja", L"campaign_folder", L"", campaign, 8, ini);
    return std::wcscmp(campaign, L"k1") == 0;
}
inline void startup(const wchar_t* ini) {
#ifdef KJA_LEVELPICK_K1
    attach_result = matches_ini(ini) ? apply(GetModuleHandleW(nullptr), MEM_IMAGE) : Result{"refused_campaign"};
#endif
}
inline bool admitted() {
    return !std::strcmp(attach_result.status, "installed_before_crt") ||
           !std::strcmp(attach_result.status, "installed_after_crt");
}
inline bool admitted_for(const wchar_t* ini) {
    return admitted() && matches_ini(ini);
}
} // namespace kja_k1class
