#pragma once
#include <windows.h>
#include <gl/GL.h>
#include <algorithm>
#include <cstring>
#include <cstdint>
#include <cmath>
#include <vector>
#pragma comment(lib, "opengl32.lib")
#pragma comment(lib, "gdi32.lib")
// HUD02's existing main Render callback calls this after its native draw. Own only GL textures/GDI objects; no native
// GUI object is allocated, cloned or mutated. Live finding: wglUseFontBitmaps + glCallLists drew nothing in K2's
// context (the old fading wheel text never showed), so every label is rendered by GDI into a small RGBA texture and
// drawn as a textured quad.
namespace kja_wheel_text {
struct IconFrame {
    uint32_t ids[3];
    float x[3], y, size[3], alpha[3];
    float width, height, clip_x, clip_y, clip_w, clip_h;
};
inline void (*draw_native_icons)(uintptr_t, float, const IconFrame&) = nullptr;
inline char text[256]{};
inline bool enabled = false, castable = false;
inline uint64_t changed = 0;
inline unsigned fade_ms = 1200;
inline char prev_name[96]{}, next_name[96]{}, note[64]{};
inline int dir = 0;
inline uint64_t slide_ms = 0;
inline uint32_t prev_id = 0xffffffffu, cur_id = 0xffffffffu, next_id = 0xffffffffu;
inline wchar_t icon_dir[MAX_PATH]{}; // the patches folder + kja_force_icons, with a trailing separator
// Icons from tools/build_force_icons_v001.py (spells.2da iconresref via the installed game's resource order). A key now
// resolves to candidate file STEMS through `stems` (bridge: kja_force02::icon_stems; tools/build_droid_icons_v001.py
// writes r_<native icon resref>.rgba with the same conversion). Without the hook - and for every learned power with it
// - the only stem is "<id>", exactly as before. Textures are cached per stem (+ GL context), so keys renumbered on a
// control switch reuse the same texture; a cached miss falls through to the next stem.
struct IconStem {
    wchar_t s[40]{};
};
inline int (*stems)(uint32_t, IconStem*, int) = nullptr;
inline void (*report)(const char*) = nullptr; // One line per droid-entry stem the first time it is tried
inline int default_stems(uint32_t id, IconStem* out, int cap) {
    if (!out || cap < 1) return 0;
    out[0] = IconStem{};
    swprintf_s(out[0].s, L"%u", id);
    return 1;
}
// Cache format reader: uint32 w, uint32 h (powers of two, 1..256), w*h RGBA bytes, top row first. Pure (no GL).
inline bool read_rgba(const wchar_t* path, uint32_t& w, uint32_t& h, std::vector<uint8_t>& px) {
    px.clear();
    w = h = 0;
    HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    uint32_t wh[2]{};
    DWORD got = 0;
    if (ReadFile(f, wh, 8, &got, nullptr) && got == 8 && wh[0] && wh[0] <= 256 && wh[1] && wh[1] <= 256 &&
        (wh[0] & (wh[0] - 1)) == 0 && (wh[1] & (wh[1] - 1)) == 0) {
        px.resize(size_t(wh[0]) * wh[1] * 4);
        if (!ReadFile(f, px.data(), DWORD(px.size()), &got, nullptr) || got != px.size()) px.clear();
    }
    CloseHandle(f);
    if (px.empty()) return false;
    w = wh[0];
    h = wh[1];
    return true;
}
// First candidate stem whose file reads; returns its index (-1 = none). Pure (no GL): the selection icon makes.
inline int pick(uint32_t id, const wchar_t* folder, uint32_t& w, uint32_t& h, std::vector<uint8_t>& px,
                IconStem* used = nullptr) {
    IconStem c[4];
    const int n = (stems ? stems : default_stems)(id, c, 4);
    for (int i = 0; i < n && i < 4; ++i) {
        wchar_t path[MAX_PATH + 48]{};
        swprintf_s(path, L"%s%s.rgba", folder, c[i].s);
        if (read_rgba(path, w, h, px)) {
            if (used) *used = c[i];
            return i;
        }
    }
    return -1;
}
struct Icon {
    IconStem stem{};
    HGLRC ctx = nullptr;
    GLuint tex = 0;
    bool tried = false;
};
inline Icon icons[48];
inline unsigned icon_next = 0;
inline GLuint icon(uint32_t id, HGLRC ctx) {
    if (id == 0xffffffffu || !icon_dir[0]) return 0;
    IconStem c[4];
    const int n = (stems ? stems : default_stems)(id, c, 4);
    for (int k = 0; k < n && k < 4; ++k) {
        Icon* hit = nullptr;
        for (auto& i : icons)
            if (i.tried && i.ctx == ctx && !wcscmp(i.stem.s, c[k].s)) {
                hit = &i;
                break;
            }
        if (hit) {
            if (hit->tex) return hit->tex;
            continue;
        }
        Icon* s = nullptr;
        for (auto& i : icons)
            if (!i.tried || i.ctx != ctx) {
                s = &i;
                break;
            }
        if (!s) s = &icons[icon_next++ % 48];
        if (s->tex && s->ctx == ctx) glDeleteTextures(1, &s->tex); // never delete a name in another context
        *s = {};
        s->stem = c[k];
        s->ctx = ctx;
        s->tried = true;
        wchar_t path[MAX_PATH + 48]{};
        swprintf_s(path, L"%s%s.rgba", icon_dir, c[k].s);
        uint32_t w = 0, h = 0;
        std::vector<uint8_t> px;
        const bool ok = read_rgba(path, w, h, px);
        if (report && id >= 0x80000000u) {
            char line[160];
            sprintf_s(line, "DROIDWHEEL01 icon key=%08x file=%ls.rgba loaded=%d", id, c[k].s, int(ok));
            report(line);
        }
        if (!ok) continue;
        glGenTextures(1, &s->tex);
        glBindTexture(GL_TEXTURE_2D, s->tex);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
        glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, GLsizei(w), GLsizei(h), 0, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
        return s->tex;
    }
    return 0;
}
inline void quad_tex(GLuint tex, float x, float y, float size, float a) { // centred, top row of the file at the top
    if (!tex) return;
    const float h = size * .5f;
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, tex);
    glColor4f(1, 1, 1, a);
    glBegin(GL_QUADS);
    glTexCoord2f(0, 1);
    glVertex2f(x - h, y - h);
    glTexCoord2f(1, 1);
    glVertex2f(x + h, y - h);
    glTexCoord2f(1, 0);
    glVertex2f(x + h, y + h);
    glTexCoord2f(0, 0);
    glVertex2f(x - h, y + h);
    glEnd();
    glDisable(GL_TEXTURE_2D);
}
#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif
struct Label {
    char s[256]{};
    int px = 0;
    HGLRC ctx = nullptr;
    GLuint tex = 0;
    int w = 0, h = 0, tw = 0, th = 0;
};
inline Label labels[6];
inline int pot(int v) {
    int p = 1;
    while (p < v) p <<= 1;
    return p;
}
// The game's own HUD font (Override/dialogfont16x16b.tga, 16 x 16 cells) and its tooltip frame and colours.
struct Look355 {
    float frame[3], text[3], bright[3], row[3];
};
inline constexpr Look355 look355{{.05f, .35f, .27f}, {.80f, .80f, .70f}, {.95f, 1.f, .80f}, {.05f, .35f, .27f}};
inline constexpr float font355_width[256] = {
    8,  8,  8,  8,  8,  8,  8,  8,  8,  8,  8,  8,  8,  8,  8,  8,  15, 15, 15, 15, 15, 15, 15, 8,  8,  8,  8,  8,  8,
    8,  8,  8,  12, 4,  6,  14, 12, 14, 13, 3,  5,  5,  7,  12, 4,  6,  4,  7,  12, 6,  11, 11, 13, 11, 11, 12, 12, 12,
    4,  4,  12, 12, 12, 9,  15, 14, 12, 11, 13, 11, 11, 12, 12, 4,  10, 12, 11, 13, 12, 12, 11, 13, 12, 12, 12, 12, 13,
    15, 12, 12, 11, 5,  7,  6,  11, 10, 5,  12, 10, 10, 11, 9,  9,  11, 11, 3,  9,  10, 9,  11, 11, 10, 10, 11, 10, 10,
    10, 10, 11, 14, 11, 11, 10, 7,  3,  8,  13, 8,  10, 8,  4,  12, 9,  15, 8,  8,  6,  15, 11, 5,  15, 8,  11, 8,  8,
    8,  8,  8,  8,  8,  8,  13, 8,  11, 11, 5,  15, 8,  9,  13, 8,  4,  8,  12, 10, 12, 3,  8,  6,  14, 8,  9,  12, 6,
    14, 8,  7,  12, 8,  8,  5,  12, 10, 4,  6,  4,  8,  9,  14, 14, 15, 9,  14, 14, 13, 13, 13, 13, 15, 12, 11, 11, 11,
    11, 4,  5,  6,  6,  14, 13, 12, 12, 12, 12, 12, 11, 12, 11, 11, 11, 11, 12, 11, 13, 12, 12, 12, 12, 12, 12, 15, 10,
    10, 9,  9,  10, 4,  4,  6,  6,  12, 11, 11, 11, 11, 11, 11, 11, 11, 10, 10, 10, 10, 11, 10, 11};
