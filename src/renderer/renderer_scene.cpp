#include "renderer/renderer.h"
#include "renderer/pixel_floor.h"
#include "renderer/gl_loader.h"
#include "renderer/prop_glow.h"
#include <algorithm>
#include <cmath>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

void renderer::render_menu_sky(const glm::mat4& view, const glm::mat4& proj, const render_data& data, const int block,
                               frame_profile* profile) {
    const int width = (picture_.width + block - 1) / block;
    const int height = (picture_.height + block - 1) / block;
    const bool sized = (menu_sky_fbo_.width() == width && menu_sky_fbo_.height() == height) ||
        menu_sky_fbo_.init(width, height, framebuffer_format{framebuffer_color::hdr, framebuffer_depth::drawn, false, false});
    if (sized) {
        menu_sky_fbo_.bind();
        glViewport(0, 0, width, height);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        render_scene(view, proj, data, draw_target{menu_sky_fbo_.id(), width, height, false}, profile);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, menu_sky_fbo_.id());
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, scene_fbo_.id());
        glBlitFramebuffer(0, 0, width, height, 0, picture_.height - height * block, width * block, picture_.height,
                          GL_COLOR_BUFFER_BIT, GL_NEAREST);
    }
    scene_fbo_.bind();
    glViewport(0, 0, picture_.width, picture_.height);
}

