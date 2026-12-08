#include "spawnui02_art_sources_v002.h"
// Windows event + one below-normal worker. The draw function never opens/reads/decodes a file.
SRWLOCK su02_lock = SRWLOCK_INIT;
HANDLE su02_event = nullptr, su02_worker = nullptr;
volatile LONG su02_stop = 0;
std::deque<int> su02_jobs;
std::map<int, kja_su02_pixels::Image> su02_ready;
std::vector<int> su02_requested;
std::wstring su02_root;
unsigned su02_cache_generation = 0;
bool su02_read_range(const std::wstring& path, unsigned offset, unsigned size, std::string& out, bool exact = false) {
    if (!size || size > 18 + 2048 * 2048 * 4) return false;
    HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER n{}, length{};
    n.QuadPart = offset;
    DWORD got = 0;
    bool ok = (!exact || (GetFileSizeEx(f, &length) && length.QuadPart == static_cast<LONGLONG>(offset) + size)) &&
              SetFilePointerEx(f, n, nullptr, FILE_BEGIN) != 0;
    if (ok) {
        out.resize(size);
        ok = ReadFile(f, &out[0], size, &got, nullptr) && got == size;
    }
    CloseHandle(f);
    if (!ok) out.clear();
    return ok;
}
// SPAWNUI03 writes a fixed 1024 by 1024 BGRA, top-origin, uncompressed atlas.
bool su02_decode_atlas(const std::string& raw, kja_su02_pixels::Image& image) {
    if (raw.size() != 18 + 1024 * 1024 * 4) return false;
    const auto* p = reinterpret_cast<const unsigned char*>(raw.data());
    return !p[0] && !p[1] && p[2] == 2 && p[12] == 0 && p[13] == 4 && p[14] == 0 && p[15] == 4 && p[16] == 32 &&
           p[17] == 0x28 && kja_su02_pixels::decode(raw, 3, image);
}
bool console363_icon_tile(int tile, kja_su02_pixels::Image& image) {
    const int page = tile / 1024, cell = tile % 1024;
    wchar_t leaf[100]{};
    swprintf_s(leaf, L"\\data\\kja_console_icons_v001_%u.tga", unsigned(page));
    std::ifstream file(std::filesystem::path(su02_root + leaf), std::ios::binary);
    unsigned char h[18]{};
    if (!file.read(reinterpret_cast<char*>(h), 18) || h[0] || h[1] || h[2] != 2 || h[12] != 0 || h[13] != 8 ||
        h[14] != 0 || h[15] != 8 || h[16] != 32 || h[17] != 0x28)
        return false;
    image.w = image.h = 64;
    image.rgba.resize(64 * 64 * 4);
    for (int y = 0; y < 64; ++y) {
        auto* dst = image.rgba.data() + y * 64 * 4;
        file.seekg(18 + ((cell / 32 * 64 + y) * 2048 + cell % 32 * 64) * 4);
        if (!file.read(reinterpret_cast<char*>(dst), 256)) return false;
        for (int x = 0; x < 256; x += 4) std::swap(dst[x], dst[x + 2]);
    }
    return true;
}

