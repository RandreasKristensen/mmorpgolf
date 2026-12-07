#include "renderer/menu_logo.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <optional>

#include <glm/glm.hpp>

#include "game/text_ids.h"
#include "game/utf8.h"
#include "renderer/overlay_shading.h"

namespace {
// The hill rises toward the middle of the picture, over this share of its
// width either side, by `hill_rise_blocks`.
constexpr float hill_reach_share = 0.45f;
constexpr float hill_rise_blocks = 5.0f;
// The letters' feet reach `sink_blocks` below the hill's line; blades stand up
// to `blade_blocks` over it and cover them.
constexpr int sink_blocks = 2;
constexpr int blade_blocks = 2;
// The name fits this share of the picture's width.
constexpr float name_width_share = 0.92f;
constexpr int ground_bands = 5;
// Where a letter's shadow falls from each block of it, in blocks.
constexpr std::array<glm::ivec2, 4> shadow_reach{{{2, 1}, {3, 2}, {2, 2}, {4, 2}}};

const glm::vec3 edge_color(0.063f, 0.173f, 0.055f);
const glm::vec3 side_color(0.47f, 0.49f, 0.45f);
const std::array<glm::vec3, 4> white{{{0.50f, 0.53f, 0.50f}, {0.69f, 0.71f, 0.67f}, {0.86f, 0.87f, 0.83f}, {0.98f, 0.98f, 0.94f}}};

std::uint32_t mix_hash(const std::initializer_list<int> values) {
    std::uint32_t hash = 2166136261U;
    for (const int value : values) { hash = (hash ^ static_cast<std::uint32_t>(value)) * 16777619U; }
    return hash;
}

// One texture of grass blades for every grass block: each column has its own
// blade length and phase; a blade's tip catches the light (every other column)
// and the gap under it is dark.
glm::vec3 grass_blades(const glm::ivec2 at, const glm::vec3 base) {
    const int length = 4 + static_cast<int>(mix_hash({at.x}) % 3U);
    const int step = (at.y + static_cast<int>(mix_hash({at.x, 7}) % 64U)) % (length + 1);
    if (step == 0 && mix_hash({at.x, 11}) % 2U == 0U) { return glm::min(base * 1.22f, glm::vec3(1.0f)); }
    if (step == length) { return base * 0.84f; }
    return base;
}

// The hill, in blocks from the picture's top-left.
struct hill_shape {
    overlay_grid grid;
    int block = 1;
    float middle = 0.0f;
    float foot = 0.0f;    // the line's height at the picture's edges
    float reach = 1.0f;
    float bottom = 0.0f;  // the picture's bottom edge

