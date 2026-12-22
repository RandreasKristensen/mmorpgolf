#include "doctest.h"

#include "renderer/cart_mirror.h"
#include "renderer/plane_mirror.h"
#include "renderer/prop_frame.h"
#include "test_support.h"

#include <fstream>
#include <sstream>
#include <string>

#include <glm/geometric.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/matrix.hpp>

namespace {
constexpr float aspect = 4.0f / 3.0f;

// A cart standing at the origin facing +z (its left +x), seen from its
// driver's eye looking ahead: the shipped model.
struct driver_view {
    const prop_model& model = test_props().at("golf_cart");
    render_cart cart = [] {
        render_cart standing;
        standing.model = "golf_cart";
        return standing;
    }();
    glm::vec3 eye{0.3f, 1.65f, 0.0f};
    glm::mat4 view = glm::lookAt(eye, eye + glm::vec3(0.0f, 0.0f, 10.0f), glm::vec3(0.0f, 1.0f, 0.0f));
    glm::mat4 proj = glm::perspective(glm::radians(70.0f), aspect, 0.05f, 500.0f);
    cart_mirror glass = cart_mirror_glass(cart, model);

    glm::vec3 centre() const { return (glass.corners[0] + glass.corners[2]) * 0.5f; }
    // Where `world` shows on the picture through the glass's mirror, in NDC.
    glm::vec2 in_glass(const glm::vec3& world) const {
        const mirror_view mirrored = reflect_view(view, proj, eye, glass.plane);
        const glm::vec4 clip = mirrored.projection * mirrored.view * glm::vec4(world, 1.0f);
        return glm::vec2(clip) / clip.w;
    }
    glm::vec2 on_screen(const glm::vec3& world) const {
        const glm::vec4 clip = proj * view * glm::vec4(world, 1.0f);
        return glm::vec2(clip) / clip.w;
    }
};

std::string shipped_cart_text() {
    std::ifstream file(asset_root() + "/world/props/golf_cart.json");
    std::stringstream text;
    text << file.rdbuf();
    return text.str();
}
}

TEST_CASE("a plane mirror reflects through any plane, keeps points on it and turns handedness") {
    const glm::vec4 tilted(glm::normalize(glm::vec3(0.3f, -0.2f, -1.0f)), 0.7f);
    const glm::mat4 mirror = plane_mirror(tilted);
    const glm::vec3 point(1.0f, 2.0f, 3.0f);
    const glm::vec3 image(mirror * glm::vec4(point, 1.0f));
    CHECK(near(plane_side(tilted, image), -plane_side(tilted, point), 1.0e-5f));
    CHECK(near(plane_side(tilted, (point + image) * 0.5f), 0.0f, 1.0e-5f));
    CHECK(near(glm::length(glm::cross(image - point, glm::vec3(tilted))), 0.0f, 1.0e-5f));
    CHECK(glm::determinant(mirror) < 0.0f);
    // The pond's plane is y = level.
    const glm::vec3 below(plane_mirror(water_plane(3.0f)) * glm::vec4(point, 1.0f));
    CHECK(near(below, glm::vec3(1.0f, 4.0f, 3.0f)));
}

TEST_CASE("the cart's glass faces its driver and shows what is straight behind the cart") {
    const driver_view seat;
    CHECK(plane_side(seat.glass.plane, seat.eye) > 0.0f);
    // The eye's ray off the glass's middle runs back along the cart, near level.
    const glm::vec3 in = glm::normalize(seat.centre() - seat.eye);
    const glm::vec3 normal(seat.glass.plane);
    const glm::vec3 out = in - 2.0f * glm::dot(in, normal) * normal;
    CHECK(out.z < -0.99f);
    CHECK(std::abs(out.y) < 0.05f);
    // Looking ahead, the glass is up and to the right of the middle of the
    // picture (the driver sits on the cart's left), its long side across.
    const glm::vec2 glass = seat.on_screen(seat.centre());
    CHECK(glass.x > 0.0f);
    CHECK(glass.y > 0.0f);
    const glm::vec2 left = seat.on_screen(seat.glass.corners[0]);
    const glm::vec2 right = seat.on_screen(seat.glass.corners[1]);
    CHECK(std::abs(right.x - left.x) > 3.0f * std::abs(seat.on_screen(seat.glass.corners[3]).y - left.y));
}

TEST_CASE("in the glass a thing behind the cart shows on the glass, behind its left on the glass's left") {
    const driver_view seat;
    const glm::vec2 low = glm::min(glm::min(seat.on_screen(seat.glass.corners[0]), seat.on_screen(seat.glass.corners[1])),
                                   glm::min(seat.on_screen(seat.glass.corners[2]), seat.on_screen(seat.glass.corners[3])));
    const glm::vec2 high = glm::max(glm::max(seat.on_screen(seat.glass.corners[0]), seat.on_screen(seat.glass.corners[1])),
                                    glm::max(seat.on_screen(seat.glass.corners[2]), seat.on_screen(seat.glass.corners[3])));
    const glm::vec3 behind(0.0f, 1.7f, -20.0f);
    const glm::vec2 seen = seat.in_glass(behind);
    CHECK(seen.x > low.x);
    CHECK(seen.x < high.x);
    CHECK(seen.y > low.y);
    CHECK(seen.y < high.y);
    // The cart's left is +x; behind it on that side shows on the picture's left of the glass, as in a real mirror.
    CHECK(seat.in_glass(behind + glm::vec3(1.0f, 0.0f, 0.0f)).x < seen.x);
    // Higher behind shows higher in the glass.
    CHECK(seat.in_glass(behind + glm::vec3(0.0f, 0.5f, 0.0f)).y > seen.y);
    // The mirror's view sees what is in front of the glass and clips what is behind it.
    const mirror_view mirrored = reflect_view(seat.view, seat.proj, seat.eye, seat.glass.plane);
    const glm::vec4 kept = mirrored.projection * mirrored.view * glm::vec4(behind, 1.0f);
    const glm::vec4 ahead = mirrored.projection * mirrored.view * glm::vec4(0.0f, 1.7f, 5.0f, 1.0f);
    CHECK(kept.z > -kept.w);
    CHECK(ahead.z < -ahead.w);
}

