#include "doctest.h"

#include "game/model_kinds.h"
#include "game/prop_loader.h"
#include "renderer/camera_local.h"
#include "renderer/mesh_instance.h"
#include "renderer/prop_batch.h"
#include "renderer/prop_pieces.h"

#include "test_support.h"

#include <algorithm>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/mat3x3.hpp>
#include <glm/matrix.hpp>
#include <glm/vec4.hpp>
#include <glm/vector_relational.hpp>

namespace {
// A model of the trinket kind (it needs only its hang point) with `rest`.
std::optional<prop_model> parse(const std::string& rest) {
    return parse_prop_from_text(R"({"kind": "trinket", "colors": {"paint": [0.5, 0.25, 1]}, "points": {"hang": [0, 0, 0]})" +
                                rest + "}");
}

// The catalog's own required models (fence, floodlight, hole sign), plus `files`.
std::map<std::string, std::string> with_required(std::map<std::string, std::string> files) {
    files["fence"] = R"({"kind": "fence", "colors": {"post": [0, 0, 0]}})";
    files["floodlight"] = R"({"kind": "floodlight", "colors": {"pole": [0, 0, 0], "head": [0, 0, 0]}})";
    files["hole_sign"] = R"({"kind": "hole_sign", "colors": {"board": [0, 0, 0], "post": [0, 0, 0]}})";
    files["wristwatch"] = R"({"kind": "wristwatch",
        "colors": {"glass": [0,0,0], "digits": [0,1,0], "steel": [0.5,0.5,0.5], "brushed": [0.7,0.7,0.7]},
        "points": {"board_center": [0,0,0], "board_size": [0.03,0.012,0], "board_normal": [0,0,1], "lug_end": [0,0.0175,0.004]},
        "numbers": {"first_person_magnification": 1, "strap_width": 0.02, "strap_thickness": 0.003}})";
    files["compass"] = R"({"kind": "compass",
        "colors": {"case": [0,0,0], "dial": [1,1,1], "marks": [0,0,0], "north": [1,0,0], "south": [1,1,1]},
        "parts": [{"shape": "box", "at": [0, 0.01, 0], "size": [0.003, 0.02, 0.001], "color": "north", "tag": "needle"}]})";
    return files;
}

const std::string cigarette = R"({"kind": "cigarette",
    "colors": {"paper": [1, 1, 1], "ember_dim": [1, 0, 0], "ember_bright": [1, 0.5, 0], "smoke": [0.8, 0.8, 0.8]},
    "parts": [{"shape": "cylinder", "from": [0, 0, 0], "to": [0, 0, 1], "radius": 0.05, "color": "paper"},
              {"shape": "sphere", "at": [0, 0, 1], "radius": 0.06, "color": "ember_dim", "tag": "ember"}],
    "points": {"smoke": [0, 0, 1]}})";
}

TEST_CASE("every shipped model loads by its file name, of its kind; a missing required one fails, naming its file") {
    const prop_catalog_load_result shipped = load_props(asset_root());
    REQUIRE(shipped.props.has_value());
    CHECK(shipped.error.empty());
    for (const required_model& required : required_models()) {
        REQUIRE(shipped.props->count(required.id) == 1U);
        CHECK(shipped.props->at(required.id).kind == required.kind);
    }
    CHECK(!shipped.props->at("cigarette").parts.empty());
    CHECK(shipped.props->at("golf_cart").kind == "cart");

    const prop_catalog_load_result missing = load_props(fixture_root());
    CHECK(!missing.props.has_value());
    CHECK(missing.error.find(props_path) != std::string::npos);

    std::map<std::string, std::string> no_fence = with_required({});
    no_fence.erase("fence");
    const prop_catalog_load_result without = parse_prop_catalog(no_fence);
    CHECK(!without.props.has_value());
    CHECK(without.error.find("fence") != std::string::npos);
}