    float line(const float x) const {
        const float across = (x - middle) / reach;
        return foot - hill_rise_blocks * std::max(0.0f, 1.0f - across * across);
    }
    // The top of the grass in a column: the line, with its blades over it.
    int grass_top(const int column) const {
        return static_cast<int>(std::floor(line(static_cast<float>(column) + 0.5f))) -
               static_cast<int>(mix_hash({column, 3}) % static_cast<std::uint32_t>(blade_blocks + 1));
    }
    glm::vec3 ground(const glm::ivec2 at) const {
        const float depth = std::clamp((static_cast<float>(at.y) - foot) / std::max(1.0f, bottom - foot), 0.0f, 1.0f);
        return grass_blades(at, banded(1.0f - depth, ground_bands, menu_palette::grass * 0.72f, menu_palette::grass));
    }
    glm::vec2 clip(const glm::vec2 blocks) const {
        const glm::vec2 pixels = blocks * static_cast<float>(block);
        return glm::vec2(pixels.x / static_cast<float>(grid.width) * 2.0f - 1.0f,
                         1.0f - pixels.y / static_cast<float>(grid.height) * 2.0f);
    }
};

hill_shape hill_for(const ui_rect& box, const overlay_grid& grid, const int block) {
    hill_shape hill;
    hill.grid = grid;
    hill.block = std::max(1, block);
    const float size = static_cast<float>(hill.block);
    hill.middle = 0.5f * static_cast<float>(grid.width) / size;
    hill.foot = std::round((1.0f - rect_bottom(box)) * 0.5f * static_cast<float>(grid.height) / size);
    hill.reach = hill_reach_share * static_cast<float>(grid.width) / size;
    hill.bottom = static_cast<float>(grid.height) / size;
    return hill;
}

struct placed_letter {
    const pixel_glyph* glyph = nullptr;  // null for a ball
    bool raised_foot = false;           // the L's foot must survive burial
    int left = 0;                        // blocks
    int width = 0;
    int bottom = 0;                      // one past its lowest row
    int height = 0;
};

struct name_placement {
    int font = 1;  // blocks per font pixel
    std::vector<placed_letter> letters;
};

bool is_ball(const char32_t letter) { return letter == U'O' || letter == U'o'; }

name_placement place_name(const pixel_font_data& font, const std::u32string& name, const ui_rect& box, const hill_shape& hill) {
    name_placement placed;
    int widths = 0;
    int balls = 0;
    for (const char32_t letter : name) {
        if (is_ball(letter)) { ++balls; } else { widths += find_glyph(font, letter).width; }
    }
    const int gaps = std::max(0, static_cast<int>(name.size()) - 1);
    const float room = name_width_share * static_cast<float>(hill.grid.width) / static_cast<float>(hill.block);
    const float tall = box.half_size.y * static_cast<float>(hill.grid.height) / static_cast<float>(hill.block);
    const int per_font = widths + font.height * balls + gaps;
    placed.font = std::max(1, std::min(static_cast<int>((room - static_cast<float>(balls)) / static_cast<float>(std::max(1, per_font))),
                                       static_cast<int>(tall / static_cast<float>(std::max(1, font.height)))));
    const int ball_size = font.height * placed.font + 1;
    const int total = per_font * placed.font + balls;
    int left = static_cast<int>(std::lround(hill.middle - 0.5f * static_cast<float>(total)));
    for (const char32_t letter : name) {
        placed_letter at;
        at.glyph = is_ball(letter) ? nullptr : &find_glyph(font, letter);
        at.raised_foot = letter == U'L';
        at.width = at.glyph != nullptr ? at.glyph->width * placed.font : ball_size;
        at.height = at.glyph != nullptr ? font.height * placed.font : ball_size;
        at.left = left;
        at.bottom = static_cast<int>(std::lround(hill.line(static_cast<float>(left) + 0.5f * static_cast<float>(at.width)))) + sink_blocks;
        if (at.raised_foot) { --at.bottom; }
        placed.letters.push_back(at);
        left += at.width + placed.font;
    }
    return placed;
}

bool glyph_lit(const placed_letter& letter, const int height, const glm::ivec2 pixel) {
    if (letter.glyph == nullptr || pixel.x < 0 || pixel.y < 0 || pixel.x >= letter.glyph->width || pixel.y >= height) {
        return false;
    }
    // A slim, shorter L foot stays visible above its buried bottom row.
    const bool foot = letter.raised_foot && pixel.y >= height - 2;
    if (foot && pixel.x == letter.glyph->width - 1) { return false; }
    const int row = foot ? height - 1 : pixel.y;
    return letter.glyph->pixels[static_cast<std::size_t>(row * letter.glyph->width + pixel.x)] != 0U;
}

// Which letter covers each block of the name, and its font pixels.
class name_cells {
public:
    name_cells(const name_placement& placed, const pixel_font_data& font) : placed_(placed), font_(font) {
        if (placed.letters.empty()) { return; }
        min_ = glm::ivec2(placed.letters.front().left, placed.letters.front().bottom - placed.letters.front().height);
        max_ = min_;
        for (const placed_letter& letter : placed.letters) {
            min_ = glm::min(min_, glm::ivec2(letter.left, letter.bottom - letter.height));
            max_ = glm::max(max_, glm::ivec2(letter.left + letter.width, letter.bottom));
        }
        cells_.assign(static_cast<std::size_t>((max_.x - min_.x) * (max_.y - min_.y)), -1);
        for (std::size_t i = 0; i < placed.letters.size(); ++i) {
            const placed_letter& letter = placed.letters[i];
            for (int y = letter.bottom - letter.height; y < letter.bottom; ++y) {
                for (int x = letter.left; x < letter.left + letter.width; ++x) {
                    if (covers(letter, glm::ivec2(x, y))) { cells_[index(glm::ivec2(x, y))] = static_cast<int>(i); }
                }
            }
        }
    }

