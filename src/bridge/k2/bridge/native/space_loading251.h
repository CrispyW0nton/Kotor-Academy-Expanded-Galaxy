//  SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <windows.h>
#include <GL/gl.h>
#include <algorithm>
#include <atomic>
#include <cstring>
#include <filesystem>
#include <memory>
#include <thread>
#include <vector>

namespace kja::space_window251 {
namespace fs = std::filesystem;

struct LoadingArt {
    std::atomic<bool> ready{false};
    int width{}, height{};
    bool frame{}; // The picture has the empty bar frame
    std::vector<BYTE> pixels;
};

inline bool readLoadingArt(const fs::path& path, LoadingArt& art) {
    const auto file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                                  FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    struct File {
        HANDLE value;
        ~File() { CloseHandle(value); }
    } guard{file};
    BY_HANDLE_FILE_INFORMATION info{};
    DWORD header[3]{}, count{};
    if (!GetFileInformationByHandle(file, &info) ||
        (info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) || info.nFileSizeHigh ||
        !ReadFile(file, header, sizeof(header), &count, nullptr) || count != sizeof(header) ||
        header[0] != 0x314c534b || !header[1] || !header[2] || header[1] > 2048 || header[2] > 1152)
        return false;
    const auto bytes = header[1] * header[2] * 4;
    if (info.nFileSizeLow != sizeof(header) + bytes) return false;
    art.pixels.resize(bytes);
    if (!ReadFile(file, art.pixels.data(), bytes, &count, nullptr) || count != bytes) {
        art.pixels.clear();
        return false;
    }
    art.width = static_cast<int>(header[1]);
    art.height = static_cast<int>(header[2]);
    return true;
}

inline HWND loadingWindow{};
inline std::shared_ptr<LoadingArt> loadingArt;
inline HGLRC loadingContext{};
inline GLuint loadingTexture{};
inline bool newLoadingArt{};
struct LoadingTile {
    GLuint texture;
    int x, y, width, height, storageW, storageH;
};
inline std::vector<LoadingTile> loadingTiles;

// Old Windows OpenGL drivers only accept power-of-two textures and may cap them at 1024. A one-texel copy of the
// adjacent image around each tile preserves bilinear samples at the join.
inline int enclosingPowerOfTwo(int size) {
    int result = 1;
    while (result < size) result *= 2;
    return result;
}

inline void uploadLoadingTiles(const LoadingArt& art, int limit) {
    int size = 1;
    while (size <= limit / 2 && size < 2048) size *= 2;
    if (size < 4) return;
    for (int y = 0; y < art.height; y += size - 2) {
        for (int x = 0; x < art.width; x += size - 2) {
            const int w = std::min(size - 2, art.width - x), h = std::min(size - 2, art.height - y);
            LoadingTile tile{0, x, y, w, h, enclosingPowerOfTwo(w + 2), enclosingPowerOfTwo(h + 2)};
            std::vector<BYTE> pixels(size_t(tile.storageW) * tile.storageH * 4);
            for (int row = -1; row <= h; ++row) {
                const int sourceY = std::clamp(y + row, 0, art.height - 1);
                const BYTE* src = art.pixels.data() + size_t(sourceY * art.width) * 4;
                BYTE* dst = pixels.data() + size_t((row + 1) * tile.storageW) * 4;
                std::memcpy(dst, src + std::max(0, x - 1) * 4, 4);
                std::memcpy(dst + 4, src + x * 4, size_t(w) * 4);
                std::memcpy(dst + 4 + w * 4, src + std::min(x + w, art.width - 1) * 4, 4);
            }
            glGenTextures(1, &tile.texture);
            glBindTexture(GL_TEXTURE_2D, tile.texture);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, tile.storageW, tile.storageH, 0, GL_RGBA, GL_UNSIGNED_BYTE,
                         pixels.data());
            loadingTiles.push_back(tile);
        }
    }
    if (!loadingTiles.empty()) loadingTexture = loadingTiles.front().texture;
}

