//  GPL-2.0-only, like OpenJK. Own only this separate presentation-event mapping.
#pragma once
#include "kja_draw_core_GUNSL01_v001.h"
#include <windows.h>
#include <cstring>
namespace kja_gunslinger {
inline bool mapping_name(char (&name)[128]) {
    strcpy_s(name, "Local\\EGTEST01_v002.KotorJABridge.draw.v1");
    char suffix[48]{};
    const auto n = GetEnvironmentVariableA("KJA_TEST_SHM_SUFFIX", suffix, sizeof(suffix));
    if (!n) return true;
    if (n >= sizeof(suffix)) return false;
    for (DWORD i = 0; i < n; ++i)
        if (!((suffix[i] >= 'a' && suffix[i] <= 'z') || (suffix[i] >= 'A' && suffix[i] <= 'Z') ||
              (suffix[i] >= '0' && suffix[i] <= '9') || suffix[i] == '_'))
            return false;
    strcat_s(name, ".");
    strcat_s(name, suffix);
    return true;
}
class DrawChannel {
    HANDLE handle_ = nullptr;
    DrawEvent* data_ = nullptr;
    bool writer_ = false;
    uint64_t retry_ = 0;

public:
    DrawChannel() = default;
    DrawChannel(const DrawChannel&) = delete;
    DrawChannel& operator=(const DrawChannel&) = delete;
    ~DrawChannel() { close(); }
    void close() {
        if (data_) UnmapViewOfFile(data_);
        if (handle_) CloseHandle(handle_);
        data_ = nullptr;
        handle_ = nullptr;
        writer_ = false;
        retry_ = 0;
    }
    bool open(bool writer, uint64_t ms) {
        if (data_) return writer_ == writer;
        if (ms < retry_) return false;
        retry_ = ms + 250;
        char name[128]{};
        if (!mapping_name(name)) return false;
        auto h = writer ? CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(DrawEvent), name)
                        : OpenFileMappingA(FILE_MAP_READ, FALSE, name);
        if (!h) return false;
        auto* p = static_cast<DrawEvent*>(
            MapViewOfFile(h, writer ? FILE_MAP_ALL_ACCESS : FILE_MAP_READ, 0, 0, sizeof(DrawEvent)));
        if (!p) {
            CloseHandle(h);
            return false;
        }
        handle_ = h;
        data_ = p;
        writer_ = writer;
        switch08::ipc::adopt(handle_, data_, writer ? FILE_MAP_ALL_ACCESS : FILE_MAP_READ, 0, 0, sizeof(DrawEvent),
                             "GUNSL01 stable members", [this, writer] {
                                 retry_ = 0;
                                 return open(writer, GetTickCount64());
                             });
        return true;
    }
    bool read(DrawEvent& out) const {
        if (!data_) return false;
        for (int i = 0; i < 8; ++i) {
            auto s = static_cast<volatile DrawEvent*>(data_)->seq;
            MemoryBarrier();
            if (s & 1) continue;
            std::memcpy(&out, data_, sizeof(out));
            MemoryBarrier();
            if (s == static_cast<volatile DrawEvent*>(data_)->seq && s == out.seq) return true;
        }
        return false;
    }
    bool write(const DrawEvent& e) {
        if (!data_ || !writer_) return false;
        auto s = static_cast<volatile DrawEvent*>(data_)->seq;
        if (s & 1) ++s;
        InterlockedExchange(reinterpret_cast<volatile LONG*>(&data_->seq), LONG(s + 1));
        std::memcpy(reinterpret_cast<char*>(data_) + 4, reinterpret_cast<const char*>(&e) + 4, sizeof(e) - 4);
        InterlockedExchange(reinterpret_cast<volatile LONG*>(&data_->seq), LONG(s + 2));
        return true;
    }
};
}
