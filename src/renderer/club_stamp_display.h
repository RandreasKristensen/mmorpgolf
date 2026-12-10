#pragma once

// The stamps on clubs' soles (a club model's `stamp`, game/prop_loader.h): one
// small face per stamp painted with the pixel font like a prop board, drawn in
// each nearby club's moving frame as the frame's props placed it
// (renderer/prop_batch.h prop_stamp), turned about its face to read most
// nearly left to right from the eye (a long one only end over end, along the
// sole it fits); only its letters show.
// Too small to read further off, so only those within reach of the eye are
// drawn.

#include "renderer/hole_sign_renderer.h"
#include "renderer/prop_batch.h"

#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

class club_stamp_display {
public:
    explicit club_stamp_display(gl_storage storage = {}) : painter_(storage) {}
    bool init(const std::string& vertex, const std::string& fragment);
    void shutdown();
    void prepare(const prop_batch& batch, const text_assets& text, const glm::vec3& eye, const glm::vec3& target);
    void draw(const glm::mat4& view_proj, frame_profile* profile);

private:
    hole_sign_renderer painter_;
    render_hole_signs faces_;
    std::vector<std::string> keys_;  // what each face shows, as stamp_key gives it
    std::vector<prop_board> boards_;  // and how, one per key
    std::vector<std::pair<std::size_t, glm::mat4>> shown_;
};
