#include "renderer/watch_display.h"

#include "game/model_kinds.h"
#include "renderer/watch_pose.h"

bool watch_display::init(const std::string& vertex, const std::string& fragment) {
    shutdown();
    return painter_.init(vertex, fragment);
}

void watch_display::shutdown() {
    painter_.shutdown(); face_ = {}; label_.clear(); others_.clear(); mine_.reset(); active_ = false;
}

void watch_display::prepare(const render_data& data, const text_assets& text, const prop_catalog& props) {
    others_.clear(); mine_.reset(); active_ = false;
    const auto found = props.find(wristwatch_model);
    if (found == props.end() || data.watch_clock.empty()) { return; }
    const prop_model& model = found->second;
    magnification_ = model.number("first_person_magnification");
    if (data.watch_clock != label_) {
        play_area placed;
        placed.props.push_back({wristwatch_model, glm::vec3(0)});
        const auto boards = prop_boards(placed, props, {data.watch_clock});
        face_ = build_render_hole_signs({}, {}, boards, text, {}, model, face_.revision + 1);
        label_ = data.watch_clock;
    }
    for (auto& face : face_.signs) { face.glow = data.glow.display; }
    for (const auto& figure : data.remote_avatars) {
        if (figure.watch) { others_.push_back(figure.watch->frame); }
    }
    for (const auto& body : data.lying_bodies) {
        if (body.watch) { others_.push_back(*body.watch); }
    }
    if (data.my_figure && data.my_figure->watch) {
        mine_ = data.my_figure->watch->frame;
        mine_read_ = read_watch_frame(*data.my_figure->watch, data.camera_position, magnification_);
    }
    active_ = true;
}

void watch_display::draw(const glm::mat4& view_proj, const bool reflected, frame_profile* profile) {
    if (!active_) { return; }
    for (const auto& frame : others_) { painter_.draw(&face_, view_proj, profile, frame); }
    if (mine_) {
        painter_.draw(&face_, view_proj, profile, reflected ? *mine_ : mine_read_);
    }
}