TEST_CASE("a model's kind says what it must have: a cigarette without an ember is refused") {
    CHECK(parse_prop_from_text(cigarette).has_value());
    std::string no_ember = cigarette;
    no_ember.replace(no_ember.find(R"(, "tag": "ember")"), std::string(R"(, "tag": "ember")").size(), "");
    CHECK(!parse_prop_from_text(no_ember).has_value());
    std::string no_smoke = cigarette;
    no_smoke.replace(no_smoke.find(R"("points": {"smoke": [0, 0, 1]})"), std::string(R"("points": {"smoke": [0, 0, 1]})").size(),
                     R"("points": {})");
    CHECK(!parse_prop_from_text(no_smoke).has_value());
    // A cart needs its wheels' and steering wheel's points and its bag mounts.
    CHECK(!parse_prop_from_text(R"({"kind": "cart", "colors": {"trim": [0, 0, 0], "rubber": [0, 0, 0], "hub_cap": [0, 0, 0]}})")
               .has_value());
    // An unknown kind, or none.
    CHECK(!parse_prop_from_text(R"({"kind": "spaceship", "colors": {}})").has_value());
    CHECK(!parse_prop_from_text(R"({"colors": {"paint": [0, 0, 0]}})").has_value());
}

TEST_CASE("a club requires exactly one drawn face panel to align at address") {
    const std::string prefix = R"({"kind":"club", "colors":{"face":[0.5,0.5,0.5]},
        "points":{"grip":[0,0,0], "heel":[0,-1,0], "face":[-0.05,-1,0]}, "parts":[)";
    const std::string face = R"({"shape":"panel", "at":[-0.05,-1,0], "size":[0.1,0.04], "color":"face", "tag":"club_head"})";
    CHECK(parse_prop_from_text(prefix + face + "]}").has_value());
    CHECK(!parse_prop_from_text(prefix + "]}").has_value());
    CHECK(!parse_prop_from_text(prefix + face + "," + face + "]}").has_value());
    std::string untagged = face;
    untagged.erase(untagged.find(", \"tag\""), std::string(", \"tag\":\"club_head\"").size());
    CHECK(!parse_prop_from_text(prefix + untagged + "]}").has_value());
}

TEST_CASE("a model file names its colours, and its parts use them") {
    const std::optional<prop_model> model = parse(R"(, "parts": [
        {"shape": "cylinder", "from": [0, 0, 0], "to": [0, 1, 0], "radius": 0.5, "color": "paint"},
        {"shape": "sphere", "at": [0, 2, 0], "radius": 0.25, "color": "paint", "glow": "ember", "tag": "ember"},
        {"shape": "box", "at": [1, 0, 0], "size": [1, 2, 3], "turn": [0, 90, 0], "color": "paint"},
        {"shape": "panel", "at": [0, 0, -1], "size": [0.5, 0.25], "color": "paint"}])");
    REQUIRE(model.has_value());
    REQUIRE(model->parts.size() == 4U);
    CHECK(model->parts[0].color == glm::vec3(0.5f, 0.25f, 1.0f));
    CHECK(model->parts[1].glow == "ember");
    CHECK(model->parts[1].tag == "ember");
    CHECK(model->parts[2].turn_degrees == glm::vec3(0.0f, 90.0f, 0.0f));
    CHECK(model->parts[3].size == glm::vec3(0.5f, 0.25f, 0.0f));
    CHECK(model->point("hang") == glm::vec3(0.0f));

    // Colours only, besides what the kind needs.
    CHECK(parse("").has_value());
    // Colours are three numbers in 0..1.
    CHECK(!parse_prop_from_text(R"({"kind": "fence", "colors": {"post": [1.5, 0, 0]}})").has_value());
    CHECK(!parse_prop_from_text(R"({"kind": "fence", "parts": []})").has_value());
    // A part's shape, colour, sizes and glow are checked.
    CHECK(!parse(R"(, "parts": {"shape": "sphere"})").has_value());
    CHECK(!parse(R"(, "parts": [{"shape": "cone", "at": [0, 0, 0], "radius": 1, "color": "paint"}]})").has_value());
    CHECK(!parse(R"(, "parts": [{"shape": "sphere", "at": [0, 0, 0], "radius": 1, "color": "rust"}])").has_value());
    CHECK(!parse(R"(, "parts": [{"shape": "sphere", "at": [0, 0, 0], "radius": 0, "color": "paint"}])").has_value());
    CHECK(!parse(R"(, "parts": [{"shape": "sphere", "at": [0, 0, 0], "radius": 1, "color": "paint", "glow": "neon"}])").has_value());
    CHECK(!parse(R"(, "parts": [{"shape": "cylinder", "from": [0, 0, 0], "to": [0, 0, 0], "radius": 1, "color": "paint"}])").has_value());
    CHECK(!parse(R"(, "parts": [{"shape": "box", "at": [0, 0, 0], "size": [1, 0, 1], "color": "paint"}])").has_value());
    CHECK(!parse(R"(, "parts": [{"shape": "panel", "at": [0, 0, 0], "size": [1, 1, 1], "color": "paint"}])").has_value());
    // A mount's sides are one long and square to each other.
    CHECK(parse(R"(, "mounts": {"top": {"at": [0, 1, 0], "forward": [0, 0, 1], "up": [0, 1, 0]}})").has_value());
    CHECK(!parse(R"(, "mounts": {"top": {"at": [0, 1, 0], "forward": [0, 0, 2], "up": [0, 1, 0]}})").has_value());
    CHECK(!parse(R"(, "mounts": {"top": {"at": [0, 1, 0], "forward": [0, 1, 0], "up": [0, 1, 0]}})").has_value());
    // A file alone never names a base: only the catalog resolves one.
    CHECK(!parse(R"(, "base": "other")").has_value());
}