inline HANDLE loadingProcess{}; // the flight program (owned by the peer), only while it loads
inline ULONGLONG loadingFrom{}, loadingBytes = 160000000, loadingMs = 14000;
inline float loadingShown{};
inline bool loadingShownOnce{}; // the last flight reached its first picture
inline std::string loadingMission;
inline std::wstring loadingStats() {
    HMODULE self{};
    wchar_t path[MAX_PATH]{};
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            reinterpret_cast<LPCWSTR>(&loadingMission), &self) ||
        !GetModuleFileNameW(self, path, MAX_PATH))
        return {};
    std::wstring p(path);
    const auto cut = p.find_last_of(L"\\/");
    return cut == std::wstring::npos ? std::wstring{} : p.substr(0, cut) + L"\\kja_space_load_v001.txt";
}
inline void loadingExpect(const char* mission) {
    loadingMission = mission;
    loadingFrom = GetTickCount64();
    loadingShown = 0;
    loadingBytes = 160000000;
    loadingMs = 14000;
    const auto file = loadingStats();
    const std::wstring key(loadingMission.begin(), loadingMission.end());
    const auto mb = file.empty() ? 0 : GetPrivateProfileIntW(L"bytes", key.c_str(), 0, file.c_str());
    const auto ms = file.empty() ? 0 : GetPrivateProfileIntW(L"ms", key.c_str(), 0, file.c_str());
    if (mb > 0 && mb < 8192) loadingBytes = ULONGLONG(mb) << 20;
    if (ms > 500 && ms < 180000) loadingMs = ms;
}
inline ULONGLONG loadingRead() {
    IO_COUNTERS io{};
    return loadingProcess && GetProcessIoCounters(loadingProcess, &io) ? io.ReadTransferCount : 0;
}
// The first picture of the flight is up: remember how much and how long.
inline void loadingDone() {
    loadingShownOnce = true;
    if (loadingMission.empty() || !loadingFrom) return;
    const auto file = loadingStats();
    const std::wstring key(loadingMission.begin(), loadingMission.end());
    if (!file.empty()) {
        const auto bytes = loadingRead();
        if (bytes >> 20)
            WritePrivateProfileStringW(L"bytes", key.c_str(), std::to_wstring((bytes >> 20) + 1).c_str(), file.c_str());
        WritePrivateProfileStringW(L"ms", key.c_str(), std::to_wstring(GetTickCount64() - loadingFrom).c_str(),
                                   file.c_str());
    }
    loadingFrom = 0;
    loadingProcess = nullptr;
}
inline void drawLoadingBar(float x, float y, float w, float h, bool green) {
    if (!loadingFrom) return;
    const float read = std::min(1.f, float(double(loadingRead()) / double(std::max<ULONGLONG>(1, loadingBytes))));
    const float time = std::min(1.f, float(GetTickCount64() - loadingFrom) / float(std::max<ULONGLONG>(1, loadingMs)));
    loadingShown = std::max(loadingShown, std::min(.985f, .6f * read + .4f * time));
    const float x0 = x + w * .46f, x1 = x + w * .90f, y1 = y + h * (1 - .952f), y0 = y + h * (1 - .974f),
                fill = x0 + (x1 - x0) * loadingShown;
    glDisable(GL_TEXTURE_2D);
    glBegin(GL_QUADS);
    if (green)
        glColor4f(.06f, .55f, .36f, 1);
    else
        glColor4f(.03f, .42f, .70f, 1);
    glVertex2f(x0, y0);
    glVertex2f(fill, y0);
    if (green)
        glColor4f(.45f, 1.f, .75f, 1);
    else
        glColor4f(.40f, .85f, 1.f, 1);
    glVertex2f(fill, y1);
    glVertex2f(x0, y1);
    glEnd();
}

inline bool sameMission(const std::string& a, const std::string& b) {
    const auto cut = [](const std::string& s) {
        const auto i = s.find(".v1");
        return i == std::string::npos ? s : s.substr(0, i);
    };
    return cut(a) == cut(b);
}
inline void beginLoading(HWND window, const fs::path& directory, const char* mission) noexcept {
    // The same screen is already up since the checks began: keep its picture and its bar.
    const bool continued = window && window == loadingWindow && loadingFrom && sameMission(loadingMission, mission);
    if (continued && loadingArt && loadingArt->ready.load(std::memory_order_acquire) && !loadingArt->pixels.empty())
        return;
    loadingShownOnce = false;
    if (!continued) try {
            loadingExpect(mission);
        } catch (...) {}
    loadingWindow = window;
    newLoadingArt = true;
    try {
        auto art = std::make_shared<LoadingArt>();
        loadingArt = art;
        const std::string id(mission);
        RECT client{};
        GetClientRect(window, &client);
        const auto layout = client.right * 20 >= client.bottom * 31 ? ".wide.rgba" : ".classic.rgba";
        const auto specific = directory / (id + layout);
        // Newer pictures live beside the bridge (kja_space_load_v002), by mission and then by the mission without its
        // last part.
        fs::path own, ownFamily;
        if (auto stats = loadingStats(); !stats.empty()) {
            const auto folder = fs::path(stats).parent_path() / L"kja_space_load_v002";
            own = folder / (id + layout);
            const auto cut = id.find(".v1");
            if (cut != std::string::npos) ownFamily = folder / (id.substr(0, cut + 3) + layout);
        }
        const auto early = directory / (id.substr(0, 2) + ".early" + layout);
        const auto fallback = directory / L"default.rgba";
        ::kja::flight_win306::startWorker([art, specific, early, fallback, own, ownFamily] {
            try {
                art->frame = (!own.empty() && readLoadingArt(own, *art)) ||
                             (!ownFamily.empty() && readLoadingArt(ownFamily, *art));
                if (!art->frame && !readLoadingArt(specific, *art) && !readLoadingArt(early, *art))
                    readLoadingArt(fallback, *art);
            } catch (...) {
                art->pixels.clear();
            }
            art->ready.store(true, std::memory_order_release);
        });
    } catch (...) {
        loadingArt.reset();
    }
}