void renderer::render_scene(const glm::mat4& view, const glm::mat4& proj, const render_data& data, const draw_target& target,
                            frame_profile* profile, const scene_kind kind, const mirror_view* mirror, const hidden_disc& hidden) {
    const bool reflected = kind == scene_kind::water_mirror || kind == scene_kind::cart_mirror;
    const bool menu = data.startup_menu.screen != startup_menu_screen::none;
    if (!reflected && !menu) { capture_cart_mirror(view, proj, data, target, profile); }
    const glm::mat4 view_proj = proj * view;
    const float lowest_terrain = data.terrain_mesh != nullptr && data.terrain_mesh->bounds.valid
        ? data.terrain_mesh->bounds.min.y
        : data.area_center.y;
    const render_sky_weather& weather = data.lighting.weather;
    scene_haze haze = backdrop_pass_.prepare(data.backdrop, data.camera_position, data.area_extent, data.lighting.haze_tint);
    haze.mist_floor = lowest_terrain;
    if (mirror) { haze.mirror_plane = mirror->plane; }
    lighting_uniforms_.upload(data.lighting,
                              weathered_haze(haze, weather_haze{weather.haze_gain, weather.haze_distance_share, weather.haze_grey}),
                              data.lights, profile);
    if (menu) {
        cull_stats_ = {};
        gpu_timers_.begin(gpu_profile_stage::sky);
        backdrop_pass_.draw(view, proj, data.clock_seconds, data.weather.lightning);
        gpu_timers_.end();
        gpu_timers_.begin(gpu_profile_stage::weather);
        weather_renderer_.draw(data.weather, view_proj, profile);
        world_bolt_renderer_.draw(data.weather.lightning, data.camera_position, view_proj, profile);
        gpu_timers_.end();
        return;
    }
    gpu_timers_.begin(gpu_profile_stage::terrain);
    terrain_shader_.use();
    terrain_shader_.set_vec2("u_patch_look", glm::vec2(grass_style_.patch_share, grass_style_.patch_meters));
    terrain_shader_.set_vec3("u_fibre_fairway", glm::vec3(grass_style_.fibre_fairway_meters, grass_style_.fibre_fairway_shade, grass_style_.fibre_fairway_slope));
    terrain_shader_.set_float("u_lamp_cap", grass_style_.lamp_light_cap);
    terrain_shader_.set_vec3("u_pond_bed", colors_.ground.pond_bed);
    terrain_shader_.set_vec3("u_fibre_green", glm::vec3(grass_style_.fibre_green_meters, grass_style_.fibre_green_shade, grass_style_.fibre_green_slope));
    grass_texture_.bind(1);
    path_texture_.bind(6);
    shadow_map_pass_.bind(terrain_shader_, shadow_map_unit);

    // Backdrop ground under the whole area so the horizon is never empty.
    const float ground_extent = std::max(1.0f, data.area_extent * 2.0f);
    const glm::mat4 ground_model = glm::scale(
        glm::translate(glm::mat4(1.0f), glm::vec3(data.area_center.x, lowest_terrain - 2.0f, data.area_center.z)),
        glm::vec3(ground_extent, 1.0f, ground_extent));
    set_terrain_draw_state(terrain_shader_, ground_model, view_proj, colors_.ground.backdrop, 1.0f, 0.0f, false);
    glBindVertexArray(ground_.vao);
    glDrawArrays(GL_TRIANGLES, 0, ground_.vertex_count);
    record_draw_call(profile);

    view_frustum frustum = make_view_frustum(view_proj);
    frustum.hidden = hidden;
    const render_lod_view ground_lod = make_render_lod_view(
        data.camera_position, proj, target.height,
        reflected ? terrain_lod_style_.mirror_max_error_pixels : 0.0f);
    const terrain_cull_stats terrain_stats =
        terrain_renderer_.draw(terrain_shader_, data.terrain_mesh, data.material_overlay_mesh, view_proj, frustum,
                               overlay_depth::pulled_forward, ground_lod, profile);
    cull_stats_ = renderer_cull_stats{terrain_stats.terrain, terrain_stats.material_overlay, false};
    const std::array<glm::vec4, 2> glow = glow_floor_table(colors_.glow);
    gpu_timers_.end();
    gpu_timers_.begin(gpu_profile_stage::shadows);
    blob_shadow_renderer_.draw(data.tree_shadows, data.tree_shadows_revision, data.blob_shadows, view_proj, profile);
    gpu_timers_.end();

    gpu_timers_.begin(gpu_profile_stage::trees);
    tree_renderer_.shader().use();
    shadow_map_pass_.bind(tree_renderer_.shader(), shadow_map_unit);
    tree_renderer_.image_shader().use();
    shadow_map_pass_.bind(tree_renderer_.image_shader(), shadow_map_unit);
    tree_renderer_.leaf_shader().use();
    shadow_map_pass_.bind(tree_renderer_.leaf_shader(), shadow_map_unit);
    cull_stats_.trees_visible =
        tree_renderer_.draw(view_proj, frustum, data.clock_seconds, glm::vec2(data.weather.surface_wind.x, data.weather.surface_wind.z), profile,
                            tree_eye{data.camera_position, proj[1][1] * 0.5f * static_cast<float>(target.height),
                                     static_cast<float>(target.width) * static_cast<float>(target.height),
                                     !lighting_uniforms_.lights().empty()});
    hole_sign_renderer_.draw(data.hole_signs, view_proj, profile);
    watch_display_.draw(view_proj, reflected, profile);
    club_stamps_.draw(view_proj, profile);
    fence_renderer_.draw_posts(data.fences, view_proj, profile);
    floodlight_renderer_.draw(data.floodlights, view_proj, profile);
    gpu_timers_.end();

    cup_renderer_.draw(cup_batch_, marker_view::scene, view_proj, glow, profile);
    const marker_view markers = reflected ? marker_view::mirror : kind == scene_kind::zoom ? marker_view::zoom : marker_view::scene;
    world_marker_renderer_.draw(world_marker_batch_, markers, view_proj, glow, profile,
                                glm::vec4(data.camera_position, 2.0f / (proj[1][1] * target.height)));

    // Behind everything solid, before anything blends over it.
    gpu_timers_.begin(gpu_profile_stage::sky);
    backdrop_pass_.draw(view, mirror ? mirror->sky_projection : proj, data.clock_seconds, data.weather.lightning,
                        kind == scene_kind::water_mirror);
    gpu_timers_.end();

    draw_scene_props(kind, view_proj, false, profile);
    if (data.show_ball) {
        const float radius = ball_draw_radius(data.ball_visual_radius_meters, data.ball_position, data.camera_position,
                                               2.0f / (proj[1][1] * target.height));
        const glm::mat4 ball_model = glm::scale(glm::translate(glm::mat4(1.0f),
            ball_draw_center(data.ball_position, data.ball_visual_radius_meters, radius)), glm::vec3(radius));
        ball_shader_.use();
        ball_shader_.set_mat4("u_mvp", view_proj * ball_model);
        ball_shader_.set_mat4("u_model", ball_model);
        ball_shader_.set_vec3("u_color", colors_.markers.ball);
        ball_shader_.set_float("u_glow", colors_.glow.ball);
        glBindVertexArray(ball_.vao);
        glDrawArrays(GL_TRIANGLES, 0, ball_.vertex_count);
        record_draw_call(profile);
        glBindVertexArray(0);
    }

    // Far blades are faint and blend, so they go over everything solid and the
    // sky, never over the cleared colour along the ground's horizon.
    grass_renderer_.draw(grass_frame{data.grass, view_proj,
                                     data.camera_position,
                                     colors_.ground.rough, glm::vec2(data.weather.surface_wind.x, data.weather.surface_wind.z),
                                     data.clock_seconds, target.height, hidden, &data.grass_cleared},
                         grass_style_, shadow_map_pass_, shadow_map_unit, gpu_timers_, profile);

    // After the sky and the grass: smoke and beer blend over them.
    draw_scene_props(kind, view_proj, true, profile);
    render_flight_path(view, proj, data, target, profile);
    std::vector<water_candidate> candidates;
    if (!reflected && data.water && !data.water->triangles.empty()) {
        gpu_timers_.begin(gpu_profile_stage::reflection);
        candidates = water_renderer_.candidates(data.water, view_proj, data.camera_position, water_style_, data.weather, profile);
        const auto main_cull=cull_stats_;
        if (!reflection_pass_.draw(view, proj, data.camera_position, target, water_mirrors(candidates),
            [&](const mirror_view& pond) {
                const bool zoom = profile && profile->work.active_pass == profile_pass::zoom;
                const profile_pass_scope pass(profile, zoom ? profile_pass::zoom_reflection : profile_pass::reflection);
                const render_data mirrored=make_reflected_scene(data,pond.eye);
                render_scene(pond.view,pond.projection,mirrored,pond.target,profile,scene_kind::water_mirror,&pond);
            }, profile)) {SDL_Log("Cannot allocate the water reflection target.");}
        cull_stats_=main_cull;
        lighting_uniforms_.upload(data.lighting,
            weathered_haze(haze,weather_haze{weather.haze_gain,weather.haze_distance_share,weather.haze_grey}),data.lights,profile);
        gpu_timers_.end();
    }
    // Water and nets blend over everything solid, the ball included.
    if (!reflected) {
        water_renderer_.draw_surfaces(data.water, candidates, view_proj, target, water_style_, data.weather, reflection_pass_.surfaces(),
                                      data.clock_seconds, gpu_timers_, profile);
    }
    fence_renderer_.draw_nets(data.fences, view_proj, profile);
    gpu_timers_.begin(gpu_profile_stage::weather);
    weather_renderer_.draw(data.weather, view_proj, profile);
    if (!reflected) {
        world_bolt_renderer_.draw(data.weather.lightning, data.camera_position, view_proj, profile);
    }
    gpu_timers_.end();
}