TEST_CASE("a variant overrides only what it names of its base, through as many levels as named") {
    const prop_catalog_load_result catalog = parse_prop_catalog(with_required({
        {"cigarette", cigarette},
        {"gold", R"({"base": "cigarette", "colors": {"paper": [0.9, 0.7, 0.2]}})"},
        {"gold_long", R"({"base": "gold", "points": {"smoke": [0, 0, 1.4]},
            "parts": [{"shape": "cylinder", "from": [0, 0, 0], "to": [0, 0, 1.4], "radius": 0.05, "color": "paper"},
                      {"shape": "sphere", "at": [0, 0, 1.4], "radius": 0.06, "color": "ember_dim", "tag": "ember"}]})"},
    }));
    REQUIRE(catalog.props.has_value());
    const prop_model& base = catalog.props->at("cigarette");
    const prop_model& gold = catalog.props->at("gold");
    CHECK(gold.kind == "cigarette");
    // The colour it names, and the parts that use it; all else as the base.
    CHECK(gold.color("paper") == glm::vec3(0.9f, 0.7f, 0.2f));
    CHECK(gold.parts[0].color == glm::vec3(0.9f, 0.7f, 0.2f));
    CHECK(gold.color("smoke") == base.color("smoke"));
    CHECK(gold.parts[1].color == base.parts[1].color);
    CHECK(gold.point("smoke") == base.point("smoke"));
    // Two levels down: its own parts and point, its base's colours.
    const prop_model& long_gold = catalog.props->at("gold_long");
    CHECK(long_gold.point("smoke") == glm::vec3(0.0f, 0.0f, 1.4f));
    CHECK(long_gold.parts[0].to == glm::vec3(0.0f, 0.0f, 1.4f));
    CHECK(long_gold.color("paper") == gold.color("paper"));

    // A cycle, a missing base and a base of another kind are refused.
    CHECK(!parse_prop_catalog(with_required({{"a", R"({"base": "b"})"}, {"b", R"({"base": "a"})"}})).props.has_value());
    CHECK(!parse_prop_catalog(with_required({{"a", R"({"base": "nothing"})"}})).props.has_value());
    CHECK(!parse_prop_catalog(with_required({{"cigarette", cigarette}, {"a", R"({"base": "cigarette", "kind": "can"})"}}))
               .props.has_value());
}

