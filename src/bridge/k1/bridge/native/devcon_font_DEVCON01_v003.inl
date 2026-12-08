// DEVCON owns this CPU GDI rasterizer; GL_CLAMP is valid even on OpenGL 1.1.
inline bool devcon_make_label(kja_wheel_text::Label& L, const char* s, int px, HGLRC ctx) {
    if (L.tex && L.ctx == ctx && L.px == px && !strcmp(L.s, s)) return true;
    if (L.tex && L.ctx == ctx) {
        gridleak_texture(L.tex, ctx, 4, L.tw, L.th);
        glDeleteTextures(1, &L.tex);
    } // never delete in another context
    L.tex = 0;
    L.ctx = ctx;
    L.px = px;
    strncpy_s(L.s, s, _TRUNCATE);
    L.w = L.h = 0;
    if (!s[0]) return false;
    HDC dc = CreateCompatibleDC(nullptr);
    if (!dc) return false;
    HFONT f = CreateFontA(-px, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                          CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, "Segoe UI");
    HGDIOBJ of = f ? SelectObject(dc, f) : nullptr;
    SIZE sz{};
    GetTextExtentPoint32A(dc, s, int(strlen(s)), &sz);
    GLint limit = 0;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &limit);
    // Clip at the hardware limit; GDI clips text to the DIB. Never upload an oversized atlas.
    if (limit < 1) {
        if (of) SelectObject(dc, of);
        if (f) DeleteObject(f);
        DeleteDC(dc);
        return false;
    }
    L.w = std::min(limit, std::max(1, int(sz.cx) + 4));
    L.h = std::min(limit, std::max(1, int(sz.cy) + 2));
    L.tw = kja_wheel_text::pot(L.w);
    L.th = kja_wheel_text::pot(L.h);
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
        gridleak_texture(L.tex, ctx, 1, L.tw, L.th);
        // A failed allocation must never overwrite the shared default texture object (name zero).
        if (L.tex) {
            glBindTexture(GL_TEXTURE_2D, L.tex);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
            glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
            glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
            glPixelStorei(GL_UNPACK_SKIP_ROWS, 0);
            glPixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, L.tw, L.th, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
            gridleak_texture(L.tex, ctx, 2, L.tw, L.th);
            ok = true;
        }
        SelectObject(dc, ob);
    }
    if (bm) DeleteObject(bm);
    if (of) SelectObject(dc, of);
    if (f) DeleteObject(f);
    DeleteDC(dc);
    return ok;
}
