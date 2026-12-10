#include "renderer/club_stamp_display.h"

#include "physics/vector_math.h"

#include <algorithm>
#include <cstdint>
#include <iterator>

#include <glm/geometric.hpp>

namespace {
// Stamps further than this from the eye (world units) are not drawn.
constexpr float stamp_reach = 3.0f;
// A stamp no wider than this many times its height may turn a quarter.
constexpr float stamp_square_share = 1.8f;
// The face just off the sole, so it never fights it for depth.
constexpr float stamp_proud = 0.0006f;

std::string stamp_key(const prop_model& club) {
    const auto number = [](const glm::vec3& v) {
        return std::to_string(v.x) + "," + std::to_string(v.y) + "," + std::to_string(v.z) + ";";
    };
    return club.stamp + ";" + number(club.point("stamp_size")) + number(club.color("sole")) + number(club.color("stamp"));
}

// The face at the origin facing +z, read along +x.
prop_board stamp_board(const prop_model& club) {
    prop_board board;
    board.half_size = glm::vec2(club.point("stamp_size")) * 0.5f;
    board.paint = club.color("sole");
    board.label = club.stamp;
    board.ink = club.color("stamp");
    board.proud = stamp_proud;
    return board;
}
}

bool club_stamp_display::init(const std::string& vertex, const std::string& fragment) {
    shutdown();
    return painter_.init(vertex, fragment);
}

void club_stamp_display::shutdown() {
    painter_.shutdown();
    faces_ = {};
    keys_.clear();
    boards_.clear();
    shown_.clear();
}

void club_stamp_display::prepare(const prop_batch& batch, const text_assets& text, const glm::vec3& eye,
                                 const glm::vec3& target) {
    shown_.clear();
    const glm::vec3 ahead = safe_normalize(target - eye, glm::vec3(0.0f, 0.0f, 1.0f));
    const glm::vec3 screen_right = safe_normalize(glm::cross(ahead, world_up), glm::vec3(1.0f, 0.0f, 0.0f));
    const prop_model* added = nullptr;
    for (const prop_stamp& stamp : batch.stamps()) {
        if (glm::length(glm::vec3(stamp.frame[3]) - eye) > stamp_reach) {
            continue;
        }
        const std::string key = stamp_key(*stamp.model);
        auto found = std::find(keys_.begin(), keys_.end(), key);
        if (found == keys_.end()) {
            keys_.push_back(key);
            boards_.push_back(stamp_board(*stamp.model));
            found = std::prev(keys_.end());
            added = stamp.model;
        }
        // Turned about its face to read most nearly left to right: a quarter at
        // a time when it is near square, else only end over end, so a long
        // stamp keeps along the narrow sole it fits.
        const glm::vec3 size = stamp.model->point("stamp_size");
        const bool squarish = size.x <= size.y * stamp_square_share;
        glm::mat4 frame = stamp.frame;
        glm::mat4 turned = frame;
        for (int quarter = 1; quarter < 4; ++quarter) {
            const glm::vec4 across = turned[0];
            turned[0] = turned[1];
            turned[1] = -across;
            const bool allowed = squarish || quarter == 2;
            if (allowed && glm::dot(glm::vec3(turned[0]), screen_right) > glm::dot(glm::vec3(frame[0]), screen_right)) { frame = turned; }
        }
        shown_.emplace_back(static_cast<std::size_t>(found - keys_.begin()), frame);
    }
    // A stamp not seen before: every face painted again, in the order of keys_.
    if (added != nullptr) {
        faces_ = build_render_hole_signs({}, {}, boards_, text, {}, *added, faces_.revision + 1);
        // Only the letters show, struck into the metal: the rest of each face is clear.
        for (std::size_t i = 0; i < faces_.signs.size() && i < boards_.size(); ++i) {
            std::vector<std::uint8_t>& pixels = faces_.signs[i].face.pixels;
            const glm::vec3 ground = boards_[i].paint * 255.0f;
            const glm::vec3 ink = boards_[i].ink.value_or(glm::vec3(0.0f)) * 255.0f;
            for (std::size_t at = 0; at + 3 < pixels.size(); at += 4) {
                const glm::vec3 texel(pixels[at], pixels[at + 1], pixels[at + 2]);
                pixels[at + 3] = glm::distance(texel, ink) < glm::distance(texel, ground) ? 255 : 0;
            }
        }
    }
}

void club_stamp_display::draw(const glm::mat4& view_proj, frame_profile* profile) {
    for (const auto& [face, frame] : shown_) {
        painter_.draw(&faces_, view_proj, profile, frame, face);
    }
}