TEST_CASE("a model hangs at another's mount by its hang point, its sides along the mount's") {
    const std::optional<prop_model> holder =
        parse(R"(, "mounts": {"side": {"at": [1, 2, 0], "forward": [1, 0, 0], "up": [0, 1, 0]}})");
    const std::optional<prop_model> hung = parse_prop_from_text(
        R"({"kind": "trinket", "colors": {"paint": [1, 1, 1]}, "points": {"hang": [0, 0.5, 0], "tip": [0, 0.5, 1]}})");
    REQUIRE(holder.has_value());
    REQUIRE(hung.has_value());
    const glm::mat4 frame = glm::translate(glm::mat4(1.0f), glm::vec3(10.0f, 0.0f, 0.0f));
    const glm::mat4 placed = mounted_frame(frame, holder->mount("side"), *hung);
    // Its hang point is at the mount, and its forward point along the mount's forward.
    CHECK(near(glm::vec3(placed * glm::vec4(hung->point("hang"), 1.0f)), glm::vec3(11.0f, 2.0f, 0.0f)));
    CHECK(near(glm::vec3(placed * glm::vec4(hung->point("tip"), 1.0f)), glm::vec3(12.0f, 2.0f, 0.0f)));
}

TEST_CASE("a model's parts become unit meshes in its frame, a box its six faces") {
    const std::optional<prop_model> model = parse(R"(, "parts": [
        {"shape": "cylinder", "from": [0, 1, 0], "to": [0, 3, 0], "radius": 0.5, "color": "paint"},
        {"shape": "box", "at": [0, 0, 0], "size": [2, 4, 6], "color": "paint"},
        {"shape": "sphere", "at": [0, 0, 2], "radius": 0.25, "color": "paint", "tag": "ember"}])");
    REQUIRE(model.has_value());
    const glm::mat4 frame = glm::translate(glm::mat4(1.0f), glm::vec3(10.0f, 0.0f, 0.0f));
    const std::vector<prop_piece> pieces = prop_pieces(*model, frame);
    REQUIRE(pieces.size() == 8U);
    CHECK(prop_piece_count(*model, prop_mesh::cylinder) == 1U);
    CHECK(prop_piece_count(*model, prop_mesh::quad) == 6U);
    CHECK(prop_piece_count(*model, prop_mesh::sphere) == 1U);

    // The cylinder runs from its start to its end in the frame.
    CHECK(pieces[0].mesh == prop_mesh::cylinder);
    CHECK(near(glm::vec3(pieces[0].model * glm::vec4(0.0f, 0.0f, 0.0f, 1.0f)), glm::vec3(10.0f, 1.0f, 0.0f)));
    CHECK(near(glm::vec3(pieces[0].model * glm::vec4(0.0f, 1.0f, 0.0f, 1.0f)), glm::vec3(10.0f, 3.0f, 0.0f)));
    // Each face of the box sits on its side, half its size out.
    glm::vec3 reach(0.0f);
    for (std::size_t i = 1; i <= 6; ++i) {
        CHECK(pieces[i].mesh == prop_mesh::quad);
        reach = glm::max(reach, glm::abs(glm::vec3(pieces[i].model[3]) - glm::vec3(10.0f, 0.0f, 0.0f)));
    }
    CHECK(near(reach, glm::vec3(1.0f, 2.0f, 3.0f)));
    CHECK(pieces[7].part->tag == "ember");
    CHECK(near(glm::vec3(pieces[7].model[3]), glm::vec3(10.0f, 0.0f, 2.0f)));

    // Drawn, every vertex carries a normal pointing out of its piece.
    prop_batch batch;
    append_prop_model(batch, *model, frame, glow_floors{});
    const std::vector<prop_vertex> drawn = batch.opaque_vertices();
    CHECK(drawn.size() == prop_model_vertex_count(*model));
    CHECK(batch.blended_vertices().empty());
    std::size_t side = 0;
    for (std::size_t i = 0; i < prop_mesh_vertex_count(prop_mesh::cylinder); ++i) {
        const prop_vertex& vertex = drawn[i];
        const glm::vec3 from_axis(vertex.position.x - 10.0f, 0.0f, vertex.position.z);
        if (std::abs(vertex.normal.y) > 0.99f) {
            // A cap: facing out of its end.
            CHECK(vertex.normal.y * (vertex.position.y - 2.0f) > 0.0f);
        } else {
            ++side;
            CHECK(glm::dot(vertex.normal, glm::normalize(from_axis)) > 0.9f);
        }
    }
    CHECK(side > 0U);
}