void renderer::capture_cart_mirror(const glm::mat4& view, const glm::mat4& proj, const render_data& data,
                                   const draw_target& target, frame_profile* profile) {
    const std::optional<cart_mirror>& glass = prop_frame_.mirror();
    const std::optional<glm::vec4> coverage = glass ? cart_mirror_coverage(*glass, proj * view) : std::nullopt;
    if (!coverage) {
        cart_mirror_pass_.draw(view, proj, data.camera_position, target, {}, [](const mirror_view&) {}, profile);
        return;
    }
    // The ponds' stage: the same real scene, mirrored by the glass instead.
    gpu_timers_.begin(gpu_profile_stage::reflection);
    if (!cart_mirror_pass_.draw(view, proj, data.camera_position, target, {mirror_candidate{glass->plane, 0, *coverage}},
        [&](const mirror_view& reflected) {
            const bool zoom = profile && profile->work.active_pass == profile_pass::zoom;
            const profile_pass_scope pass(profile, zoom ? profile_pass::zoom_reflection : profile_pass::reflection);
            render_scene(reflected.view, reflected.projection, make_reflected_scene(data, reflected.eye), reflected.target, profile,
                         scene_kind::cart_mirror, &reflected);
        }, profile)) { SDL_Log("Cannot allocate the cart mirror target."); }
    gpu_timers_.end();
}

bool renderer::water_may_show(const render_data& data, const glm::mat4& view_proj) const {
    if (data.water == nullptr || data.water->triangles.empty()) {
        return false;
    }
    const water_lookup_reach reach =
        water_reflection_reach(water_style_, glm::length(data.weather.surface_wind), data.weather.surface_rain);
    return !water_candidates(*data.water, view_proj, data.camera_position, reach).empty();
}

void renderer::finish_profile(const frame_profile_sink& sink) {
    auto* frame = allocations_.frame;
    allocations_.frame = nullptr;
    if (frame) {
        frame->visible_chunks = cull_stats_.terrain.chunks_visible + cull_stats_.material_overlay.chunks_visible;
        frame->culled_chunks = cull_stats_.terrain.chunks_culled + cull_stats_.material_overlay.chunks_culled;
        frame->chunk_draw_ranges = cull_stats_.terrain.draw_ranges + cull_stats_.material_overlay.draw_ranges;
        frame->chunk_indices_drawn = cull_stats_.terrain.indices_drawn + cull_stats_.material_overlay.indices_drawn;
        frame->chunk_indices_total = cull_stats_.terrain.indices_total + cull_stats_.material_overlay.indices_total;
        frame->trees_visible = cull_stats_.trees_visible;
        frame->gpu_texture_bytes = allocations_.textures.bytes();
        frame->gpu_buffer_bytes = allocations_.buffers.bytes();
        frame->gpu_renderbuffer_bytes = allocations_.renderbuffers.bytes();
        gpu_timers_.finish(*frame, sink);
    }
}
