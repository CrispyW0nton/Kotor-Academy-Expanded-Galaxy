#pragma once
// Draw the same indexed rock and shard meshes the peer selects from the player's JA installation.
#include <array>
#include <cstdio>
#include <cmath>
#include <string>

namespace kja_hurl_mesh139 {
struct Vertex {
    float x, y, z, u, v;
};
struct Model {
    unsigned count = 0;
    std::array<Vertex, 384> vertices{};
};
struct Assets {
    Model models[2];
    std::array<unsigned char, 64 * 64 * 4> pixels{};

    bool read() {
        wchar_t name[32768];
        const auto length = GetModuleFileNameW(nullptr, name, 32768);
        if (!length || length >= 32768) return false;
        std::wstring path(name, length);
        const auto sep = path.find_last_of(L"/\\");
        if (sep == std::wstring::npos) return false;
        path.resize(sep + 1);
        path += L"patches\\kja_hurl_rock_v001.bin";
        FILE* file = nullptr;
        if (_wfopen_s(&file, path.c_str(), L"rb") || !file) return false;
        char magic[8]{};
        bool valid = fread(magic, 1, sizeof magic, file) == sizeof magic && !memcmp(magic, "KJAROCK1", 8);
        for (auto& model : models) {
            valid = valid && fread(&model.count, sizeof model.count, 1, file) == 1 && model.count >= 3 &&
                    model.count <= model.vertices.size() && model.count % 3 == 0 &&
                    fread(model.vertices.data(), sizeof(Vertex), model.count, file) == model.count;
            if (!valid) break;
            for (unsigned i = 0; i < model.count; ++i) {
                const auto& v = model.vertices[i];
                valid = valid && std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z) && std::isfinite(v.u) &&
                        std::isfinite(v.v) && std::fabs(v.x) <= 1.001f && std::fabs(v.y) <= 1.001f &&
                        std::fabs(v.z) <= 1.001f;
            }
        }
        valid = valid && fread(pixels.data(), 1, pixels.size(), file) == pixels.size() && fgetc(file) == EOF &&
                !ferror(file);
        fclose(file);
        return valid;
    }
};
static_assert(sizeof(Vertex) == 20, "Unexpected Hurl vertex layout");

inline bool draw(unsigned variant, float x, float y, float z, float scale, float spin, float alpha) {
    static Assets assets;
    static const bool ready = assets.read();
    if (!ready || variant > 1) return false;
    const auto context = wglGetCurrentContext();
    if (!context) return false;
    static HGLRC previous = nullptr;
    static GLuint texture = 0;
    glPushAttrib(GL_TEXTURE_BIT | GL_CURRENT_BIT | GL_ENABLE_BIT | GL_POLYGON_BIT);
    glEnable(GL_TEXTURE_2D);
    glDisable(GL_CULL_FACE);
    if (context != previous || !glIsTexture(texture)) {
        previous = context;
        glGenTextures(1, &texture);
        glBindTexture(GL_TEXTURE_2D, texture);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);
        glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
        glPixelStorei(GL_UNPACK_SKIP_ROWS, 0);
        glPixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 64, 64, 0, GL_RGBA, GL_UNSIGNED_BYTE, assets.pixels.data());
        glPopClientAttrib();
    } else {
        glBindTexture(GL_TEXTURE_2D, texture);
    }
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    const float c = std::cos(spin), s = std::sin(spin);
    const auto& model = assets.models[variant];
    glBegin(GL_TRIANGLES);
    for (unsigned i = 0; i < model.count; ++i) {
        const auto& v = model.vertices[i];
        const float a = c * v.x - s * v.z, b = s * v.x + c * v.z;
        const float light = .80f + .20f * b;
        glColor4f(light, light, light, alpha);
        glTexCoord2f(v.u, v.v);
        glVertex3f(x + (c * a - s * v.y) * scale, y + (s * a + c * v.y) * scale, z + b * scale);
    }
    glEnd();
    glPopAttrib();
    return true;
}
}