namespace {
// A turned, stretched, mirrored and moved placement: what a limb, a wheel or a mirrored figure part is.
glm::mat4 awkward_model(const float turn, const glm::vec3& stretch, const glm::vec3& at) {
    return glm::scale(glm::rotate(glm::translate(glm::mat4(1.0f), at), turn, glm::normalize(glm::vec3(1.0f, 2.0f, -0.5f))), stretch);
}
}

TEST_CASE("an instance places its canonical mesh exactly as the matrix transformed each vertex, normals by the inverse transpose") {
    const canonical_meshes meshes;
    const glm::vec3 up(0.0f, 1.0f, 0.0f);
    for (const glm::mat4& model : {awkward_model(0.7f, glm::vec3(0.2f, 1.5f, 0.4f), glm::vec3(10.0f, 2.0f, -4.0f)),
                                   awkward_model(-2.1f, glm::vec3(-1.0f, 0.3f, 0.3f), glm::vec3(-3.0f, 0.0f, 8.0f)),
                                   glm::mat4(1.0f)}) {
        const mesh_instance instance = make_mesh_instance(model, glm::vec3(0.25f, 0.5f, 0.75f), -3.0f, 0.5f);
        CHECK(instance_matrix(instance) == model);
        CHECK(instance.color == glm::vec3(0.25f, 0.5f, 0.75f));
        CHECK(instance.glow == -3.0f);
        CHECK(instance.alpha == 0.5f);
        const glm::mat3 normals = glm::transpose(glm::inverse(glm::mat3(model)));
        for (const prop_mesh mesh : all_prop_meshes) {
            REQUIRE(meshes.vertex_count(mesh) > 0U);
            for (std::size_t i = 0; i < meshes.vertex_count(mesh); ++i) {
                const float* at = &meshes.vertices(mesh)[i * canonical_meshes::floats_per_vertex];
                CHECK(placed_position(instance, meshes, mesh, i) == glm::vec3(model * glm::vec4(at[0], at[1], at[2], 1.0f)));
                const glm::vec3 normal = placed_normal(instance, meshes, mesh, i);
                CHECK(near(glm::length(normal), 1.0f, 0.0001f));
                CHECK(near(normal, glm::normalize(normals * glm::vec3(at[3], at[4], at[5])), 0.0001f));
            }
        }
    }
    // The batch lists each mesh apart, opaque and blended; joined they are one buffer the draws index into.
    prop_batch batch;
    batch.append(prop_mesh::sphere, glm::mat4(1.0f), glm::vec3(1.0f), 0.0f);
    batch.append(prop_mesh::quad, glm::mat4(1.0f), glm::vec3(1.0f), 0.0f);
    batch.append(prop_mesh::cylinder, glm::mat4(1.0f), glm::vec3(1.0f), 0.0f);
    batch.append(prop_mesh::sphere, glm::mat4(1.0f), glm::vec3(1.0f), 0.0f);
    batch.append(prop_mesh::sphere, glm::mat4(1.0f), glm::vec3(1.0f), 0.0f, 0.4f);
    std::vector<mesh_instance> joined;
    batch.join(joined);
    CHECK(joined.size() == 5U);
    CHECK(batch.joined_first(false, prop_mesh::cylinder) == 0U);
    CHECK(batch.joined_first(false, prop_mesh::sphere) == 1U);
    CHECK(batch.joined_first(false, prop_mesh::quad) == 3U);
    CHECK(batch.joined_first(true, prop_mesh::sphere) == 4U);
    CHECK(batch.instances(false, prop_mesh::sphere).size() == 2U);
    CHECK(batch.instances(true, prop_mesh::sphere).size() == 1U);
    CHECK(joined.back().alpha == 0.4f);
    CHECK(batch.opaque_vertices().size() == prop_mesh_vertex_count(prop_mesh::cylinder) + 2 * prop_mesh_vertex_count(prop_mesh::sphere) +
                                                prop_mesh_vertex_count(prop_mesh::quad));
    batch.clear();
    CHECK(batch.empty());
}