TEST_CASE("the captured glass is the nearest one whose face the eye is in front of, within the model's reach") {
    const driver_view seat;
    std::vector<render_cart> carts{seat.cart, seat.cart};
    carts[0].position = glm::vec3(10.0f, 0.0f, 0.0f);
    const std::optional<cart_mirror> found = nearest_cart_mirror(carts, test_props(), seat.eye);
    REQUIRE(found.has_value());
    CHECK(found->cart == 1);
    CHECK(found->reflectance == seat.model.number("mirror_reflectance"));
    // In front of the windscreen the eye is behind the glass.
    CHECK(!nearest_cart_mirror(carts, test_props(), glm::vec3(0.0f, 1.7f, 1.2f)).has_value());
    // Facing it from farther than its reach behind the cart captures nothing.
    const float reach = seat.model.number("mirror_reach");
    CHECK(!nearest_cart_mirror(carts, test_props(), seat.centre() + glm::vec3(0.0f, 0.0f, -reach - 0.1f)).has_value());
    CHECK(nearest_cart_mirror(carts, test_props(), seat.centre() + glm::vec3(0.0f, 0.0f, -reach + 0.1f)).has_value());
}

TEST_CASE("the glass's capture covers its rectangle on the picture, nothing when out of it") {
    const driver_view seat;
    const std::optional<glm::vec4> cover = cart_mirror_coverage(seat.glass, seat.proj * seat.view);
    REQUIRE(cover.has_value());
    const glm::vec2 middle = seat.on_screen(seat.centre()) * 0.5f + 0.5f;
    CHECK(cover->x < middle.x);
    CHECK(cover->z > middle.x);
    CHECK(cover->y < middle.y);
    CHECK(cover->w > middle.y);
    CHECK(cover->z - cover->x < 0.5f);
    const glm::mat4 backwards = glm::lookAt(seat.eye, seat.eye - glm::vec3(0.0f, 0.0f, 10.0f), glm::vec3(0.0f, 1.0f, 0.0f));
    CHECK(!cart_mirror_coverage(seat.glass, seat.proj * backwards).has_value());
}

TEST_CASE("the captured glass is its own group: the picture draws it apart, a pond's mirror plainly, its own view never") {
    const driver_view seat;
    render_data data;
    data.carts.push_back(seat.cart);
    data.camera_position = seat.eye;
    prop_frame frame;
    frame.build(data, test_props(), test_scene_colors(), 0.0f);
    REQUIRE(frame.mirror().has_value());
    const auto quads = [&](const prop_ranges& ranges) {
        std::size_t count = 0;
        const prop_runs& runs = ranges[static_cast<std::size_t>(prop_mesh::quad)];
        for (int i = 0; i < runs.count; ++i) { count += runs.run[static_cast<std::size_t>(i)].count; }
        return count;
    };
    CHECK(quads(frame.glass_ranges()) == 1);
    const std::size_t scene = quads(frame.ranges(prop_view::scene, false));
    CHECK(quads(frame.ranges(prop_view::cart_mirror, false)) == scene);
    CHECK(quads(frame.ranges(prop_view::mirror, false)) == scene + 1);
    CHECK(quads(frame.ranges(prop_view::sun_shadow, false)) == scene + 1);
    const prop_range glass = frame.glass_ranges()[static_cast<std::size_t>(prop_mesh::quad)].run[0];
    CHECK(frame.batch().instances(false, prop_mesh::quad)[glass.first].color == seat.model.color("mirror"));
    // From the eye far away, no glass is captured and the cart is drawn whole.
    data.camera_position = glm::vec3(50.0f, 2.0f, 0.0f);
    frame.build(data, test_props(), test_scene_colors(), 0.0f);
    CHECK(!frame.mirror().has_value());
    CHECK(quads(frame.glass_ranges()) == 0);
    CHECK(quads(frame.ranges(prop_view::scene, false)) == scene + 1);
}

TEST_CASE("a cart model needs one flat, opaque rear-view glass and its reflectance and reach") {
    const std::string text = shipped_cart_text();
    REQUIRE(parse_prop_from_text(text).has_value());
    const auto without = [&](const std::string& from, const std::string& to) -> std::optional<prop_model> {
        std::string changed = text;
        const std::size_t at = changed.find(from);
        CHECK(at != std::string::npos);
        if (at == std::string::npos) { return prop_model{}; }
        changed.replace(at, from.size(), to);
        return parse_prop_from_text(changed);
    };
    CHECK(!without("\"tag\": \"mirror_glass\"", "\"tag\": \"other\"").has_value());
    CHECK(!without("\"shape\": \"panel\", \"at\": [0.0025, 1.7194, 0.5893], \"size\": [0.22, 0.055]",
                   "\"shape\": \"box\", \"at\": [0.0025, 1.7194, 0.5893], \"size\": [0.22, 0.055, 0.002]").has_value());
    CHECK(!without("\"color\": \"mirror\",", "\"color\": \"mirror\", \"alpha\": 0.5,").has_value());
    CHECK(!without("\"mirror_reflectance\": 0.85", "\"mirror_reflectance\": 1.5").has_value());
    CHECK(!without("\"mirror_reach\": 3.0", "\"mirror_reach\": 0").has_value());
}
