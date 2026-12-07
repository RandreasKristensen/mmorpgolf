#include "renderer/menu_backdrop.h"

#include "physics/vector_math.h"

#include <glm/gtc/matrix_transform.hpp>

void frame_menu_backdrop(render_data& data) {
    data.camera_position = data.area_center;
    data.camera_target = data.camera_position + world_up;
    data.camera_underwater = false;
    data.camera_water_level = 0.0f;
    data.show_hud = false;
    data.show_rangefinder = false;
    data.show_course_map = false;
    data.show_scorecard = false;
    data.show_course_results = false;
    data.book.reset();
    data.god_menu.reset();
    data.vignettes.clear();
}

glm::mat4 menu_backdrop_view(const render_data& data) {
    // World up is the look direction, so north supplies a stable screen up.
    return glm::lookAt(data.camera_position, data.camera_target, glm::vec3(0.0f, 0.0f, -1.0f));
}
