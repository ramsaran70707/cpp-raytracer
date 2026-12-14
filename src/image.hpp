#pragma once

#include <array>
#include <cstdint>
#include <fstream>
#include <string>
#include <vector>

namespace rt {

// ---- checksums used by the PNG format --------------------------------------
inline uint32_t crc32(const uint8_t* data, size_t n, uint32_t crc = 0) {
    static const auto table = [] {
        std::array<uint32_t, 256> t{};
        for (uint32_t i = 0; i < 256; i++) {
            uint32_t c = i;
            for (int k = 0; k < 8; k++) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            t[i] = c;
        }
        return t;
    }();
    crc = ~crc;
    for (size_t i = 0; i < n; i++) crc = table[(crc ^ data[i]) & 0xFF] ^ (crc >> 8);
    return ~crc;
}

inline uint32_t adler32(const uint8_t* data, size_t n) {
    uint32_t a = 1, b = 0;
    for (size_t i = 0; i < n; i++) {
        a = (a + data[i]) % 65521;
        b = (b + a) % 65521;
    }
    return (b << 16) | a;
}

// 8-bit RGB image.
struct Image {
    int width = 0, height = 0;
    std::vector<uint8_t> rgb;

    Image(int w, int h) : width(w), height(h), rgb(static_cast<size_t>(w) * h * 3) {}

    void set(int x, int y, uint8_t r, uint8_t g, uint8_t b) {
        size_t i = (static_cast<size_t>(y) * width + x) * 3;
        rgb[i] = r;
        rgb[i + 1] = g;
        rgb[i + 2] = b;
    }

    bool write_ppm(const std::string& path) const {
        std::ofstream f(path, std::ios::binary);
        f << "P6\n" << width << ' ' << height << "\n255\n";
        f.write(reinterpret_cast<const char*>(rgb.data()), static_cast<std::streamsize>(rgb.size()));
        return static_cast<bool>(f);
    }

    // Minimal dependency-free PNG encoder. The image data goes in uncompressed
    // ("stored") deflate blocks, which every PNG decoder must accept.
    std::vector<uint8_t> encode_png() const {
        std::vector<uint8_t> raw;  // each scanline: filter byte 0 + RGB bytes
        raw.reserve(static_cast<size_t>(height) * (1 + width * 3));
        for (int y = 0; y < height; y++) {
            raw.push_back(0);
            auto row = rgb.begin() + static_cast<long>(y) * width * 3;
            raw.insert(raw.end(), row, row + width * 3);
        }

        std::vector<uint8_t> z = {0x78, 0x01};  // zlib header, no compression
        for (size_t pos = 0; pos < raw.size() || pos == 0;) {
            size_t len = std::min<size_t>(65535, raw.size() - pos);
            bool final = pos + len >= raw.size();
            z.push_back(final ? 1 : 0);
            z.push_back(len & 0xFF);
            z.push_back(len >> 8);
            z.push_back(~len & 0xFF);
            z.push_back((~len >> 8) & 0xFF);
            z.insert(z.end(), raw.begin() + static_cast<long>(pos), raw.begin() + static_cast<long>(pos + len));
            pos += len;
            if (final) break;
        }
        uint32_t ad = adler32(raw.data(), raw.size());
        for (int s = 24; s >= 0; s -= 8) z.push_back((ad >> s) & 0xFF);

        std::vector<uint8_t> out = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
        auto be32 = [&](uint32_t v) {
            for (int s = 24; s >= 0; s -= 8) out.push_back((v >> s) & 0xFF);
        };
        auto chunk = [&](const char* type, const std::vector<uint8_t>& data) {
            be32(static_cast<uint32_t>(data.size()));
            size_t start = out.size();
            out.insert(out.end(), type, type + 4);
            out.insert(out.end(), data.begin(), data.end());
            be32(crc32(out.data() + start, out.size() - start));
        };
        std::vector<uint8_t> ihdr;
        for (uint32_t v : {static_cast<uint32_t>(width), static_cast<uint32_t>(height)})
            for (int s = 24; s >= 0; s -= 8) ihdr.push_back((v >> s) & 0xFF);
        ihdr.insert(ihdr.end(), {8, 2, 0, 0, 0});  // 8-bit, truecolor RGB
        chunk("IHDR", ihdr);
        chunk("IDAT", z);
        chunk("IEND", {});
        return out;
    }

    bool write_png(const std::string& path) const {
        auto data = encode_png();
        std::ofstream f(path, std::ios::binary);
        f.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
        return static_cast<bool>(f);
    }
};

}  // namespace rt
