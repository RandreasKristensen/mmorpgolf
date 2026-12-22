#include "renderer/held_props.h"

#include "physics/vector_math.h"
#include "renderer/camera_local.h"

#include <algorithm>
#include <cmath>

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/trigonometric.hpp>

namespace {
// The smoke is a thin stream of wisps from the ember, born one after another
// so it never pops: each starts small and faint at the tip, rises fast then
// slows, growing, curling more the higher it gets and drifting down the wind,
// and fades away (metres, scaled with what is held).
constexpr int smoke_wisp_count = 28;
constexpr float smoke_life_seconds = 2.6f;
constexpr float smoke_rise = 0.45f;
constexpr float smoke_birth_radius = 0.008f;
constexpr float smoke_grown_radius = 0.06f;
constexpr float smoke_curl = 0.035f;
constexpr float smoke_drift = 0.25f;           // at smoke_drift_wind or more
constexpr float smoke_drift_wind = 6.0f;       // metres a second
constexpr float smoke_fade_in = 0.08f;         // of a wisp's life
constexpr float smoke_densest = 0.35f;
constexpr int beer_drop_count = 9;
// Seconds the can takes to tip from held to pouring; the beer runs once it has.
constexpr float pour_tip_seconds = 0.35f;
constexpr float no_glow = 0.0f;

const glm::vec3 frame_ahead(0.0f, 0.0f, 1.0f);

glm::mat4 sphere_at(const glm::vec3& centre, const float radius) {
    return glm::scale(glm::translate(glm::mat4(1.0f), centre), glm::vec3(radius));
}

// What is smoked has its own frame, its model's z from 0 at the filter to 1
// at the tip: stretched evenly from `filter` to `tip`.
glm::mat4 smokable_frame(const glm::vec3& filter, const glm::vec3& tip) {
    const glm::vec3 along = tip - filter;
    const float length = glm::length(along);
    const glm::vec3 direction = safe_normalize(along, frame_ahead);
    const glm::vec3 reference = std::abs(direction.y) > 0.95f ? frame_ahead : world_up;
    const glm::vec3 x = glm::normalize(glm::cross(reference, direction));
    const glm::vec3 y = glm::cross(direction, x);
    glm::mat4 frame(1.0f);
    frame[0] = glm::vec4(x * length, 0.0f);
    frame[1] = glm::vec4(y * length, 0.0f);
    frame[2] = glm::vec4(along, 0.0f);
    frame[3] = glm::vec4(filter, 1.0f);
    return frame;
}

void append_smokable(prop_batch& batch, const prop_holder& holder, const held_use& use, const glow_floors& glow, const glm::vec3& wind) {
    const prop_model& model = *use.model;
    const glm::mat4& frame = holder.frame;
    const float s = holder.scale;
    const float t = std::max(0.0f, use.elapsed);
    const float ember = 0.55f + 0.45f * std::sin(t * 24.0f);
    const glm::mat4 own = frame * glm::scale(glm::mat4(1.0f), glm::vec3(s)) *
        smokable_frame(holder.grip.smokable_filter, holder.grip.smokable_tip);
    append_prop_model(batch, model, own, glow, glm::mix(model.color("ember_dim"), model.color("ember_bright"), ember));

    const glm::vec3 tip_world(own * glm::vec4(model.point("smoke"), 1.0f));
    const glm::vec3 right = safe_normalize(horizontal(glm::vec3(frame[0])), glm::vec3(1.0f, 0.0f, 0.0f));
    const glm::vec3 ahead = safe_normalize(horizontal(glm::vec3(frame[2])), glm::vec3(0.0f, 0.0f, 1.0f));
    const glm::vec3 level_wind = horizontal(wind);
    const glm::vec3 downwind =
        safe_normalize(level_wind, glm::vec3(0.0f)) * (smoke_drift * std::min(glm::length(level_wind) / smoke_drift_wind, 1.0f));
    for (int i = 0; i < smoke_wisp_count; ++i) {
        const float f = static_cast<float>(i);
        const float age = std::fmod(t / smoke_life_seconds + f / static_cast<float>(smoke_wisp_count), 1.0f);
        const float risen = smoke_rise * (1.0f - (1.0f - age) * (1.0f - age));
        const float curl = smoke_curl * age;
        const glm::vec3 wander = right * (std::sin(t * 1.3f + f * 2.1f + age * 6.0f) * curl) +
            ahead * (std::cos(t * 1.1f + f * 1.3f + age * 5.0f) * curl);
        const glm::vec3 wisp = tip_world + (world_up * risen + wander + downwind * std::pow(age, 1.5f)) * s;
        const float fade = std::min(age / smoke_fade_in, 1.0f) * std::pow(1.0f - age, 1.5f);
        batch.append(prop_mesh::sphere, sphere_at(wisp, glm::mix(smoke_birth_radius, smoke_grown_radius, age) * s),
                     model.color("smoke"), no_glow, smoke_densest * fade);
    }
}

void append_drinkable(prop_batch& batch, const prop_holder& holder, const held_use& use, const glow_floors& glow) {
    const prop_model& model = *use.model;
    const float s = holder.scale;
    const glm::mat4 frame = held_can_frame(holder, use.elapsed);
    append_prop_model(batch, model, frame, glow);
    const float t = std::max(0.0f, use.elapsed);
    if (t < pour_tip_seconds) {
        return;
    }

    // The beer runs over the lip on the opening's side and falls down the
    // world, whichever way the frame tilts.
    const glm::vec3 lip(frame * glm::vec4(model.point("pour"), 1.0f));
    const glm::vec3 out = safe_normalize(horizontal(-glm::vec3(frame[2])), -glm::vec3(holder.frame[2]));
    const float run = t - pour_tip_seconds;
    for (int i = 0; i < beer_drop_count; ++i) {
        const float f = static_cast<float>(i);
        const float fall = std::fmod(run * 1.6f + f / static_cast<float>(beer_drop_count), 1.0f);
        const float wobble = std::sin(t * 13.0f + f * 2.3f) * 0.012f;
        const glm::vec3 drop = lip + (out * (fall * 0.16f + wobble) - world_up * (fall * fall * 0.70f)) * s;
        const bool foam = i % 4 == 0;
        batch.append(prop_mesh::sphere, sphere_at(drop, (0.042f - fall * 0.016f) * s), model.color(foam ? "foam" : "beer"),
                     no_glow, std::clamp(0.88f - fall * 0.5f, 0.3f, 0.88f));
    }
}
}

