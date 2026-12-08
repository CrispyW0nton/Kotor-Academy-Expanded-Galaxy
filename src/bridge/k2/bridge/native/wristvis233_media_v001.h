#pragma once
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <vector>

namespace kja_wristvis233 {
enum Texture : unsigned {
    skin,
    muzzle1,
    muzzle2,
    jet,
    flare,
    smoke,
    fire2,
    fire3,
    fire4,
    steam,
    blast1,
    blast2,
    blast3,
    blast4,
    blast5,
    blast6,
    blast7,
    texture_count
};
enum Sound : unsigned { launch_sound, flight_loop, blast_sound, sound_count };
constexpr unsigned rate = 22050;
constexpr unsigned triangle_count = 80;

struct Vertex {
    float x, y, z, s, t;
};
static_assert(sizeof(Vertex) == 20, "Private bank vertex layout");

struct Image {
    uint32_t w = 0, h = 0;
    std::vector<unsigned char> rgba;
};

struct Media {
    std::array<Vertex, triangle_count * 3> mesh{};
    std::array<Image, texture_count> images{};
    std::array<std::vector<unsigned char>, sound_count> sounds{};

    bool read(FILE* file) {
        char magic[8]{};
        uint32_t count = 0;
        if (!file || fread(magic, 1, sizeof magic, file) != sizeof magic || memcmp(magic, "KJAWRK01", sizeof magic) ||
            fread(&count, sizeof count, 1, file) != 1 || count != mesh.size() ||
            fread(mesh.data(), sizeof(Vertex), count, file) != count)
            return false;
        for (const auto& v : mesh)
            if (!std::isfinite(v.x) || !std::isfinite(v.y) || !std::isfinite(v.z) || !std::isfinite(v.s) ||
                !std::isfinite(v.t) || std::fabs(v.x) > 8 || std::fabs(v.y) > 3 || std::fabs(v.z) > 3 ||
                std::fabs(v.s) > 4 || std::fabs(v.t) > 4)
                return false;
        size_t total = 0;
        for (auto& image : images) {
            if (fread(&image.w, sizeof image.w, 1, file) != 1 || fread(&image.h, sizeof image.h, 1, file) != 1 ||
                !dimension(image.w) || !dimension(image.h))
                return false;
            const size_t size = size_t(image.w) * image.h * 4;
            total += size;
            if (total > 8 * 1024 * 1024) return false;
            image.rgba.resize(size);
            if (fread(image.rgba.data(), 1, size, file) != size) return false;
        }
        for (auto& clip : sounds) {
            uint32_t size = 0;
            if (fread(&size, sizeof size, 1, file) != 1 || !size || size > 440000 || size % 2) return false;
            clip.resize(size);
            if (fread(clip.data(), 1, size, file) != size) return false;
        }
        return fgetc(file) == EOF && !ferror(file);
    }

    static bool dimension(uint32_t n) { return n >= 32 && n <= 512 && !(n & (n - 1)); }
};
}
