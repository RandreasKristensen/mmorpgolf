#include "renderer/remote_avatar_batch.h"

#include "physics/vector_math.h"
#include "renderer/camera_local.h"
#include "renderer/figure_shape.h"
#include "renderer/primitive_mesh.h"
#include "renderer/swing_club.h"
#include "renderer/swing_pose.h"


#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <glm/gtc/matrix_transform.hpp>
#include <glm/trigonometric.hpp>

namespace {
constexpr float no_glow = 0.0f;
// The figure's parts as fractions of its height (figure_shape.h has its arms).
constexpr float figure_head_radius = 0.085f;
// The mouth, from the middle of the head: low on its front.
const glm::vec3 figure_mouth(0.0f, -0.035f, 0.08f);
// What a figure holds: larger than life, so it reads from afar.
constexpr float figure_prop_scale = 0.4f;

constexpr std::size_t quad_vertex_count = 6;
constexpr std::size_t figure_cylinder_count = 9;  // legs, torso, upper and lower arms, neck, cap
constexpr std::size_t seated_cylinder_count = 11;  // thighs, shins, torso, upper and lower arms, neck, cap
constexpr std::size_t figure_sphere_count = 3;    // head, shoes
constexpr std::size_t figure_quad_count = 1;      // cap brim

// Where the figure's limbs go, in its frame (x left, y up, z forward) as
// fractions of its height: the left one, the right mirrored.
const glm::vec3 hip(0.07f, 0.46f, 0.0f);
const glm::vec3 foot(0.07f, 0.0f, 0.0f);
const glm::vec3 shoe(0.07f, 0.05f, 0.03f);
// Sat at a cart's wheel (cart_batch.h): on its seat, feet on its floor.
const glm::vec3 seated_hip(0.07f, 0.45f, 0.0f);
const glm::vec3 seated_knee(0.07f, 0.45f, 0.24f);
const glm::vec3 seated_foot(0.07f, 0.30f, 0.27f);
const glm::vec3 seated_shoe(0.07f, 0.30f, 0.31f);
// Crouched (handling a bag, reading the green): this far down at full bend
// (of the height), the knees out ahead of the feet by this much.
constexpr float crouch_knee_ahead = 0.16f;
constexpr float leg_radius = 0.06f;
constexpr float shoe_radius = 0.05f;

glm::vec3 mirrored(const glm::vec3& left) {
    return glm::vec3(-left.x, left.y, left.z);
}

std::size_t figure_vertices(const std::size_t cylinders) {
    return cylinders * make_cylinder_positions(primitive_cylinder_segments).size() +
           figure_sphere_count * make_sphere_positions(primitive_sphere_latitude_segments, primitive_sphere_longitude_segments).size() +
           figure_quad_count * quad_vertex_count;
}

// Draws parts in a figure's own frame: feet at the origin, facing along its
// yaw, sizes as fractions of its height.
class figure_painter {
public:
    figure_painter(world_marker_batch& batch, const glm::vec3& feet, const float yaw, const float height)
        : batch_(batch), feet_(feet), forward_(yaw_direction(yaw)), left_(yaw_left(forward_)), h_(height) {}

