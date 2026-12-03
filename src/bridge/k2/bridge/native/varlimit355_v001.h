// SPDX-License-Identifier: GPL-2.0-only
// VARLIMIT355 (director Nov 29: "patch the variable limit as high as possible so that mods can continue being made").
// Stock CSWGlobalVariableTable (server + 0x100fc): 2365 names in all, 1000 Numbers, 900 Booleans, 100 Locations, 5 Strings; later rows are
// dropped without a word. Here the table's own functions are replaced: 65536 Numbers, 65536 Booleans, 16384 Locations, 4096 Strings, names
// without a shared cap. Nothing else in the game touches the table's storage (checked over .text).
// Save format: unchanged (Cat* names + Val* data), so old saves load as before and names they do not have read 0.
// The first names are still put into the game's own name table with the stock function, so code that reads it (console list, flight checks)
// sees what it saw before; FindIdentifierIndex answers with the stock place for those and 2365 + n for the rest.
#pragma once
#include <windows.h>
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace kja_varlimit {

enum Type { boolean = 0, number = 1, location = 2, text = 3 };
constexpr int limits[4] = {65536, 65536, 16384, 4096};
constexpr int stockSlots = 2365, stockNames = 2300, nameLetters = 21;
constexpr uint32_t atBoolean = 0xddb8, atNumber = 0xde29, atLocation = 0xe214, atText = 0xeb74, atCount = 0xeb9c, atProbes = 0xefac;

struct Str { char* text; uint32_t length; };                       // CExoString
struct Slot { char name[22]; uint16_t tag; };                      // GlobalIdentifier (index : 14, type : 2)
struct Place { uint32_t raw[6]; };                                 // CScriptLocation
struct List { uint32_t index; char label[16]; };                   // CResList
struct Entry { uint32_t index; };                                  // CResStruct
static_assert(sizeof(Slot) == 24 && sizeof(Place) == 24 && sizeof(List) == 20 && sizeof(Str) == 8);

struct Row { char name[24]; int type; int index; int slot; };
struct State {
    uintptr_t owner = 0;
    std::vector<Row> rows;
    std::vector<int> hash;
    int count[4] = {};
    int mirrored = 0;
    std::vector<uint8_t> booleans, numbers;
    std::vector<Place> locations;
    std::vector<std::string> texts;
};
inline State& state() { static State s; return s; }
inline bool installed = false;
inline const char* reason = "not_run";

// ---- engine calls (addresses from the matched analysed) ----
template<class R, class... A> R engine(uintptr_t at, uintptr_t self, A... a)
{
    return reinterpret_cast<R(__thiscall*)(uintptr_t, A...)>(at)(self, a...);
}
inline const char* chars(const Str* s) { return s && s->text ? s->text : ""; }
inline Str view(const char* s) { return {const_cast<char*>(s), uint32_t(std::strlen(s) + 1)}; }
inline void assign(Str* to, const char* from) { const Str s = view(from); engine<Str*, const Str*>(0x007337c0, uintptr_t(to), &s); }
inline void release(Str* s) { engine<void>(0x00733780, uintptr_t(s)); }

// ---- names ----
inline char upper(char c) { return c >= 'a' && c <= 'z' ? char(c - 32) : c; }
inline uint32_t mix(const char* s)
{
    uint32_t h = 2166136261u;
    for (; *s; ++s) h = (h ^ uint8_t(upper(*s))) * 16777619u;
    return h;
}
inline bool same(const char* a, const char* b)
{
    for (; *a && upper(*a) == upper(*b); ++a, ++b) {}
    return upper(*a) == upper(*b);
}
inline int find(const State& s, const char* name)
{
    if (s.hash.empty() || !*name) return -1;
    const uint32_t mask = uint32_t(s.hash.size()) - 1;
    for (uint32_t i = mix(name) & mask; s.hash[i] >= 0; i = (i + 1) & mask)
        if (same(s.rows[size_t(s.hash[i])].name, name)) return s.hash[i];
    return -1;
}
inline void place(State& s, int row)
{
    const uint32_t mask = uint32_t(s.hash.size()) - 1;
    uint32_t i = mix(s.rows[size_t(row)].name) & mask;
    while (s.hash[i] >= 0) i = (i + 1) & mask;
    s.hash[i] = row;
}
inline int append(State& s, const char* name, int type, int index, int slot)
{
    Row r{};
    strncpy_s(r.name, name, nameLetters);
    r.type = type;
    r.index = index;
    r.slot = slot;
    s.rows.push_back(r);
    if (s.rows.size() * 2 > s.hash.size()) {
        s.hash.assign(s.hash.empty() ? 8192 : s.hash.size() * 2, -1);
        for (int i = 0; i < int(s.rows.size()); ++i) place(s, i);
    } else place(s, int(s.rows.size()) - 1);
    s.count[type] = (std::max)(s.count[type], index + 1);
    switch (type) {
    case boolean: if (int(s.booleans.size()) < s.count[type]) s.booleans.resize(size_t(s.count[type])); break;
    case number: if (int(s.numbers.size()) < s.count[type]) s.numbers.resize(size_t(s.count[type])); break;
    case location: if (int(s.locations.size()) < s.count[type]) s.locations.resize(size_t(s.count[type])); break;
    default: if (int(s.texts.size()) < s.count[type]) s.texts.resize(size_t(s.count[type])); break;
    }
    return int(s.rows.size()) - 1;
}
inline int answer(const State& s, int row) { return row < 0 ? -1 : s.rows[size_t(row)].slot >= 0 ? s.rows[size_t(row)].slot : stockSlots + row; }

inline void clearRows(State& s, uintptr_t owner) { s = State{}; s.owner = owner; }
inline void zeroValues(State& s)
{
    std::fill(s.booleans.begin(), s.booleans.end(), uint8_t(0));
    std::fill(s.numbers.begin(), s.numbers.end(), uint8_t(0));
    std::fill(s.locations.begin(), s.locations.end(), Place{});
    for (auto& t : s.texts) t.clear();
}

// The table may already be filled when the patch arrives: take over what it holds.
inline State& take(uintptr_t self)
{
    State& s = state();
    if (s.owner == self) return s;
    clearRows(s, self);
    struct Old { int type, index, slot; };
    std::vector<Old> old;
    const auto* slots = reinterpret_cast<const Slot*>(self);
    for (int i = 0; i < stockSlots; ++i)
        if (slots[i].name[0]) old.push_back({slots[i].tag >> 14, slots[i].tag & 0x3fff, i});
    std::sort(old.begin(), old.end(), [](const Old& a, const Old& b) { return a.type != b.type ? a.type < b.type : a.index < b.index; });
    for (const auto& o : old) {
        append(s, slots[o.slot].name, o.type, o.index, o.slot);
        ++s.mirrored;
        if (o.type == boolean && o.index < 904) s.booleans[size_t(o.index)] = reinterpret_cast<uint8_t*>(self + atBoolean)[o.index / 8] >> (7 - o.index % 8) & 1;
        if (o.type == number && o.index < 1000) s.numbers[size_t(o.index)] = reinterpret_cast<uint8_t*>(self + atNumber)[o.index];
        if (o.type == location && o.index < 100) s.locations[size_t(o.index)] = reinterpret_cast<Place*>(self + atLocation)[o.index];
        if (o.type == text && o.index < 5) s.texts[size_t(o.index)] = chars(reinterpret_cast<Str*>(self + atText) + o.index);
    }
    return s;
}

inline int add(uintptr_t self, const Str* name, int type)
{
    State& s = take(self);
    if (s.count[type] >= limits[type] || std::strlen(chars(name)) > size_t(nameLetters) || !*chars(name)) return -1;
    const int index = s.count[type];
    int slot = -1;
    if (s.mirrored < stockNames && index < 0x4000) {
        slot = engine<int, const Str*, int, int>(0x006542d0, self, name, type, index);
        ++s.mirrored;
    }
    const int row = append(s, chars(name), type, index, slot);
    reinterpret_cast<int*>(self + atCount)[type] = s.count[type];
    return answer(s, row);
}
inline Row* row(uintptr_t self, const Str* name, int type)
{
    State& s = take(self);
    const int i = find(s, chars(name));
    return i >= 0 && s.rows[size_t(i)].type == type ? &s.rows[size_t(i)] : nullptr;
}

// ---- the table's functions ----
inline void zeroStock(uintptr_t self)
{
    std::memset(reinterpret_cast<void*>(self + atBoolean), 0, 113);
    std::memset(reinterpret_cast<void*>(self + atNumber), 0, 1000);
    std::memset(reinterpret_cast<void*>(self + atLocation), 0, 2400);
    std::memset(reinterpret_cast<void*>(self + atText), 0, 40);
}
inline void __fastcall initialize(uintptr_t self, uintptr_t)
{
    std::memset(reinterpret_cast<void*>(self), 0, atBoolean);
    std::memset(reinterpret_cast<void*>(self + atCount), 0, 16);
    std::memset(reinterpret_cast<void*>(self + atProbes), 0, 12);
    zeroStock(self);
    clearRows(state(), self);
}
inline void __fastcall clearValues(uintptr_t self, uintptr_t)
{
    State& s = take(self);
    zeroStock(self);
    zeroValues(s);
}
inline int __fastcall addBoolean(uintptr_t self, uintptr_t, const Str* n) { return add(self, n, boolean); }
inline int __fastcall addNumber(uintptr_t self, uintptr_t, const Str* n) { return add(self, n, number); }
inline int __fastcall addLocation(uintptr_t self, uintptr_t, const Str* n) { return add(self, n, location); }
inline int __fastcall addText(uintptr_t self, uintptr_t, const Str* n) { return add(self, n, text); }
inline int __fastcall findName(uintptr_t self, const Str* n) { State& s = take(self); return answer(s, find(s, chars(n))); }
inline void __fastcall getBoolean(uintptr_t self, uintptr_t, const Str* n, int* v)
{
    const Row* r = row(self, n, boolean);
    *v = r && state().booleans[size_t(r->index)] ? 1 : 0;
}
inline void __fastcall getNumber(uintptr_t self, uintptr_t, const Str* n, uint8_t* v)
{
    const Row* r = row(self, n, number);
    *v = r ? state().numbers[size_t(r->index)] : uint8_t(0);
}
inline void __fastcall getLocation(uintptr_t self, uintptr_t, const Str* n, Place* v)
{
    if (const Row* r = row(self, n, location)) *v = state().locations[size_t(r->index)];
}
inline void __fastcall getText(uintptr_t self, uintptr_t, const Str* n, Str* v)
{
    if (const Row* r = row(self, n, text)) assign(v, state().texts[size_t(r->index)].c_str());
}
inline void __fastcall setBoolean(uintptr_t self, uintptr_t, const Str* n, int v)
{
    if (const Row* r = row(self, n, boolean)) state().booleans[size_t(r->index)] = v ? 1 : 0;
}
inline void __fastcall setNumber(uintptr_t self, uintptr_t, const Str* n, uint32_t v)
{
    if (const Row* r = row(self, n, number)) state().numbers[size_t(r->index)] = uint8_t(v);
}
inline void __fastcall setLocation(uintptr_t self, uintptr_t, const Str* n, const Place* v)
{
    if (const Row* r = row(self, n, location)) state().locations[size_t(r->index)] = *v;
}
inline void __fastcall setText(uintptr_t self, uintptr_t, const Str* n, const Str* v)
{
    if (const Row* r = row(self, n, text)) state().texts[size_t(r->index)] = chars(v);
}

inline void __fastcall writeTable(uintptr_t self, uintptr_t, const Str* path, int catalogue)
{
    State& s = take(self);
    const auto gff = uintptr_t(reinterpret_cast<void* (__cdecl*)(size_t)>(0x00919723)(0xa0));
    if (!gff) return;
    engine<uintptr_t>(0x00716e60, gff);
    Entry root{};
    const Str kind = view("GVT "), version = view("V2.0");
    engine<int, Entry*, const Str*, const Str*>(0x0071a3d0, gff, &root, &kind, &version);
    static const char* const lists[4] = {"CatBoolean", "CatNumber", "CatLocation", "CatString"};
    List cat[4]{};
    if (catalogue)
        for (int t = 0; t < 4; ++t) engine<int, List*, Entry*, const char*>(0x00719740, gff, &cat[t], &root, lists[t]);
    std::vector<uint8_t> bits(size_t((std::max)(s.count[boolean], 896) / 8 + 1)), nums(size_t((std::max)(s.count[number], 1)));
    std::vector<Place> places(size_t((std::max)(s.count[location], 100)));
    std::vector<const std::string*> strings;
    size_t nb = 0, nn = 0, nl = 0;
    const auto save = [&](const Row& r) {
        switch (r.type) {
        case boolean: if (s.booleans[size_t(r.index)]) bits[nb / 8] |= uint8_t(1 << (7 - nb % 8)); ++nb; break;
        case number: nums[nn++] = s.numbers[size_t(r.index)]; break;
        case location: places[nl++] = s.locations[size_t(r.index)]; break;
        default: strings.push_back(&s.texts[size_t(r.index)]); break;
        }
        if (!catalogue) return;
        Entry e{};
        const Str name = view(r.name);
        engine<int, Entry*, List*, uint32_t>(0x00719800, gff, &e, &cat[r.type], 0);
        engine<int, Entry*, const Str*, const char*>(0x00719e50, gff, &e, &name, "Name");
    };
    for (const auto& r : s.rows) save(r);
    engine<int, Entry*, void*, uint32_t, const char*>(0x0071a1b0, gff, &root, bits.data(), uint32_t(nb / 8 + 1), "ValBoolean");
    engine<int, Entry*, void*, uint32_t, const char*>(0x0071a1b0, gff, &root, nums.data(), uint32_t(nn), "ValNumber");
    engine<int, Entry*, void*, uint32_t, const char*>(0x0071a1b0, gff, &root, places.data(), uint32_t((std::max)(nl, size_t(100)) * 24), "ValLocation");
    List values{};
    engine<int, List*, Entry*, const char*>(0x00719740, gff, &values, &root, "ValString");
    for (const auto* t : strings) {
        Entry e{};
        const Str v = view(t->c_str());
        engine<int, Entry*, List*, uint32_t>(0x00719800, gff, &e, &values, 0);
        engine<int, Entry*, const Str*, const char*>(0x00719e50, gff, &e, &v, "String");
    }
    engine<int, const Str*, uint32_t>(0x0071a5a0, gff, path, 0);
    engine<void, int>((*reinterpret_cast<uintptr_t**>(gff))[0], gff, 1);
}

inline std::string readText(uintptr_t gff, Entry* e, const char* label, int& ok)
{
    Str out{}, none{};
    engine<Str*, Str*, Entry*, const char*, int*, const Str*>(0x00718f90, gff, &out, e, label, &ok, &none);
    std::string t = chars(&out);
    release(&out);
    return t;
}
inline bool readBytes(uintptr_t gff, Entry* root, const char* label, std::vector<uint8_t>& to, size_t size)
{
    to.assign(size, 0);
    uint8_t none = 0;
    int ok = 0;
    engine<uintptr_t, Entry*, void*, uint32_t, const char*, int*, void*>(0x00719640, gff, root, to.data(), uint32_t(size), label, &ok, &none);
    return ok != 0;
}
inline std::vector<std::string> readStrings(uintptr_t gff, Entry* root)
{
    std::vector<std::string> out;
    List l{};
    if (!engine<int, List*, Entry*, const char*>(0x00718760, gff, &l, root, "ValString")) return out;
    const uint32_t n = (std::min)(engine<uint32_t, List*>(0x00718810, gff, &l), uint32_t(limits[text]));
    for (uint32_t i = 0; i < n; ++i) {
        Entry e{};
        int ok = 0;
        engine<int, Entry*, List*, uint32_t>(0x00718890, gff, &e, &l, i);
        out.push_back(readText(gff, &e, "String", ok));
    }
    return out;
}
inline void put(State& s, const Row& r, size_t at, const std::vector<uint8_t>& data, const std::vector<std::string>& strings)
{
    switch (r.type) {
    case boolean: s.booleans[size_t(r.index)] = at / 8 < data.size() ? data[at / 8] >> (7 - at % 8) & 1 : 0; break;
    case number: s.numbers[size_t(r.index)] = at < data.size() ? data[at] : 0; break;
    case location: if ((at + 1) * sizeof(Place) <= data.size()) std::memcpy(&s.locations[size_t(r.index)], data.data() + at * sizeof(Place), sizeof(Place)); break;
    default: s.texts[size_t(r.index)] = at < strings.size() ? strings[at] : std::string(); break;
    }
}
constexpr size_t dataBytes[4] = {65536 / 8 + 1, 65536, 16384 * sizeof(Place), 1};

inline void __fastcall readWithout(uintptr_t self, uintptr_t, uintptr_t gff, Entry* root)
{
    State& s = take(self);
    std::vector<uint8_t> data[4];
    readBytes(gff, root, "ValBoolean", data[0], dataBytes[0]);
    readBytes(gff, root, "ValNumber", data[1], dataBytes[1]);
    readBytes(gff, root, "ValLocation", data[2], dataBytes[2]);
    const auto strings = readStrings(gff, root);
    std::vector<const Row*> order;                                 // such a save lists the values in the stock table's order
    for (const auto& r : s.rows) if (r.slot >= 0) order.push_back(&r);
    std::sort(order.begin(), order.end(), [](const Row* a, const Row* b) { return a->slot < b->slot; });
    size_t at[4]{};
    for (const auto* r : order) put(s, *r, at[r->type]++, data[r->type], strings);
}
inline void __fastcall readWith(uintptr_t self, uintptr_t, uintptr_t gff, Entry* root)
{
    State& s = take(self);
    zeroStock(self);
    zeroValues(s);
    static const char* const lists[4] = {"CatBoolean", "CatNumber", "CatLocation", "CatString"};
    static const char* const fields[4] = {"ValBoolean", "ValNumber", "ValLocation", ""};
    for (int t = 0; t < 4; ++t) {
        std::vector<uint8_t> data;
        std::vector<std::string> strings;
        if (t == text) strings = readStrings(gff, root);
        else if (!readBytes(gff, root, fields[t], data, dataBytes[t])) continue;
        List cat{};
        if (!engine<int, List*, Entry*, const char*>(0x00718760, gff, &cat, root, lists[t])) continue;
        const uint32_t n = engine<uint32_t, List*>(0x00718810, gff, &cat);
        for (uint32_t i = 0; i < n; ++i) {
            Entry e{};
            int ok = 0;
            engine<int, Entry*, List*, uint32_t>(0x00718890, gff, &e, &cat, i);
            const std::string name = readText(gff, &e, "Name", ok);
            if (!ok || name.empty()) continue;
            int r = find(s, name.c_str());
            if (r < 0) {
                const Str v = view(name.c_str());
                if (add(self, &v, t) >= 0) r = find(s, name.c_str());
            }
            if (r >= 0 && s.rows[size_t(r)].type == t) put(s, s.rows[size_t(r)], i, data, strings);
        }
    }
}

// FindIdentifierIndex keeps its first 9 bytes (the console checks them): this runs from 0x006545b9 inside its frame.
__declspec(naked) inline void findStub()
{
    __asm {
        mov edx, dword ptr [ebp + 8]
        mov ecx, dword ptr [ebp - 12]
        call findName
        mov esp, ebp
        pop ebp
        ret 4
    }
}

struct Site { uintptr_t at; uint8_t before[8]; const void* to; };

inline const char* install()
{
    if (installed) return reason;
    static const Site sites[] = {
        {0x00653d40, {0x55,0x8b,0xec,0x51,0x89,0x4d,0xfc,0x68}, reinterpret_cast<const void*>(&initialize)},
        {0x00653dd0, {0x55,0x8b,0xec,0x51,0x89,0x4d,0xfc,0x6a}, reinterpret_cast<const void*>(&clearValues)},
        {0x00654430, {0x55,0x8b,0xec,0x83,0xec,0x08,0x89,0x4d}, reinterpret_cast<const void*>(&addBoolean)},
        {0x00654490, {0x55,0x8b,0xec,0x83,0xec,0x08,0x89,0x4d}, reinterpret_cast<const void*>(&addNumber)},
        {0x006544f0, {0x55,0x8b,0xec,0x83,0xec,0x08,0x89,0x4d}, reinterpret_cast<const void*>(&addLocation)},
        {0x00654550, {0x55,0x8b,0xec,0x83,0xec,0x08,0x89,0x4d}, reinterpret_cast<const void*>(&addText)},
        {0x006545b9, {0x8b,0x45,0x08,0x50,0x8b,0x4d,0xf4,0xe8}, reinterpret_cast<const void*>(&findStub)},
        {0x00654740, {0x55,0x8b,0xec,0x6a,0xff,0x68,0x00,0x8e}, reinterpret_cast<const void*>(&getBoolean)},
        {0x00654860, {0x55,0x8b,0xec,0x6a,0xff,0x68,0x00,0x8e}, reinterpret_cast<const void*>(&getNumber)},
        {0x00654970, {0x55,0x8b,0xec,0x6a,0xff,0x68,0x00,0x8e}, reinterpret_cast<const void*>(&getLocation)},
        {0x00654aa0, {0x55,0x8b,0xec,0x6a,0xff,0x68,0x00,0x8e}, reinterpret_cast<const void*>(&getText)},
        {0x00654bb0, {0x55,0x8b,0xec,0x6a,0xff,0x68,0x00,0x8e}, reinterpret_cast<const void*>(&setBoolean)},
        {0x00654cc0, {0x55,0x8b,0xec,0x6a,0xff,0x68,0x00,0x8e}, reinterpret_cast<const void*>(&setNumber)},
        {0x00654dd0, {0x55,0x8b,0xec,0x6a,0xff,0x68,0xd0,0x8d}, reinterpret_cast<const void*>(&setLocation)},
        {0x00654f00, {0x55,0x8b,0xec,0x6a,0xff,0x68,0x00,0x8e}, reinterpret_cast<const void*>(&setText)},
        {0x00655010, {0x55,0x8b,0xec,0x6a,0xff,0x68,0x99,0x8e}, reinterpret_cast<const void*>(&writeTable)},
        {0x00655690, {0x55,0x8b,0xec,0x6a,0xff,0x68,0x12,0x8f}, reinterpret_cast<const void*>(&readWithout)},
        {0x00655b00, {0x55,0x8b,0xec,0x6a,0xff,0x68,0x11,0x90}, reinterpret_cast<const void*>(&readWith)},
    };
    constexpr int count = int(sizeof sites / sizeof sites[0]);
    __try {
        for (const auto& s : sites)
            if (std::memcmp(reinterpret_cast<const void*>(s.at), s.before, 8)) return reason = "bytes_differ";
    } __except (EXCEPTION_EXECUTE_HANDLER) { return reason = "unreadable"; }
    DWORD old[count]{};
    for (int i = 0; i < count; ++i)
        if (!VirtualProtect(reinterpret_cast<void*>(sites[i].at), 5, PAGE_EXECUTE_READWRITE, &old[i])) {
            while (--i >= 0) { DWORD d; VirtualProtect(reinterpret_cast<void*>(sites[i].at), 5, old[i], &d); }
            return reason = "protect_failed";
        }
    for (int i = 0; i < count; ++i) {
        uint8_t jump[5] = {0xe9};
        const uint32_t rel = uint32_t(reinterpret_cast<uintptr_t>(sites[i].to) - (sites[i].at + 5));
        std::memcpy(jump + 1, &rel, 4);
        std::memcpy(reinterpret_cast<void*>(sites[i].at), jump, 5);
    }
    for (int i = count - 1; i >= 0; --i) { DWORD d; VirtualProtect(reinterpret_cast<void*>(sites[i].at), 5, old[i], &d); }
    FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(0x00653d00), 0x2a00);
    installed = true;
    return reason = "ok";
}

// Game thread, once. Rows dropped before the patch (catalogue already read) are added: reading the catalogue again skips known names.
inline void complete(int (&out)[4])
{
    out[0] = out[1] = out[2] = out[3] = -1;
    if (!installed) return;
    const auto app = *reinterpret_cast<uintptr_t*>(0x00a1b4a4);
    const auto wrapper = app ? *reinterpret_cast<uintptr_t*>(app + 8) : 0;
    const auto server = wrapper ? *reinterpret_cast<uintptr_t*>(wrapper + 4) : 0;
    if (!server) return;
    State& s = take(server + 0x100fc);
    if (s.count[number] == 1000 || s.count[boolean] == 900 || s.count[location] == 100 || s.count[text] == 5)
        engine<int>(0x005315a0, server);
    for (int i = 0; i < 4; ++i) out[i] = s.count[i];
}

} // namespace kja_varlimit
