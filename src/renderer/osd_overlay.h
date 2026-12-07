#pragma once

// The camcorder-style OSD at address, drawn into the overlay batch on the
// tape target's own pixels: the shot preview's start line as a crisp stepped
// line, white with a one-pixel black edge so it reads in day, night, rain and
// fog, fading out where it ends (the swing dial is renderer/swing_dial.h).
// GL-free.

#include "game/text_assets.h"
#include "renderer/overlay_batch.h"
#include "renderer/render_data.h"

#include <optional>

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>

// A line of whole target pixels from `a` to `b` (overlay clip space): a
// black edge one pixel round it, then the line itself.
void draw_osd_line(overlay_batch& batch, glm::vec2 a, glm::vec2 b);

// The preview over the world as `view_proj` sees it: data.osd_line, fading
// out towards its end.
void draw_shot_preview(overlay_batch& batch, const render_data& data, const glm::mat4& view_proj);

// The putt's backswing on the ground (data.putt_meter): its whole track dim,
// lit out to the dialled length.
void draw_putt_meter(overlay_batch& batch, const render_data& data, const glm::mat4& view_proj);

// Each of the green's read dots as one OSD pixel where `view_proj` sees it.
void draw_green_read(overlay_batch& batch, const std::vector<render_read_dot>& dots, const glm::mat4& view_proj);

// Each world segment as an OSD line, where `view_proj` sees it.
void draw_world_segments(overlay_batch& batch, const std::vector<std::pair<glm::vec3, glm::vec3>>& segments,
                         const glm::mat4& view_proj);