    void cylinder(const glm::vec3& centre, const glm::vec3& rotation, const glm::vec3& scale, const glm::vec3& color) const {
        batch_.append_instance(prop_mesh::cylinder, local_cylinder_model(feet_, feet_ + forward_, centre * h_, rotation, scale * h_),
                               color, no_glow);
    }
    void sphere(const glm::vec3& centre, const float radius, const glm::vec3& color) const {
        batch_.append_instance(prop_mesh::sphere, local_sphere_model(feet_, feet_ + forward_, centre * h_, radius * h_), color, no_glow);
    }
    void limb(const glm::vec3& from, const glm::vec3& to, const float radius, const glm::vec3& color) const {
        batch_.append_instance(prop_mesh::cylinder, local_segment_model(feet_, feet_ + forward_, from * h_, to * h_, radius * h_),
                               color, no_glow);
    }
    void panel(const glm::vec3& centre, const glm::vec3& rotation, const glm::vec2& half_size, const glm::vec3& color) const {
        batch_.append_instance(prop_mesh::quad, local_panel_model(feet_, feet_ + forward_, centre * h_, rotation, half_size * h_),
                               color, no_glow);
    }
    // A point in the frame, as fractions of the height, in the world; and a direction.
    glm::vec3 world(const glm::vec3& local) const {
        return feet_ + world_direction(local) * h_;
    }
    glm::vec3 world_direction(const glm::vec3& local) const {
        return left_ * local.x + world_up * local.y + forward_ * local.z;
    }
    // A world point in the frame, as fractions of the height.
    glm::vec3 local(const glm::vec3& world) const {
        const glm::vec3 offset = world - feet_;
        return glm::vec3(glm::dot(offset, left_), offset.y, glm::dot(offset, forward_)) / h_;
    }

private:
    world_marker_batch& batch_;
    glm::vec3 feet_;
    glm::vec3 forward_;
    glm::vec3 left_;
    float h_;
};

// Torso, neck, head and cap, bent forward `bend` radians from the hips
// (figure_shape.h). Seen from its own eyes none of it is drawn: they would
// stand between the eyes and the ball.
void append_upper_body(const figure_painter& figure, const float bend, const figure_view view, const glm::vec3& shirt,
                       const glm::vec3& cap, const glm::vec3& skin) {
    if (view == figure_view::own_eyes) {
        return;
    }
    const glm::vec3 tilt(bend, 0.0f, 0.0f);
    figure.cylinder(bent_at_hips(glm::vec3(0.0f, 0.63f, 0.0f), bend), tilt, glm::vec3(0.15f, 0.36f, 0.11f), shirt);
    figure.cylinder(bent_at_hips(glm::vec3(0.0f, 0.83f, 0.0f), bend), tilt, glm::vec3(0.04f, 0.06f, 0.04f), skin);
    figure.sphere(bent_at_hips(glm::vec3(0.0f, figure_head_height, 0.0f), bend), figure_head_radius, skin);
    figure.cylinder(bent_at_hips(glm::vec3(0.0f, 0.965f, 0.0f), bend), tilt, glm::vec3(0.09f, 0.04f, 0.09f), cap);
    figure.panel(bent_at_hips(glm::vec3(0.0f, 0.95f, 0.11f), bend), glm::vec3(glm::radians(90.0f) + bend, 0.0f, 0.0f),
                 glm::vec2(0.07f, 0.05f), cap);
}

// Short sleeves: the upper arm in the shirt, the forearm bare.
struct arm_colors {
    glm::vec3 sleeve{0.0f};
    glm::vec3 skin{0.0f};
};
// An arm bent at its elbow (world points); from its own eyes the forearm alone.
void append_bent_arm(const figure_painter& figure, const glm::vec3& shoulder, const glm::vec3& elbow, const glm::vec3& wrist,
                     const arm_colors& colors, const figure_view view) {
    if (view == figure_view::whole) { figure.limb(figure.local(shoulder), figure.local(elbow), figure_arm_radius, colors.sleeve); }
    figure.limb(figure.local(elbow), figure.local(wrist), figure_arm_radius, colors.skin);
    figure.sphere(figure.local(elbow), figure_arm_radius, colors.skin);
}
// A straight arm (figure frame), its elbow halfway; from its own eyes the forearm alone.
void append_straight_arm(const figure_painter& figure, const glm::vec3& shoulder, const glm::vec3& hand,
                         const arm_colors& colors, const figure_view view) {
    const glm::vec3 elbow = 0.5f * (shoulder + hand);
    if (view == figure_view::whole) { figure.limb(shoulder, elbow, figure_arm_radius, colors.sleeve); }
    figure.limb(elbow, hand, figure_arm_radius, colors.skin);
}
void append_watch_arm(const figure_painter& figure, const watch_pose& watch, const arm_colors& colors, const figure_view view) {
    append_bent_arm(figure, watch.hand.shoulder, watch.hand.elbow, watch.hand.wrist, colors, view);
}
void append_arms(const figure_painter& figure, const glm::vec3& left_hand, const glm::vec3& right_hand,
    const arm_colors& colors, const watch_pose* watch, const figure_view view) {
    if (watch && watch->raised > 0.0f && !watch->right) { append_watch_arm(figure, *watch, colors, view); }
    else { append_straight_arm(figure, figure_shoulder, left_hand, colors, view); }
    if (watch && watch->raised > 0.0f && watch->right) { append_watch_arm(figure, *watch, colors, view); }
    else { append_straight_arm(figure, mirrored(figure_shoulder), right_hand, colors, view); }
}
}

glm::vec3 remote_tint(const figure_colors& colors, const std::uint64_t player_id) {
    return colors.shirts[player_id % colors.shirts.size()];
}

glm::vec3 group_highlight(const figure_colors& colors, const std::uint64_t group_id) {
    return colors.group_caps[group_id % colors.group_caps.size()];
}

std::size_t remote_figure_vertex_count() {
    return figure_vertices(figure_cylinder_count);
}

std::size_t remote_seated_vertex_count() {
    return figure_vertices(seated_cylinder_count);
}

