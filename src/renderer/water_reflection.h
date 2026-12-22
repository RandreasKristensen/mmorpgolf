#pragma once

// The ponds' mirrors, GL-free geometry: one plane mirror (renderer/plane_mirror.h)
// per visible water level, cropped to the part of the picture the water's
// lookups reach (renderer/water_crop.h); and the scene every mirror shows.
#include <cstddef>
#include <vector>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>
#include "renderer/plane_mirror.h"
#include "renderer/water_batch.h"
#include "renderer/water_crop.h"

// Indices into `water.levels` (ascending level) with a cluster in the frustum.
std::vector<std::size_t> visible_water_levels(const render_water& water, const glm::mat4& view_proj);

// A level whose surface may show in this view. `query` is a GL occlusion query
// issued this frame for it, or 0 when none was; the mirror and the surface are
// drawn under it as a conditional (never earlier than this frame's result).
// `coverage` is the picture rectangle (u0, v0, u1, v1) its reflection is looked
// up in (water_level_coverage); the whole picture when it cannot be bounded.
struct water_candidate {
    std::size_t index = 0;  // into render_water::levels
    float level = 0.0f;
    unsigned int query = 0;
    glm::vec4 coverage{0.0f, 0.0f, 1.0f, 1.0f};
};
// The levels whose surface can show in `view_proj` from `eye`, with the
// rectangle each one's lookups reach. A level whose clusters all fall outside
// the picture is no candidate, except seen from under it, which needs no mirror.
std::vector<water_candidate> water_candidates(const render_water& water, const glm::mat4& view_proj, const glm::vec3& eye,
                                              const water_lookup_reach& reach);
// Each candidate as the mirror reflection_pass captures: its level's plane.
std::vector<mirror_candidate> water_mirrors(const std::vector<water_candidate>& candidates);

struct render_data;
struct render_remote_avatar;
// The same world seen by the mirror, including my physical figure and its
// gear through the ordinary figure path, without the camera's viewmodel.
render_data make_reflected_scene(const render_data& scene,const glm::vec3& eye);
// My physical figure as the mirror shows it: smoking and drinking what I do.
render_remote_avatar mirrored_figure(const render_data& scene);
