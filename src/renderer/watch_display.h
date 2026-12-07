#pragma once

// The watch's scene text: one cached font texture for the place's minute,
// drawn in each wrist's moving frame. Static course boards are untouched.
#include "renderer/hole_sign_renderer.h"
#include "renderer/render_data.h"

#include <optional>
#include <string>
#include <vector>
#include <glm/mat4x4.hpp>

class watch_display {
public:
    explicit watch_display(gl_storage storage = {}) : painter_(storage) {}
    bool init(const std::string& vertex, const std::string& fragment);
    void shutdown();
    void prepare(const render_data& data, const text_assets& text, const prop_catalog& props);
    void draw(const glm::mat4& view_proj, bool reflected, frame_profile* profile);

private:
    hole_sign_renderer painter_;
    render_hole_signs face_;
    std::string label_;
    std::vector<glm::mat4> others_;
    std::optional<glm::mat4> mine_;
    glm::mat4 mine_read_{1.0f};  // mine as I read it (watch_pose.h read_watch_frame)
    float magnification_ = 0.0f;
    bool active_ = false;
};