void append_remote_avatar(world_marker_batch& batch, const render_remote_avatar& avatar, const float eye_height,
                          const float ball_radius, const scene_colors& colors, const figure_view view) {
    const figure_colors& clothes = colors.figures;
    const float h = eye_height * figure_height_scale;
    // Crouching, all above the knees comes down.
    const float drop = avatar.seated ? 0.0f : figure_crouch_drop * glm::clamp(avatar.crouch, 0.0f, 1.0f);
    const figure_painter feet(batch, avatar.position, avatar.yaw, h);
    const figure_painter figure(batch, avatar.position - world_up * (drop * h), avatar.yaw, h);
    const glm::vec3 shirt = remote_tint(clothes, avatar.player_id);
    const glm::vec3 cap = avatar.group_id != 0 ? group_highlight(clothes, avatar.group_id) : clothes.cap;
    // Over the ball (addressing or swinging) the golfer is bent at the hips.
    const float bend = avatar.seated ? 0.0f : avatar.swing ? avatar.swing->bend_radians : avatar.push ? figure_push_bend_radians : 0.0f;
    append_upper_body(figure, bend, view, shirt, cap, clothes.skin);
    const watch_pose* watch = avatar.watch ? &*avatar.watch : nullptr;
    const arm_colors arms{shirt, clothes.skin};

    const bool whole = view == figure_view::whole;
    if (avatar.seated) {
        for (const bool right : {false, true}) {
            if (!whole) { break; }
            const auto side = [right](const glm::vec3& left) { return right ? mirrored(left) : left; };
            figure.limb(side(seated_hip), side(seated_knee), leg_radius, clothes.trousers);
            figure.limb(side(seated_knee), side(seated_foot), leg_radius, clothes.trousers);
            figure.sphere(side(seated_shoe), shoe_radius, clothes.shoes);
        }
        if (!avatar.wheel_hands) {
            append_arms(figure, figure_lap_hand, mirrored(figure_lap_hand), arms, watch, view);
            return;
        }
        // Holding the wheel, the elbows down and out.
        for (const std::size_t i : {std::size_t{0}, std::size_t{1}}) {
            const bool right = i == 1U;
            if (watch && watch->raised > 0.0f && watch->right == right) {
                append_watch_arm(figure, *watch, arms, view);
                continue;
            }
            const glm::vec3 shoulder = figure.world(right ? mirrored(figure_shoulder) : figure_shoulder);
            const glm::vec3 wrist = (*avatar.wheel_hands)[i];
            const glm::vec3 out = figure.world_direction(glm::vec3(right ? -1.0f : 1.0f, -1.0f, 0.0f));
            append_bent_arm(figure, shoulder, figure_elbow(shoulder, wrist, out, h), wrist, arms, view);
        }
        return;
    }

    for (const bool right : {false, true}) {
        const auto side = [right](const glm::vec3& left) { return right ? mirrored(left) : left; };
        const glm::vec3 lowered_hip = side(hip) - glm::vec3(0.0f, drop, 0.0f);
        if (!whole) {
            // From my eyes, my shoes over the ball: where my setup stands me.
            if (avatar.stance_feet && drop == 0.0f) {
                const glm::vec3 placed = feet.local((*avatar.stance_feet)[right == avatar.left_handed ? 0U : 1U]);
                feet.sphere(placed + glm::vec3(0.0f, shoe.y, shoe.z), shoe_radius, clothes.shoes);
            }
            continue;
        }
        if (drop > 0.0f) {
            // The knee out ahead, halfway down.
            const glm::vec3 knee = 0.5f * (lowered_hip + side(foot)) + glm::vec3(0.0f, 0.0f, crouch_knee_ahead * drop / figure_crouch_drop);
            feet.limb(lowered_hip, knee, leg_radius, clothes.trousers);
            feet.limb(knee, side(foot), leg_radius, clothes.trousers);
        } else if (avatar.stance_feet) {
            // Over the ball, the feet where the stance puts them, toes at the ball.
            const glm::vec3 placed = feet.local((*avatar.stance_feet)[right == avatar.left_handed ? 0U : 1U]);
            feet.limb(bent_at_hips(side(hip), bend), placed, leg_radius, clothes.trousers);
            feet.sphere(placed + glm::vec3(0.0f, shoe.y, shoe.z), shoe_radius, clothes.shoes);
            continue;
        } else {
            feet.limb(bent_at_hips(side(hip), bend), side(foot), leg_radius, clothes.trousers);
        }
        feet.sphere(side(shoe), shoe_radius, clothes.shoes);
    }
    if (avatar.dap) {
        // The right hand out to the partner's, the arm bent at the elbow; the left hanging.
        if (watch && watch->raised > 0.0f && !watch->right) { append_watch_arm(figure, *watch, arms, view); }
        else { append_straight_arm(figure, figure_shoulder, figure_hanging_hand, arms, view); }
        append_bent_arm(figure, avatar.dap->shoulder, avatar.dap->elbow, avatar.dap->wrist, arms, view);
    } else if (avatar.reach) {
        // The golfer's hand out to it, the other hanging.
        const glm::vec3 hand = figure.local(*avatar.reach);
        if (avatar.left_handed) {
            append_arms(figure, hand, mirrored(figure_hanging_hand), arms, watch, view);
        } else {
            append_arms(figure, figure_hanging_hand, hand, arms, watch, view);
        }
    } else if (avatar.push) {
        // Both hands out from the leaning shoulders.
        for (const bool right : {false, true}) {
            const glm::vec3 shoulder = bent_at_hips(right ? mirrored(figure_shoulder) : figure_shoulder, bend);
            append_straight_arm(figure, shoulder, shoulder + figure_push_reach, arms, view);
        }
    } else if (avatar.swing) {
        const auto posed = swing_arms_at(avatar.position, avatar.yaw, *avatar.swing, eye_height, ball_radius);
        for (std::size_t i = 0; i < posed.size(); ++i) {
            if (watch && watch->raised > 0.0f && i == (watch->right ? 1U : 0U)) { append_watch_arm(figure, *watch, arms, view); continue; }
            append_bent_arm(figure, posed[i].shoulder, posed[i].elbow, posed[i].wrist, arms, view);
        }
    } else {
        append_arms(figure, figure_hanging_hand, mirrored(figure_hanging_hand), arms, watch, view);
    }
}