inline void endLoading(HWND window) {
    if (window != loadingWindow) return;
    loadingWindow = nullptr;
    loadingArt.reset();
}

inline bool loadingPass() {
    const auto ctx = wglGetCurrentContext();
    if (!ctx) return false;
    if (loadingTexture && (!loadingWindow || newLoadingArt || loadingContext != ctx)) {
        if (loadingContext == ctx) {
            if (loadingTiles.empty())
                glDeleteTextures(1, &loadingTexture);
            else
                for (const auto& tile : loadingTiles) glDeleteTextures(1, &tile.texture);
        }
        loadingTiles.clear();
        loadingTexture = 0;
    }
    static const auto current = flight_win306::api<decltype(&::wglGetCurrentDC)>(L"opengl32.dll", "wglGetCurrentDC");
    static const auto owner = flight_win306::api<decltype(&::WindowFromDC)>(L"user32.dll", "WindowFromDC");
    return loadingWindow && current && owner && owner(current()) == loadingWindow;
}

// Called with the game framebuffer bound and the existing overlay state saved.
inline void drawLoading(int width, int height) {
    newLoadingArt = false;
    glDisable(GL_BLEND);
    glDisable(GL_TEXTURE_2D);
    glColor4f(0.018f, 0.026f, 0.045f, 1.0f);
    glBegin(GL_QUADS);
    glVertex2f(0, 0);
    glVertex2f(float(width), 0);
    glVertex2f(float(width), float(height));
    glVertex2f(0, float(height));
    glEnd();
    if (loadingArt && loadingArt->ready.load(std::memory_order_acquire) && !loadingArt->pixels.empty()) {
        const auto& art = *loadingArt;
        glEnable(GL_TEXTURE_2D);
        if (!loadingTexture) {
            loadingContext = wglGetCurrentContext();
            glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
            glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
            glPixelStorei(GL_UNPACK_SKIP_ROWS, 0);
            glPixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
            GLint limit = 0;
            glGetIntegerv(GL_MAX_TEXTURE_SIZE, &limit);
            const auto version = reinterpret_cast<const char*>(glGetString(GL_VERSION));
            if (version && version[0] >= '2' && art.width <= limit && art.height <= limit) {
                glGenTextures(1, &loadingTexture);
                glBindTexture(GL_TEXTURE_2D, loadingTexture);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, 0x812F);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, 0x812F);
                glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, art.width, art.height, 0, GL_RGBA, GL_UNSIGNED_BYTE,
                             art.pixels.data());
            } else {
                uploadLoadingTiles(art, limit);
            }
        } else {
            glBindTexture(GL_TEXTURE_2D, loadingTexture);
        }
        const auto scale = std::min(float(width) / art.width, float(height) / art.height);
        const auto x = (width - art.width * scale) * 0.5f, y = (height - art.height * scale) * 0.5f;
        glColor4f(1, 1, 1, 1);
        glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE);
        if (!loadingTiles.empty()) {
            for (const auto& tile : loadingTiles) {
                const float l = x + tile.x * scale, r = x + (tile.x + tile.width) * scale;
                const float t = height - y - tile.y * scale, b = t - tile.height * scale;
                const float u = 1.f / tile.storageW, v = 1.f / tile.storageH;
                const float uEnd = (1 + tile.width) * u, vEnd = (1 + tile.height) * v;
                glBindTexture(GL_TEXTURE_2D, tile.texture);
                glBegin(GL_QUADS);
                glTexCoord2f(u, vEnd);
                glVertex2f(l, b);
                glTexCoord2f(uEnd, vEnd);
                glVertex2f(r, b);
                glTexCoord2f(uEnd, v);
                glVertex2f(r, t);
                glTexCoord2f(u, v);
                glVertex2f(l, t);
                glEnd();
            }
            glDisable(GL_TEXTURE_2D);
            if (art.frame)
                drawLoadingBar(x, y, art.width * scale, art.height * scale, loadingMission.rfind("k2", 0) == 0);
            return;
        }
        glBegin(GL_QUADS);
        glTexCoord2f(0, 1);
        glVertex2f(x, y);
        glTexCoord2f(1, 1);
        glVertex2f(width - x, y);
        glTexCoord2f(1, 0);
        glVertex2f(width - x, height - y);
        glTexCoord2f(0, 0);
        glVertex2f(x, height - y);
        glEnd();
        glDisable(GL_TEXTURE_2D);
        if (art.frame) drawLoadingBar(x, y, art.width * scale, art.height * scale, loadingMission.rfind("k2", 0) == 0);
    }
}
}