    glm::ivec2 min() const { return min_; }
    glm::ivec2 max() const { return max_; }
    // The letter at a block, or -1.
    int at(const glm::ivec2 block) const {
        if (block.x < min_.x || block.y < min_.y || block.x >= max_.x || block.y >= max_.y) { return -1; }
        return cells_[index(block)];
    }
    // Whether a letter's font pixel is lit; a ball has none.
    bool lit(const int letter, const glm::ivec2 font_pixel) const {
        const placed_letter& placed = placed_.letters[static_cast<std::size_t>(letter)];
        return glyph_lit(placed, font_.height, font_pixel);
    }
    glm::ivec2 font_pixel(const int letter, const glm::ivec2 block) const {
        const placed_letter& placed = placed_.letters[static_cast<std::size_t>(letter)];
        return (block - glm::ivec2(placed.left, placed.bottom - placed.height)) / placed_.font;
    }

private:
    bool covers(const placed_letter& letter, const glm::ivec2 block) const {
        if (letter.glyph == nullptr) {
            const glm::vec2 center(static_cast<float>(letter.left) + 0.5f * static_cast<float>(letter.width),
                                   static_cast<float>(letter.bottom) - 0.5f * static_cast<float>(letter.height));
            const glm::vec2 offset = glm::vec2(block) + 0.5f - center;
            const float radius = 0.5f * static_cast<float>(letter.width);
            return glm::dot(offset, offset) <= radius * radius;
        }
        const glm::ivec2 pixel = (block - glm::ivec2(letter.left, letter.bottom - letter.height)) / placed_.font;
        return glyph_lit(letter, font_.height, pixel);
    }
    std::size_t index(const glm::ivec2 block) const {
        return static_cast<std::size_t>((block.y - min_.y) * (max_.x - min_.x) + (block.x - min_.x));
    }

    const name_placement& placed_;
    const pixel_font_data& font_;
    glm::ivec2 min_ = glm::ivec2(0);
    glm::ivec2 max_ = glm::ivec2(0);
    std::vector<int> cells_;
};

// A golf ball's face: lit as a sphere in two-block cells, with dimples.
glm::vec3 ball_color(const placed_letter& ball, const glm::ivec2 block) {
    const glm::ivec2 cell = block / 2;
    const glm::vec2 center(static_cast<float>(ball.left) + 0.5f * static_cast<float>(ball.width),
                           static_cast<float>(ball.bottom) - 0.5f * static_cast<float>(ball.height));
    const glm::vec2 offset = (glm::vec2(cell * 2) + 1.0f - center) / (0.5f * static_cast<float>(ball.width));
    const float across = glm::dot(offset, offset);
    float light = sphere_light(across < 1.0f ? offset : offset * (0.999f / std::sqrt(across)));
    if (cell.y % 2 == 0 && (cell.x + cell.y / 2) % 2 == 0 && across < 0.75f) { light -= 0.2f; }
    return white[static_cast<std::size_t>(std::clamp(static_cast<int>(light * 4.0f), 0, 3))];
}

// A letter's face, shaded per font pixel: lit where it is open above or to the
// left, shaded where it is open below or to the right.
glm::vec3 glyph_color(const name_cells& cells, const int letter, const glm::ivec2 block) {
    const glm::ivec2 pixel = cells.font_pixel(letter, block);
    const bool toward_light = !cells.lit(letter, pixel + glm::ivec2(0, -1)) || !cells.lit(letter, pixel + glm::ivec2(-1, 0));
    const bool away = !cells.lit(letter, pixel + glm::ivec2(0, 1)) || !cells.lit(letter, pixel + glm::ivec2(1, 0));
    if (toward_light && !away) { return white[3]; }
    if (away && !toward_light) { return white[1]; }
    return white[2];
}
}  // namespace

