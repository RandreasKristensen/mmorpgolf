#pragma once

// Which sun and which square of ground the shadow map is drawn for
// (renderer/shadow_map_pass.h), so its texels only move when the sun does.
// The map's grid lies in the sun's frame, so any change of the sun slides it
// across the ground and every small caster is drawn into other texels: the map
// keeps one sun until the real one has turned map_sun_degrees, whatever else
// draws it again, and then fades from the map of the old sun to the new over
// map_fade_seconds. Its square stays put until the camera has gone
// map_recenter_meters across the sun from where it was centred, so walking
// draws it again only every so often. GL-free.

#include "game/lighting_loader.h"
#include "renderer/shadow_map_fit.h"

#include <optional>

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

// This frame's maps: the one drawn now and, while fading from an older sun, that sun's map, which takes
// `previous_share` (1 at the step, 0 once faded) of the shadow.
struct shadow_map_plan {
    glm::vec3 sun{0.0f, 1.0f, 0.0f};  // the map's held sun, towards it
    shadow_map_fit current;
    std::optional<shadow_map_fit> previous;
    float previous_share = 0.0f;
    bool refit = false;  // the sun stepped or the square moved: the held images no longer fit
};

class shadow_map_schedule {
public:
    // The plan for the sun `towards_sun` (unit) seen from `eye` at `seconds` (the renderer's clock; a clock
    // that went back ends a fade), for a map `resolution` texels across.
    shadow_map_plan update(const glm::vec3& towards_sun, const glm::vec3& eye, float seconds, const shadow_style& style,
                           int resolution);
    void forget() { valid_ = false; }

private:
    bool valid_ = false;
    glm::vec3 sun_{0.0f, 1.0f, 0.0f};
    glm::vec3 previous_sun_{0.0f, 1.0f, 0.0f};
    glm::vec3 anchor_{0.0f};
    bool fading_ = false;
    float step_seconds_ = 0.0f;
};

// Where `point` lies on the map of `fit` (0..1 across, and its depth 0..1).
glm::vec3 shadow_map_coords(const shadow_map_fit& fit, const glm::vec3& point);
// The matrix taking the coordinates of `from`'s map to the same world point's on `to`'s.
glm::mat4 shadow_map_between(const shadow_map_fit& from, const shadow_map_fit& to);
