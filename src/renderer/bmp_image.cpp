#include "renderer/bmp_image.h"

#include "game/content_files.h"
#include "game/bmp_layout.h"

#include <algorithm>
#include <cstddef>

namespace {
// BITMAPFILEHEADER (14 bytes) then at least a BITMAPINFOHEADER (40 bytes).
constexpr std::size_t file_header_size = 14;
constexpr std::size_t info_header_size = 40;
constexpr std::uint32_t bmp_uncompressed = 0;
constexpr std::uint8_t opaque = 255;

void append_u32(std::string& bytes, const std::uint32_t value) {
    for (std::size_t i = 0; i < 4; ++i) {
        bytes.push_back(static_cast<char>((value >> (8U * i)) & 0xFFU));
    }
}

void append_u16(std::string& bytes, const std::uint16_t value) {
    bytes.push_back(static_cast<char>(value & 0xFFU));
    bytes.push_back(static_cast<char>((value >> 8U) & 0xFFU));
}


}

std::optional<rgba_image> parse_bmp(const std::string& bytes) {
    const auto layout = parse_bmp_layout(bytes);
    if (!layout) return std::nullopt;
    const auto width = layout->width, height = layout->height;
    const auto top_down = layout->top_down, has_alpha = layout->has_alpha;
    const auto data_offset = layout->offset, stride = layout->stride;
    const std::size_t pixel_bytes = layout->bits / 8;
    rgba_image image;
    image.width = width;
    image.height = height;
    image.pixels.resize(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4U);
    for (int row = 0; row < height; ++row) {
        const int stored_row = top_down ? height - 1 - row : row;
        const std::size_t source = data_offset + static_cast<std::size_t>(stored_row) * stride;
        for (int column = 0; column < width; ++column) {
            const std::size_t from = source + static_cast<std::size_t>(column) * pixel_bytes;
            const std::size_t to = (static_cast<std::size_t>(row) * static_cast<std::size_t>(width) + static_cast<std::size_t>(column)) * 4U;
            // Stored blue, green, red (, alpha).
            image.pixels[to] = static_cast<std::uint8_t>(bytes[from + 2]);
            image.pixels[to + 1] = static_cast<std::uint8_t>(bytes[from + 1]);
            image.pixels[to + 2] = static_cast<std::uint8_t>(bytes[from]);
            image.pixels[to + 3] = has_alpha ? static_cast<std::uint8_t>(bytes[from + 3]) : opaque;
        }
    }
    return image;
}

std::optional<rgba_image> load_bmp_file(const std::filesystem::path& path) {
    const std::optional<std::string> bytes = read_text_file(path);
    return bytes ? parse_bmp(*bytes) : std::nullopt;
}

std::string encode_bmp(const rgba_image& image) {
    const std::size_t width = static_cast<std::size_t>(std::max(0, image.width));
    const std::size_t height = static_cast<std::size_t>(std::max(0, image.height));
    const std::size_t stride = (width * 3U + 3U) & ~std::size_t{3};
    const std::size_t data_offset = file_header_size + info_header_size;
    std::string bytes;
    bytes.reserve(data_offset + stride * height);
    bytes += "BM";
    append_u32(bytes, static_cast<std::uint32_t>(data_offset + stride * height));
    append_u32(bytes, 0);
    append_u32(bytes, static_cast<std::uint32_t>(data_offset));
    append_u32(bytes, static_cast<std::uint32_t>(info_header_size));
    append_u32(bytes, static_cast<std::uint32_t>(width));
    append_u32(bytes, static_cast<std::uint32_t>(height));
    append_u16(bytes, 1);   // planes
    append_u16(bytes, 24);  // bits per pixel
    append_u32(bytes, bmp_uncompressed);
    append_u32(bytes, static_cast<std::uint32_t>(stride * height));
    append_u32(bytes, 0);  // pixels per metre, both ways
    append_u32(bytes, 0);
    append_u32(bytes, 0);  // palette size
    append_u32(bytes, 0);
    for (std::size_t row = 0; row < height; ++row) {
        for (std::size_t column = 0; column < width; ++column) {
            const std::size_t from = (row * width + column) * 4U;
            bytes.push_back(static_cast<char>(image.pixels[from + 2]));
            bytes.push_back(static_cast<char>(image.pixels[from + 1]));
            bytes.push_back(static_cast<char>(image.pixels[from]));
        }
        bytes.append(stride - width * 3U, '\0');
    }
    return bytes;
}