void pose_for_dap(render_remote_avatar& figure, const dap_hand_pose& pose, const glm::vec3& feet) {
    figure.dap = pose;
    figure.position = feet;
    figure.yaw = pose.yaw;
    figure.reach.reset();
    figure.crouch = 0.0f;
    figure.seated = false;
    figure.at_wheel = false;
    figure.smoking.reset();
    figure.drinking.reset();
    figure.swing.reset();
    figure.carried_club_model.clear();
    figure.carried_spares.clear();
}

void pose_for_push(render_remote_avatar& figure, const glm::vec3& point) {
    const glm::vec3 to = point - figure.position;
    if (to.x * to.x + to.z * to.z > 0.0f) {
        figure.yaw = det_atan2(to.x, to.z);
    }
    figure.push = point;
    figure.reach.reset();
    figure.dap.reset();
    figure.swing.reset();
    figure.crouch = 0.0f;
    figure.seated = false;
    figure.at_wheel = false;
}

std::optional<prop_holder> remote_prop_holder(const render_remote_avatar& avatar, const float eye_height,
                                              const prop_catalog& props) {
    const auto held = [&props](const std::optional<render_item_use>& use) -> std::optional<held_use> {
        const auto model = use ? props.find(use->model) : props.end();
        return model != props.end() ? std::optional<held_use>(held_use{&model->second, use->elapsed}) : std::nullopt;
    };
    const std::optional<held_use> smokable = held(avatar.smoking);
    const std::optional<held_use> drinkable = held(avatar.drinking);
    if (!smokable && !drinkable) {
        return std::nullopt;
    }
    const float h = eye_height * figure_height_scale;
    const float s = figure_prop_scale;
    const glm::vec3 mouth = figure_mouth * h;
    prop_holder holder;
    const glm::vec3 head = avatar.position + world_up * (h * figure_head_height);
    // Anchor the shared holder frame so its cigarette rests at the mouth.
    // The can's grip and its tip-to-pour motion are the first-person ones.
    const glm::vec3 origin = mouth - holder.grip.smokable_filter * s;
    holder.frame = camera_local_model(head, head + yaw_direction(avatar.yaw), origin, glm::vec3(0.0f), glm::vec3(1.0f));
    holder.scale = s;
    holder.smokable = smokable;
    holder.drinkable = drinkable;
    return holder;
}

void append_remote_ball(world_marker_batch& batch, const render_remote_ball& ball, const float radius,
                        const figure_colors& colors, const float glow) {
    // Tinted towards the player's colour, still mostly white so it reads as a ball.
    const glm::vec3 color = glm::mix(colors.ball, remote_tint(colors, ball.player_id), colors.ball_shirt_share);
    batch.append_instance(prop_mesh::sphere, glm::scale(glm::translate(glm::mat4(1.0f), ball.position), glm::vec3(radius)), color,
                          glow);
}
