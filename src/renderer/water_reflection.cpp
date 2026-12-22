#include "renderer/water_reflection.h"
#include "renderer/frustum.h"
#include "renderer/render_data.h"
#include <glm/common.hpp>
#include <glm/vec4.hpp>

std::vector<water_candidate> water_candidates(const render_water& water, const glm::mat4& view_proj, const glm::vec3& eye,
                                              const water_lookup_reach& reach) {
    const view_frustum frustum = make_view_frustum(view_proj);
    std::vector<water_candidate> candidates;
    for (std::size_t i = 0; i < water.levels.size(); ++i) {
        const water_level_range& range = water.levels[i];
        if (!frustum_intersects_aabb(frustum, range.min, range.max)) { continue; }
        bool in_view = false;
        bool covered = false;
        glm::vec2 low(1.0f);
        glm::vec2 high(0.0f);
        for (int c = 0; c < range.cluster_count; ++c) {
            const water_cluster& cluster = water.clusters[static_cast<std::size_t>(range.first_cluster + c)];
            if (!frustum_intersects_aabb(frustum, cluster.min, cluster.max)) { continue; }
            in_view = true;
            if (eye.y <= range.level) { continue; }
            const water_cluster_cover cover = water_cluster_coverage(cluster, range.level, view_proj, eye, reach);
            if (cover.kind == water_cover::outside) { continue; }
            covered = true;
            low = glm::min(low, glm::vec2(cover.rectangle.x, cover.rectangle.y));
            high = glm::max(high, glm::vec2(cover.rectangle.z, cover.rectangle.w));
        }
        // Seen from under it a surface reflects nothing and needs no rectangle.
        if (eye.y <= range.level) {
            if (in_view) { candidates.push_back({i, range.level, 0, glm::vec4(0.0f, 0.0f, 1.0f, 1.0f)}); }
        } else if (covered) {
            candidates.push_back({i, range.level, 0, glm::vec4(low, high)});
        }
    }
    return candidates;
}

std::vector<mirror_candidate> water_mirrors(const std::vector<water_candidate>& candidates) {
    std::vector<mirror_candidate> mirrors;
    mirrors.reserve(candidates.size());
    for (const water_candidate& candidate : candidates) {
        mirrors.push_back({water_plane(candidate.level), candidate.query, candidate.coverage});
    }
    return mirrors;
}

render_remote_avatar mirrored_figure(const render_data& scene) {
    render_remote_avatar figure=*scene.my_figure;
    figure.smoking=scene.smoking;
    figure.drinking=scene.drinking;
    return figure;
}

render_data make_reflected_scene(const render_data& scene,const glm::vec3& eye) {
    render_data reflected=scene;
    reflected.camera_position=eye;
    reflected.dap_hand.reset();
    if(scene.my_figure) {
        reflected.remote_avatars.push_back(mirrored_figure(scene));
        reflected.my_club.reset();
    }
    return reflected;
}
