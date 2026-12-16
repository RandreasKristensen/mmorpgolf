#pragma once

// Checked layout of the code-drawn BMP assets, shared by package admission and
// the GL-free renderer codec. Pixel interpretation remains in the renderer.
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

struct bmp_layout {
    int width;
    int height;
    unsigned bits;
    std::size_t offset;
    std::size_t stride;
    bool top_down;
    bool has_alpha;
};
inline std::optional<bmp_layout> parse_bmp_layout(const std::string_view bytes) {
    if (bytes.size() < 54 || bytes[0] != 'B' || bytes[1] != 'M') return std::nullopt;
    const auto u16 = [bytes](std::size_t at) {
        return static_cast<unsigned>(static_cast<unsigned char>(bytes[at])) |
            (static_cast<unsigned>(static_cast<unsigned char>(bytes[at + 1])) << 8);
    };
    const auto u32 = [bytes](std::size_t at) {
        std::uint32_t value = 0;
        for (unsigned index = 0; index < 4; ++index)
            value |= static_cast<std::uint32_t>(static_cast<unsigned char>(bytes[at + index])) << (8 * index);
        return value;
    };
    const auto header = u32(14), width = u32(18), signed_height = u32(22), compression = u32(30);
    const auto height = signed_height & 0x80000000u ? (~signed_height + 1) : signed_height;
    const auto bits = u16(28);
    const std::size_t offset = u32(10);
    if (header < 40 || header > bytes.size() - 14 || offset < 14 + header ||
        width == 0 || width > 8192 || height == 0 || height > 8192 || u16(26) != 1 ||
        (bits != 24 && bits != 32) || (compression != 0 && !(compression == 3 && bits == 32)))
        return std::nullopt;
    bool alpha = false;
    if (compression == 3) {
        if (bytes.size() < 70 || offset < 66 || u32(54) != 0x00ff0000u ||
            u32(58) != 0x0000ff00u || u32(62) != 0x000000ffu) return std::nullopt;
        alpha = header >= 56 && u32(66) == 0xff000000u;
    }
    const std::size_t stride = (static_cast<std::size_t>(width) * (bits / 8) + 3) & ~std::size_t{3};
    if (offset > bytes.size() || height > (bytes.size() - offset) / stride) return std::nullopt;
    return bmp_layout{static_cast<int>(width), static_cast<int>(height), bits, offset, stride,
        (signed_height & 0x80000000u) != 0, alpha};
}