// The full thumbnail set (kja_spawnui02_thumbnails_v001_<page>.tga: 1024 x 1024 BGRA, top-origin, 8 x 8 cells of 128
// px; installed in both games) was on disk but only a three-row index was read. One cell is cut out per texture, on the
// worker: 64 px for the list rows, 128 px for the selected NPC. Code = page * 64 + cell, + thumbs50_tiles for the
// full-size cut.
constexpr int thumbs50_base = 40000, thumbs50_tiles = 8192;
bool thumbs50_tile(int code, kja_su02_pixels::Image& image) {
    const bool full = code >= thumbs50_tiles;
    const int tile = code % thumbs50_tiles, page = tile / 64, cell = tile % 64;
    wchar_t leaf[100]{};
    swprintf_s(leaf, L"\\data\\kja_spawnui02_thumbnails_v001_%u.tga", unsigned(page));
    std::ifstream file(std::filesystem::path(su02_root + leaf), std::ios::binary);
    unsigned char h[18]{};
    if (!file.read(reinterpret_cast<char*>(h), 18) || h[0] || h[1] || h[2] != 2 || h[12] != 0 || h[13] != 4 ||
        h[14] != 0 || h[15] != 4 || h[16] != 32 || h[17] != 0x28)
        return false;
    std::vector<unsigned char> cut(128 * 128 * 4);
    for (int y = 0; y < 128; ++y) {
        file.seekg(18 + std::streamoff((cell / 8 * 128 + y) * 1024 + cell % 8 * 128) * 4);
        if (!file.read(reinterpret_cast<char*>(cut.data() + y * 512), 512)) return false;
    }
    const int side = full ? 128 : 64;
    image.w = image.h = side;
    image.rgba.resize(size_t(side) * side * 4);
    for (int y = 0; y < side; ++y)
        for (int x = 0; x < side; ++x) {
            auto* dst = image.rgba.data() + (y * side + x) * 4;
            if (full) {
                const auto* s = cut.data() + (y * 128 + x) * 4;
                dst[0] = s[2];
                dst[1] = s[1];
                dst[2] = s[0];
            } else {
                const auto* a = cut.data() + (y * 2 * 128 + x * 2) * 4;
                const auto* b = a + 512;
                dst[0] = static_cast<unsigned char>((a[2] + a[6] + b[2] + b[6] + 2) / 4);
                dst[1] = static_cast<unsigned char>((a[1] + a[5] + b[1] + b[5] + 2) / 4);
                dst[2] = static_cast<unsigned char>((a[0] + a[4] + b[0] + b[4] + 2) / 4);
            }
            dst[3] = 255;
        }
    return true;
}
DWORD WINAPI su02_load_worker(void*) {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    while (!InterlockedCompareExchange(&su02_stop, 0, 0)) {
        WaitForSingleObject(su02_event, 1000);
        if (InterlockedCompareExchange(&su02_stop, 0, 0)) break;
        int id = INT_MAX;
        unsigned generation = 0;
        AcquireSRWLockExclusive(&su02_lock);
        if (!su02_jobs.empty() && su02_ready.size() < 12) {
            id = su02_jobs.front();
            su02_jobs.pop_front();
            generation = su02_cache_generation;
        }
        ReleaseSRWLockExclusive(&su02_lock);
        if (id == INT_MAX) continue;
        std::string raw;
        kja_su02_pixels::Image image;
        bool ok = false;
        if (id < 0 && size_t(-id - 1) < std::size(kja_su02_art::sources)) {
            const auto& a = kja_su02_art::sources[size_t(-id - 1)];
            if (su02_read_range(su02_root + L"\\..\\" + a.path, a.offset, a.size, raw)) {
                uint64_t h = 14695981039346656037ull;
                for (unsigned char c : raw) h = (h ^ c) * 1099511628211ull;
                ok = h == a.hash && kja_su02_pixels::decode(raw, a.type, image);
            }
        } else if (id >= 128 && id < 128 + 32 * 1024) {
            ok = console363_icon_tile(id - 128, image);
        } else if (id >= thumbs50_base && id < thumbs50_base + 2 * thumbs50_tiles) {
            ok = thumbs50_tile(id - thumbs50_base, image);
        } else if (id >= 0 && id < 128) {
            wchar_t name[100]{};
            swprintf_s(name, L"\\data\\kja_spawnui03_k2_v001_%u.tga", unsigned(id));
            ok = su02_read_range(su02_root + name, 0, 18 + 1024 * 1024 * 4, raw, true) && su02_decode_atlas(raw, image);
        }
        if (!ok) image = {};
        AcquireSRWLockExclusive(&su02_lock);
        if (generation == su02_cache_generation) su02_ready.emplace(id, std::move(image));
        ReleaseSRWLockExclusive(&su02_lock);
        SetEvent(su02_event);
    }
    return 0;
}
void su02_start() {
    if (su02_worker || !spawnui02) return;
    su02_root = directory;
    su02_event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (!su02_event) return;
    // A process-lifetime bridge worker may not outlive its DLL code during a third-party unload.
    HMODULE pin = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                            reinterpret_cast<LPCWSTR>(&su02_load_worker), &pin)) {
        CloseHandle(su02_event);
        su02_event = nullptr;
        return;
    }
    su02_worker = CreateThread(nullptr, 0, su02_load_worker, nullptr, 0, nullptr);
    if (!su02_worker) {
        CloseHandle(su02_event);
        su02_event = nullptr;
        return;
    }
    log("SPAWNUI02 cache worker_started cpu_ready_bound=12 gpu_page_bound=8 io=worker_only art_source=player_install");
}
void su02_request(int id) {
    if (id < -int(std::size(kja_su02_art::sources)) ||
        (id >= 128 + 32 * 1024 && (id < thumbs50_base || id >= thumbs50_base + 2 * thumbs50_tiles)) || !su02_event ||
        !TryAcquireSRWLockExclusive(&su02_lock))
        return;
    if (std::find(su02_requested.begin(), su02_requested.end(), id) == su02_requested.end() && su02_jobs.size() < 16) {
        su02_jobs.push_back(id);
        su02_requested.push_back(id);
        SetEvent(su02_event);
    }
    ReleaseSRWLockExclusive(&su02_lock);
}
struct Su02Texture {
    int id = INT_MAX;
    GLuint texture = 0;
    int w = 0, h = 0;
    uint64_t used = 0, retry_after = 0;
};
std::vector<Su02Texture> su02_textures;
HGLRC su02_context = nullptr;
uint64_t su02_clock = 0;
std::array<kja_su02_pixels::Glyph, 256> su02_glyphs{};
bool su02_font_ready = false;
void spawnui02_shutdown() {
    const auto ctx = wglGetCurrentContext();
    if (ctx && ctx == su02_context)
        for (auto& t : su02_textures)
            if (t.texture) {
                gridleak_texture(t.texture, ctx, 4, t.w, t.h);
                glDeleteTextures(1, &t.texture);
            }
    su02_textures.clear();
    su02_context = nullptr;
    su02_font_ready = false;
    // Re-queue textures after context recreation; retain the existing IO worker.
    AcquireSRWLockExclusive(&su02_lock);
    ++su02_cache_generation;
    su02_requested.clear();
    su02_ready.clear();
    su02_jobs.clear();
    ReleaseSRWLockExclusive(&su02_lock);
}
void spawnui02_gl_service() {
    if (!spawnui02) return;
    auto ctx = wglGetCurrentContext();
    if (!ctx) return;
    su02_start();
    if (!su02_worker) return;
    if (ctx != su02_context) {
        spawnui02_shutdown();
        su02_context = ctx;
        if (spawnui02_skin) {
            AcquireSRWLockExclusive(&su02_lock);
            for (size_t i = 0; i < std::size(kja_su02_art::sources); ++i) {
                su02_jobs.push_back(-int(i) - 1);
                su02_requested.push_back(-int(i) - 1);
            }
            ReleaseSRWLockExclusive(&su02_lock);
            SetEvent(su02_event);
        }
    }
    if (!TryAcquireSRWLockExclusive(&su02_lock)) return;
    // Predraw owns the texture vector. Expire a negative entry before drawing, then let the next actual request enqueue
    // its ordinary verified load.
    const auto now = GetTickCount64();
    for (auto it = su02_textures.begin(); it != su02_textures.end(); ++it) {
        if (it->texture || !it->retry_after || now < it->retry_after) continue;
        const int gone = it->id;
        su02_requested.erase(std::remove(su02_requested.begin(), su02_requested.end(), gone), su02_requested.end());
        su02_textures.erase(it);
        break;
    }
    int id = INT_MAX;
    kja_su02_pixels::Image image;
    if (!su02_ready.empty()) {
        auto it = su02_ready.begin();
        id = it->first;
        image = std::move(it->second);
        su02_ready.erase(it);
    }
    ReleaseSRWLockExclusive(&su02_lock);
    SetEvent(su02_event);
    if (id == INT_MAX) return;
    if (id >= 0) {
        const bool cut = id >= 128;
        unsigned pages = 0;
        for (const auto& t : su02_textures)
            pages +=
                t.id >= 0 && (t.id >= 128) == cut; // Whole atlas pages (8) and cut-out cells (192) are bounded apart
        if (pages >= (cut ? 192u : 8u)) {
            auto oldest = su02_textures.end();
            for (auto i = su02_textures.begin(); i != su02_textures.end(); ++i)
                if (i->id >= 0 && (i->id >= 128) == cut && (oldest == su02_textures.end() || i->used < oldest->used))
                    oldest = i;
            if (oldest != su02_textures.end()) {
                int gone = oldest->id;
                if (oldest->texture) {
                    gridleak_texture(oldest->texture, ctx, 4, oldest->w, oldest->h);
                    glDeleteTextures(1, &oldest->texture);
                }
                su02_textures.erase(oldest);
                AcquireSRWLockExclusive(&su02_lock);
                su02_requested.erase(std::remove(su02_requested.begin(), su02_requested.end(), gone),
                                     su02_requested.end());
                ReleaseSRWLockExclusive(&su02_lock);
            }
        }
    }
    if (!image.valid()) {
        log("SPAWNUI02 cache page=%d state=labelled_placeholder reason=missing_invalid_or_hash_mismatch", id);
        su02_textures.push_back({id, 0, 0, 0, ++su02_clock, GetTickCount64() + 5000});
        return;
    }
    GLint limit = 0;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &limit);
    Su02Texture t{id, 0, image.w, image.h, ++su02_clock};
    if (image.w <= limit && image.h <= limit) glGenTextures(1, &t.texture);
    if (!t.texture) {
        t.retry_after = GetTickCount64() + 5000;
        su02_textures.push_back(t);
        return;
    }
    gridleak_texture(t.texture, ctx, 1, t.w, t.h);
    glBindTexture(GL_TEXTURE_2D, t.texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    glPixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
    glPixelStorei(GL_UNPACK_SKIP_ROWS, 0);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, t.w, t.h, 0, GL_RGBA, GL_UNSIGNED_BYTE, image.rgba.data());
    const auto error = glGetError();
    glBindTexture(GL_TEXTURE_2D, 0);
    glDisable(GL_TEXTURE_2D);
    if (error != GL_NO_ERROR) {
        gridleak_texture(t.texture, ctx, 4, t.w, t.h);
        glDeleteTextures(1, &t.texture);
        t.texture = 0;
        t.retry_after = GetTickCount64() + 5000;
        su02_textures.push_back(t);
        log("SPAWNUI02 cache page=%d state=labelled_placeholder upload_error=%u", id, unsigned(error));
        return;
    }
    gridleak_texture(t.texture, ctx, 2, t.w, t.h);
    if (id < 0 && !strcmp(kja_su02_art::sources[size_t(-id - 1)].name, "dialogfont16x16"))
        su02_font_ready = kja_su02_pixels::glyphs(image.txi, su02_glyphs);
    su02_textures.push_back(t);
    static unsigned cells_logged = 0;
    if (id < 128 || cells_logged++ < 6)
        log("SPAWNUI02 cache page=%d uploaded=%dx%d phase=guarded_predraw upload_budget=one_per_frame", id, t.w, t.h);
}
Su02Texture* su02_texture(int id) {
    for (auto& t : su02_textures)
        if (t.id == id) {
            t.used = ++su02_clock;
            return &t;
        }
    su02_request(id);
    return nullptr;
}
int su02_art_id(const char* name) {
    for (size_t i = 0; i < std::size(kja_su02_art::sources); ++i)
        if (!strcmp(name, kja_su02_art::sources[i].name)) return -int(i) - 1;
    return INT_MAX;
}
void su02_quad(GLuint tex, const kja_console02::Rect& r, float u, float v, float right, float bottom, float red = 1,
               float green = 1, float blue = 1) {
    if (!tex) return;
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, tex);
    glColor4f(red, green, blue, 1);
    glBegin(GL_QUADS);
    glTexCoord2f(u, bottom);
    glVertex2f(r.x, r.y);
    glTexCoord2f(right, bottom);
    glVertex2f(r.x + r.w, r.y);
    glTexCoord2f(right, v);
    glVertex2f(r.x + r.w, r.y + r.h);
    glTexCoord2f(u, v);
    glVertex2f(r.x, r.y + r.h);
    glEnd();
    glBindTexture(GL_TEXTURE_2D, 0);
    glDisable(GL_TEXTURE_2D);
}
void su02_art(const char* name, const kja_console02::Rect& r, float red = 1, float green = 1, float blue = 1) {
    auto* t = su02_texture(su02_art_id(name));
    if (t) su02_quad(t->texture, r, 0, 0, 1, 1, red, green, blue);
}
const char* spawnui02_thumbnail(const char* utc, float x, float y, float side) {
    if (!spawnui_thumbnails) return "NO PREVIEW";
    const auto i = spawnui_images.find(utc);
    if (i == spawnui_images.end()) return "NO PREVIEW";
    if (i->second.set == 1) { // A cell of the full set, cut out as its own small texture
        const int tile = i->second.page * 64 + i->second.cell;
        const Su02Texture* lite = su02_texture(thumbs50_base + tile);
        const Su02Texture* whole = side > 100 ? su02_texture(thumbs50_base + thumbs50_tiles + tile) : nullptr;
        const Su02Texture* shown = whole && whole->texture ? whole : lite;
        if (!shown) return su02_worker ? "LOADING" : "UNAVAILABLE";
        if (!shown->texture) return "UNAVAILABLE";
        su02_quad(shown->texture, {x, y, side, side}, 0, 0, 1, 1);
        return nullptr;
    }
    const auto* t = su02_texture(i->second.page);
    if (!t) return su02_worker ? "LOADING" : "UNAVAILABLE";
    if (!t->texture) return "UNAVAILABLE";
    const float u = float(i->second.cell % 8) / 8.f, v = float(i->second.cell / 8) / 8.f, a = .5f / 1024.f,
                z = 1.f / 8.f - a;
    su02_quad(t->texture, {x, y, side, side}, u + a, v + a, u + z, v + z);
    return nullptr;
}
bool spawnui02_thumbnail_similar(const char* utc) {
    const auto i = spawnui_images.find(utc);
    return i != spawnui_images.end() && i->second.similar;
}