menu_logo_layout layout_menu_logo(const pixel_font_data& font, const std::string& name, const ui_rect& box,
                                  const overlay_grid& grid, const int block) {
    menu_logo_layout layout;
    if (grid.width <= 0 || grid.height <= 0) { return layout; }
    const hill_shape hill = hill_for(box, grid, block);
    const name_placement placed = place_name(font, decode_utf8(name), box, hill);
    layout.block = hill.block;
    layout.font_block = placed.font;
    layout.grass_line = rect_bottom(box);
    glm::vec2 low(1.0f);
    glm::vec2 high(-1.0f);
    for (const placed_letter& letter : placed.letters) {
        const glm::vec2 a = hill.clip(glm::vec2(static_cast<float>(letter.left), static_cast<float>(letter.bottom - letter.height)));
        const glm::vec2 b = hill.clip(glm::vec2(static_cast<float>(letter.left + letter.width), static_cast<float>(letter.bottom)));
        menu_logo_letter shown;
        shown.face = rect_from_edges(a.x, b.y, b.x, a.y);
        shown.ground = hill.clip(glm::vec2(0.0f, hill.line(static_cast<float>(letter.left) + 0.5f * static_cast<float>(letter.width)))).y;
        shown.ball = letter.glyph == nullptr;
        layout.letters.push_back(shown);
        // Its edge and side reach a block or two past the face.
        low = glm::min(low, hill.clip(glm::vec2(static_cast<float>(letter.left - 1), static_cast<float>(letter.bottom + 2))));
        high = glm::max(high, hill.clip(glm::vec2(static_cast<float>(letter.left + letter.width + 2),
                                                  static_cast<float>(letter.bottom - letter.height - 1))));
    }
    layout.bounds = ui_rect{0.5f * (low + high), glm::max(0.5f * (high - low), glm::vec2(0.0f))};
    return layout;
}

void draw_menu_ground(overlay_batch& batch, const ui_rect& box, const int block) {
    if (batch.grid.width <= 0 || batch.grid.height <= 0) { return; }
    const hill_shape hill = hill_for(box, batch.grid, block);
    const int top = static_cast<int>(std::floor(hill.foot - hill_rise_blocks)) - blade_blocks - 1;
    draw_pixel_runs(batch, glm::ivec2(0, top * hill.block), glm::ivec2(batch.grid.width, batch.grid.height), hill.block,
                    [&](const glm::ivec2 pixel) -> std::optional<glm::vec3> {
        const glm::ivec2 at = pixel / hill.block;
        if (at.y < hill.grass_top(at.x)) { return std::nullopt; }
        return hill.ground(at);
    });
}

void draw_menu_logo(overlay_batch& batch, const text_assets& text, const ui_rect& box, const int block) {
    if (batch.grid.width <= 0 || batch.grid.height <= 0) { return; }
    const hill_shape hill = hill_for(box, batch.grid, block);
    const name_placement placed = place_name(text.font, decode_utf8(lookup_text(text, text_menu_logo_name)), box, hill);
    if (placed.letters.empty()) { return; }
    const name_cells cells(placed, text.font);
    const auto face = [&](const glm::ivec2 at) { return at.y < hill.grass_top(at.x) ? cells.at(at) : -1; };
    const auto side = [&](const glm::ivec2 at) {
        return face(at) < 0 && face(at - glm::ivec2(1)) >= 0 && at.y < hill.grass_top(at.x);
    };
    const glm::ivec2 from = cells.min() - glm::ivec2(1);
    const glm::ivec2 to = cells.max() + glm::ivec2(5, 3);
    draw_pixel_runs(batch, from * hill.block, to * hill.block, hill.block, [&](const glm::ivec2 pixel) -> std::optional<glm::vec3> {
        const glm::ivec2 at = pixel / hill.block;
        const int letter = face(at);
        if (letter >= 0) {
            const placed_letter& shown = placed.letters[static_cast<std::size_t>(letter)];
            return shown.glyph == nullptr ? ball_color(shown, at) : glyph_color(cells, letter, at);
        }
        if (side(at)) { return side_color; }
        if (at.y < hill.grass_top(at.x)) {
            for (int dy = -1; dy <= 1; ++dy) {
                for (int dx = -1; dx <= 1; ++dx) {
                    const glm::ivec2 near = at + glm::ivec2(dx, dy);
                    if (face(near) >= 0 || side(near)) { return edge_color; }
                }
            }
            return std::nullopt;
        }
        for (const glm::ivec2 reach : shadow_reach) {
            if (face(at - reach) >= 0) { return hill.ground(at) * 0.62f; }
        }
        return std::nullopt;
    });
}