inline std::vector<uint8_t> font355;
inline int font355_state = 0; // 0 not tried, 1 loaded, 2 absent (Windows font is used)
inline bool font355_load() {
    if (font355_state) return font355_state == 1;
    font355_state = 2;
    wchar_t path[MAX_PATH]{};
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    wchar_t* cut = wcsrchr(path, L'\\');
    if (!cut) return false;
    wcscpy_s(cut, size_t(MAX_PATH - (cut - path)), L"\\Override\\dialogfont16x16b.tga");
    HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    std::vector<uint8_t> d(1u << 20);
    DWORD n = 0;
    const BOOL ok = ReadFile(f, d.data(), DWORD(d.size()), &n, nullptr);
    CloseHandle(f);
    if (!ok || n < 18 || (d[2] != 2 && d[2] != 10) || d[16] != 32 || (d[12] | d[13] << 8) != 256 ||
        (d[14] | d[15] << 8) != 256)
        return false;
    std::vector<uint8_t> a(65536);
    size_t at = 18u + d[0], i = 0;
    while (i < 65536) {
        if (d[2] == 2) {
            if (at + 4 > n) return false;
            a[i++] = d[at + 3];
            at += 4;
            continue;
        }
        if (at >= n) return false;
        const uint8_t head = d[at++];
        unsigned run = (head & 127u) + 1u;
        if (head & 128u) {
            if (at + 4 > n) return false;
            while (run-- && i < 65536) a[i++] = d[at + 3];
            at += 4;
        } else
            while (run-- && i < 65536) {
                if (at + 4 > n) return false;
                a[i++] = d[at + 3];
                at += 4;
            }
    }
    font355.resize(65536);
    const bool top = (d[17] & 0x20) != 0;
    for (int y = 0; y < 256; ++y) memcpy(&font355[size_t(y) * 256], &a[size_t(top ? y : 255 - y) * 256], 256);
    font355_state = 1;
    return true;
}
inline bool make355(Label& L, const char* s, int px, HGLRC ctx) {
    if (!font355_load()) return false;
    float run = 0;
    for (const char* c = s; *c; ++c) run += font355_width[uint8_t(*c)];
    const int W = int(run) + 3, cell = std::max(16, int(px * 1.06f + .5f));
    if (W < 4 || W > 4000) return false;
    std::vector<uint8_t> line(size_t(W) * 16);
    float x = 1;
    for (const char* c = s; *c; ++c) {
        const int g = uint8_t(*c), gx = (g % 16) * 16, gy = (g / 16) * 16, x0 = int(x + .5f),
                  gw = std::min(16, int(font355_width[g] + .99f));
        for (int y = 0; y < 16; ++y)
            for (int k = 0; k < gw && x0 + k < W; ++k) {
                auto& o = line[size_t(y) * W + x0 + k];
                o = std::max(o, font355[size_t(gy + y) * 256 + gx + k]);
            }
        x += font355_width[g];
    }
    const float up = cell / 16.f;
    L.w = int(W * up) + 1;
    L.h = cell;
    L.tw = pot(L.w);
    L.th = pot(L.h);
    std::vector<uint8_t> rgba(size_t(L.tw) * L.th * 4);
    for (int y = 0; y < L.h; ++y)
        for (int q = 0; q < L.w; ++q) {
            const float fx = std::max(0.f, (q + .5f) / up - .5f), fy = std::max(0.f, (y + .5f) / up - .5f);
            const int ix = std::min(W - 1, int(fx)), iy = std::min(15, int(fy)), jx = std::min(W - 1, ix + 1),
                      jy = std::min(15, iy + 1);
            const float tx = fx - ix, ty = fy - iy;
            const float a = (line[size_t(iy) * W + ix] * (1 - tx) + line[size_t(iy) * W + jx] * tx) * (1 - ty) +
                            (line[size_t(jy) * W + ix] * (1 - tx) + line[size_t(jy) * W + jx] * tx) * ty;
            uint8_t* o = &rgba[(size_t(y) * L.tw + q) * 4];
            o[0] = o[1] = o[2] = 255;
            o[3] = uint8_t(std::clamp((a - 24.f) * 1.18f, 0.f, 255.f));
        }
    glGenTextures(1, &L.tex);
    glBindTexture(GL_TEXTURE_2D, L.tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    glPixelStorei(GL_UNPACK_SKIP_ROWS, 0);
    glPixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, L.tw, L.th, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
    return L.tex != 0;
}
// The retail tooltip panel: near-black fill, thin frame, rounded corners. GL window coordinates (y up), texturing off.
inline void frame355(float x0, float y0, float x1, float y1, float r, const float* rgb, float a, float fill = .90f) {
    float px[36], py[36];
    int n = 0;
    const float cx[4] = {x1 - r, x0 + r, x0 + r, x1 - r}, cy[4] = {y1 - r, y1 - r, y0 + r, y0 + r};
    for (int c = 0; c < 4; ++c)
        for (int k = 0; k <= 8; ++k) {
            const float t = (c + k / 8.f) * 1.5707963f;
            px[n] = cx[c] + r * std::cos(t);
            py[n] = cy[c] + r * std::sin(t);
            ++n;
        }
    glColor4f(.05f, .05f, .05f, fill * a);
    glBegin(GL_POLYGON);
    for (int i = 0; i < n; ++i) glVertex2f(px[i], py[i]);
    glEnd();
    glLineWidth(2.f);
    glColor4f(rgb[0], rgb[1], rgb[2], a);
    glBegin(GL_LINE_LOOP);
    for (int i = 0; i < n; ++i) glVertex2f(px[i], py[i]);
    glEnd();
}
inline bool make(Label& L, const char* s, int px, HGLRC ctx) {
    if (L.tex && L.ctx == ctx && L.px == px && !strcmp(L.s, s)) return true;
    if (L.tex && L.ctx == ctx) glDeleteTextures(1, &L.tex); // never delete a name in another context
    L.tex = 0;
    L.ctx = ctx;
    L.px = px;
    strncpy_s(L.s, s, _TRUNCATE);
    L.w = L.h = 0;
    if (!s[0]) return false;
    if (make355(L, L.s, px, ctx)) return true;
    HDC dc = CreateCompatibleDC(nullptr);
    if (!dc) return false;
    HFONT f = CreateFontA(-px, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                          CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, "Segoe UI");
    HGDIOBJ of = f ? SelectObject(dc, f) : nullptr;
    SIZE sz{};
    GetTextExtentPoint32A(dc, s, int(strlen(s)), &sz);
    L.w = std::max(1, int(sz.cx) + 4);
    L.h = std::max(1, int(sz.cy) + 2);
    L.tw = pot(L.w);
    L.th = pot(L.h);
    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
    bi.bmiHeader.biWidth = L.tw;
    bi.bmiHeader.biHeight = -L.th;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    void* bits = nullptr;
    HBITMAP bm = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    bool ok = false;
    if (bm && bits) {
        HGDIOBJ ob = SelectObject(dc, bm);
        memset(bits, 0, size_t(L.tw) * L.th * 4);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, RGB(255, 255, 255));
        TextOutA(dc, 2, 1, s, int(strlen(s)));
        GdiFlush();
        std::vector<uint8_t> rgba(size_t(L.tw) * L.th * 4);
        const uint8_t* p = static_cast<const uint8_t*>(bits);
        for (size_t i = 0; i < size_t(L.tw) * L.th; ++i) {
            const uint8_t a = std::max(p[i * 4], std::max(p[i * 4 + 1], p[i * 4 + 2]));
            rgba[i * 4] = rgba[i * 4 + 1] = rgba[i * 4 + 2] = 255;
            rgba[i * 4 + 3] = a;
        }
        glGenTextures(1, &L.tex);
        glBindTexture(GL_TEXTURE_2D, L.tex);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
        glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
        glPixelStorei(GL_UNPACK_SKIP_ROWS, 0);
        glPixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, L.tw, L.th, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
        ok = L.tex != 0;
        SelectObject(dc, ob);
    }
    if (bm) DeleteObject(bm);
    if (of) SelectObject(dc, of);
    if (f) DeleteObject(f);
    DeleteDC(dc);
    return ok;
}
// Draw label centred at (x,y) (GL window coordinates, y up), scaled to at most max_w pixels wide.
inline void say(Label& L, const char* s, int px, HGLRC ctx, float x, float y, float r, float g, float b, float a,
                float max_w = 1e9f) {
    if (!make(L, s, px, ctx)) return;
    const float k = std::min(1.f, max_w / float(L.w)), w = L.w * k, h = L.h * k, x0 = x - w * .5f, y0 = y - h * .5f;
    const float u = float(L.w) / L.tw, v = float(L.h) / L.th;
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, L.tex);
    glColor4f(r, g, b, a);
    glBegin(GL_QUADS);
    glTexCoord2f(0, v);
    glVertex2f(x0, y0);
    glTexCoord2f(u, v);
    glVertex2f(x0 + w, y0);
    glTexCoord2f(u, 0);
    glVertex2f(x0 + w, y0 + h);
    glTexCoord2f(0, 0);
    glVertex2f(x0, y0 + h);
    glEnd();
    glDisable(GL_TEXTURE_2D);
}
// Left edge at x, centred on y; returns the drawn width.
inline float say_left(Label& L, const char* s, int px, HGLRC ctx, float x, float y, const float* rgb, float a,
                      float max_w = 1e9f) {
    if (!make(L, s, px, ctx)) return 0;
    const float w = std::min(float(L.w), max_w);
    say(L, s, px, ctx, x + w * .5f, y, rgb[0], rgb[1], rgb[2], a, max_w);
    return w;
}
inline void rect(float x0, float y0, float x1, float y1, bool fill) {
    glBegin(fill ? GL_QUADS : GL_LINE_LOOP);
    glVertex2f(x0, y0);
    glVertex2f(x1, y0);
    glVertex2f(x1, y1);
    glVertex2f(x0, y1);
    glEnd();
}
inline void draw(uintptr_t mi, float dt) {
    if (!enabled || !text[0]) return;
    const HGLRC ctx = wglGetCurrentContext();
    if (!ctx) return;
    GLint viewport[4]{}, mode = 0;
    glGetIntegerv(GL_VIEWPORT, viewport);
    glGetIntegerv(GL_MATRIX_MODE, &mode);
    if (viewport[2] < 320 || viewport[3] < 240) return;
    const float W = float(viewport[2]), H = float(viewport[3]), s = std::clamp(H / 1080.f, .75f, 1.5f);
    const uint64_t ms = GetTickCount64();
    const float t = slide_ms && ms >= slide_ms ? std::min(1.f, float(ms - slide_ms) / 160.f) : 1.f,
                off = (1.f - t) * float(dir) * 120 * s;
    const bool fresh = changed && ms >= changed && ms - changed < fade_ms; // pulse on a change or a refused cast
    glPushAttrib(GL_ALL_ATTRIB_BITS);
    glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);
    using ActiveTex = void(APIENTRY*)(GLenum);
    static ActiveTex active = reinterpret_cast<ActiveTex>(wglGetProcAddress("glActiveTextureARB"));
    if (active) {
        for (GLenum u = 3; u >= 1; --u) {
            active(0x84C0 + u);
            glDisable(GL_TEXTURE_2D);
        }
        active(0x84C0);
    }
    glMatrixMode(GL_TEXTURE);
    glPushMatrix();
    glLoadIdentity();
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0, W, 0, H, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_ALPHA_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_FOG);
    glDisable(GL_SCISSOR_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    const float cx = W * .708f, cy = H * .075f, hw = 190 * s, hh = 42 * s;
    glColor4f(.02f, .07f, .08f, .78f);
    rect(cx - hw, cy - hh, cx + hw, cy + hh, true);
    glLineWidth(fresh ? 2.f : 1.f);
    glColor4f(.25f, .85f, .85f, fresh ? 1.f : .7f);
    rect(cx - hw, cy - hh, cx + hw, cy + hh, false);
    const float big = 58 * s, small = 40 * s, iy = cy + 9 * s, step = hw * .6f;
    glEnable(GL_SCISSOR_TEST);
    glScissor(viewport[0] + GLint(cx - hw + 2), viewport[1] + GLint(cy - hh + 2), GLsizei(2 * hw - 4),
              GLsizei(2 * hh - 4));
    const GLuint tp = draw_native_icons ? 0 : icon(prev_id, ctx), tc = draw_native_icons ? 0 : icon(cur_id, ctx),
                 tn = draw_native_icons ? 0 : icon(next_id, ctx);
    quad_tex(tp, cx - step + off, iy, small, .55f);
    quad_tex(tn, cx + step + off, iy, small, .55f);
    quad_tex(tc, cx + off, iy, big, castable ? 1.f : .45f);
    glColor4f(.25f, .85f, .85f, fresh ? 1.f : .6f);
    rect(cx - big * .5f - 3 * s, iy - big * .5f - 3 * s, cx + big * .5f + 3 * s, iy + big * .5f + 3 * s,
         false); // selected frame
    const int fpx = int(15 * s);
    if (castable)
        say(labels[0], text, fpx, ctx, cx, cy - hh + 11 * s, .88f, .97f, 1.f, 1.f, hw * 1.9f);
    else {
        char line[320];
        sprintf_s(line, note[0] ? "%s  -  %s" : "%s", text, note);
        say(labels[0], line, fpx, ctx, cx, cy - hh + 11 * s, 1.f, .62f, .5f, 1.f, hw * 1.9f);
    }
    if (!draw_native_icons && !tp && prev_name[0])
        say(labels[2], prev_name, fpx, ctx, cx - step + off, iy, .45f, .65f, .68f, .85f, hw * .5f);
    if (!draw_native_icons && !tn && next_name[0])
        say(labels[3], next_name, fpx, ctx, cx + step + off, iy, .45f, .65f, .68f, .85f, hw * .5f);
    glDisable(GL_SCISSOR_TEST);
    say(labels[4], "<", int(19 * s), ctx, cx - hw - 10 * s, iy, .25f, .85f, .85f, .9f);
    say(labels[5], ">", int(19 * s), ctx, cx + hw + 10 * s, iy, .25f, .85f, .85f, .9f);
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_TEXTURE);
    glPopMatrix();
    glMatrixMode(mode);
    glPopClientAttrib();
    glPopAttrib();
    if (draw_native_icons) {
        const IconFrame f{{prev_id, cur_id, next_id},
                          {cx - step + off, cx + off, cx + step + off},
                          iy,
                          {small, big, small},
                          {.55f, castable ? 1.f : .45f, .55f},
                          W,
                          H,
                          cx - hw + 2,
                          cy - hh + 2,
                          2 * hw - 4,
                          2 * hh - 4};
        draw_native_icons(mi, dt, f);
    }
}
}