glm::mat4 held_can_frame(const prop_holder& holder, const float drink_elapsed) {
    const float s = holder.scale;
    const float t = std::max(0.0f, drink_elapsed);
    const float tipped = glm::smoothstep(0.0f, pour_tip_seconds, t);
    const can_pose& held = holder.grip.can_held;
    const can_pose& pouring = holder.grip.can_pouring;
    const float bob = std::sin(t * 9.0f) * 0.035f;
    const glm::vec3 centre = glm::mix(held.centre, pouring.centre, tipped) + glm::vec3(0.0f, bob, 0.0f);
    return holder.frame * posed_model(centre * s, glm::mix(held.top, pouring.top, tipped),
                                      glm::mix(held.front, pouring.front, tipped), glm::vec3(s));
}

held_grip item_use_grip() {
    held_grip grip;
    grip.smokable_filter = glm::vec3(0.08f, -0.42f, 0.78f);
    grip.smokable_tip = glm::vec3(0.30f, -0.47f, 1.12f);
    grip.can_held = can_pose{glm::vec3(-0.24f, -0.50f, 0.82f), glm::vec3(-0.174f, 0.975f, -0.137f), glm::vec3(0.0f, 0.139f, 0.990f)};
    grip.can_pouring = can_pose{glm::vec3(-0.22f, -0.32f, 0.86f), glm::vec3(0.15f, 0.62f, -0.77f), glm::vec3(0.0f, 0.78f, 0.62f)};
    return grip;
}

prop_holder camera_prop_holder(const glm::vec3& camera_position,
                               const glm::vec3& camera_target,
                               const std::optional<held_use> smokable,
                               const std::optional<held_use> drinkable) {
    prop_holder holder;
    holder.frame = camera_view_frame(camera_position, camera_target);
    holder.smokable = smokable;
    holder.drinkable = drinkable;
    return holder;
}

void append_held_props(prop_batch& batch, const prop_holder& holder, const glow_floors& glow, const glm::vec3& wind) {
    if (holder.smokable && holder.smokable->model != nullptr) {
        append_smokable(batch, holder, *holder.smokable, glow, wind);
    }
    if (holder.drinkable && holder.drinkable->model != nullptr) {
        append_drinkable(batch, holder, *holder.drinkable, glow);
    }
}
