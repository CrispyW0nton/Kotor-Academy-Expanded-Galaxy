// Project-owned module-table I/O. 2.0-only.
#pragma once
#ifndef KJA_MODULE_TABLE_JKATABLE01_V001_INCLUDED
#define KJA_MODULE_TABLE_JKATABLE01_V001_INCLUDED
#include <cstdio>
#include <string>
#include <new>
namespace kja_table01 {
static const size_t MaxBytes = 1024u * 1024u;
static const size_t MaxIdentities = 1024u;
inline bool valid_text(const std::string& text) {
    return !text.empty() && text.size() <= MaxBytes && text.find('\0') == std::string::npos;
}
// FILE is caller-owned. Nothing from a refused read is exposed to a parser. Seek/length errors, short reads, growth,
// embedded NUL and allocation failure refuse.
inline bool read_stream(FILE* file, std::string& out) {
    out.clear();
    if (!file || std::fseek(file, 0, SEEK_END) != 0) return false;
    const long length = std::ftell(file);
    if (length <= 0 || static_cast<unsigned long>(length) > MaxBytes || std::fseek(file, 0, SEEK_SET) != 0)
        return false;
    try {
        std::string candidate(static_cast<size_t>(length), '\0');
        if (std::fread(&candidate[0], 1, candidate.size(), file) != candidate.size() || std::fgetc(file) != EOF ||
            std::ferror(file) || !valid_text(candidate))
            return false;
        out.swap(candidate);
        return true;
    } catch (const std::bad_alloc&) {
        return false;
    }
}
inline bool read_path(const char* path, std::string& out) {
    out.clear();
    if (!path || !*path) return false;
    FILE* file = nullptr;
#ifdef _WIN32
    if (fopen_s(&file, path, "rb") || !file) return false;
#else
    file = std::fopen(path, "rb");
    if (!file) return false;
#endif
    const bool ok = read_stream(file, out);
    const bool closed = std::fclose(file) == 0;
    if (!ok || !closed) {
        out.clear();
        return false;
    }
    return true;
}
#ifdef _WIN32
inline bool read_path(const wchar_t* path, std::string& out) {
    out.clear();
    if (!path || !*path) return false;
    FILE* file = nullptr;
    if (_wfopen_s(&file, path, L"rb") || !file) return false;
    const bool ok = read_stream(file, out);
    const bool closed = std::fclose(file) == 0;
    if (!ok || !closed) {
        out.clear();
        return false;
    }
    return true;
}
#endif
} // namespace kja_table01

#endif