TEST_CASE("the corners an instance is tracked by move at least as far as any of its vertices between two placements") {
    const canonical_meshes meshes;
    const mesh_instance before = make_mesh_instance(awkward_model(0.3f, glm::vec3(0.6f, 1.2f, 0.5f), glm::vec3(1.0f, 2.0f, 3.0f)),
                                                    glm::vec3(1.0f), 0.0f);
    const mesh_instance after = make_mesh_instance(awkward_model(0.5f, glm::vec3(0.7f, 1.1f, 0.5f), glm::vec3(1.2f, 2.0f, 2.7f)),
                                                   glm::vec3(1.0f), 0.0f);
    for (const prop_mesh mesh : all_prop_meshes) {
        float vertex_moved = 0.0f;
        for (std::size_t i = 0; i < meshes.vertex_count(mesh); ++i) {
            vertex_moved = std::max(vertex_moved, glm::length(placed_position(after, meshes, mesh, i) - placed_position(before, meshes, mesh, i)));
        }
        float corner_moved = 0.0f;
        const auto was = placed_corners(before, mesh);
        const auto now = placed_corners(after, mesh);
        for (std::size_t c = 0; c < was.size(); ++c) { corner_moved = std::max(corner_moved, glm::length(now[c] - was[c])); }
        CHECK(vertex_moved > 0.0f);
        CHECK(corner_moved >= vertex_moved - 0.00001f);
    }
}

TEST_CASE("a torus is one closed ring whose tube is its instance's, inside the corners it is tracked by") {
    const canonical_meshes meshes;
    const float ring = 0.19f;
    const float tube = 0.017f;
    const glm::vec3 centre(2.0f, 1.0f, -3.0f);
    const glm::mat4 model = glm::scale(glm::translate(glm::mat4(1.0f), centre), glm::vec3(ring));
    prop_batch batch;
    batch.append_torus(model, tube / ring, glm::vec3(1.0f), 0.0f);
    const std::vector<prop_vertex> vertices = batch.opaque_vertices();
    REQUIRE(vertices.size() == prop_mesh_vertex_count(prop_mesh::torus));
    const auto corners = placed_corners(batch.instances(false, prop_mesh::torus).front(), prop_mesh::torus);
    glm::vec3 low = corners[0];
    glm::vec3 high = corners[0];
    for (const glm::vec3& corner : corners) {
        low = glm::min(low, corner);
        high = glm::max(high, corner);
    }
    float least_y = 1.0f;
    float most_y = -1.0f;
    for (const prop_vertex& vertex : vertices) {
        // The nearest point of its ring is its tube away, along its normal.
        const glm::vec3 local = vertex.position - centre;
        const glm::vec3 on_ring = glm::normalize(glm::vec3(local.x, 0.0f, local.z)) * ring;
        CHECK(near(glm::length(local - on_ring), tube, 0.00001f));
        CHECK(near(vertex.normal, glm::normalize(local - on_ring), 0.0001f));
        CHECK(glm::all(glm::greaterThanEqual(vertex.position, low - glm::vec3(0.00001f))));
        CHECK(glm::all(glm::lessThanEqual(vertex.position, high + glm::vec3(0.00001f))));
        least_y = std::min(least_y, local.y);
        most_y = std::max(most_y, local.y);
    }
    CHECK(near(least_y, -tube, 0.00001f));
    CHECK(near(most_y, tube, 0.00001f));
}
