#include "doctest.h"

#include "game/content_files.h"
#include "renderer/shader_source.h"
#include "test_support.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>
#include <filesystem>
#include <iostream>
#include <optional>
#include <string>
#include <vector>

// A lint of the shaders' arithmetic that GLSL leaves undefined or non-finite
// (assets/picture/shaders/guarded.glsl): it reads calls, not values, so it
// supports review rather than proving a shader safe. Divisions are not linted;
// review a new one by its denominator's range. The rendered side is
// mmorpgolf-picture-check --faults.
namespace {
std::filesystem::path shader_dir() { return std::filesystem::path(asset_root()) / "picture" / "shaders"; }

struct shader_call {
    std::string file;
    std::string name;
    std::vector<std::string> arguments;  // top level, trimmed
    std::string text;                    // the whole call, `name(...)`
};

std::string without_comments(const std::string& source) {
    std::string kept;
    std::size_t at = 0;
    while (at < source.size()) {
        const std::size_t comment = source.find("//", at);
        kept += source.substr(at, comment == std::string::npos ? std::string::npos : comment - at);
        if (comment == std::string::npos) { break; }
        at = source.find('\n', comment);
        if (at == std::string::npos) { break; }
    }
    return kept;
}

std::string trimmed(const std::string& text) {
    const std::size_t first = text.find_first_not_of(" \t\r\n");
    const std::size_t last = text.find_last_not_of(" \t\r\n");
    return first == std::string::npos ? std::string() : text.substr(first, last - first + 1);
}

bool identifier_char(const char c) { return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_'; }

// Every call of `name` in `source`, not of a longer name ending in it.
std::vector<shader_call> calls_of(const std::string& file, const std::string& source, const std::string& name) {
    std::vector<shader_call> found;
    const std::string opening = name + "(";
    for (std::size_t at = source.find(opening); at != std::string::npos; at = source.find(opening, at + 1)) {
        if (at > 0 && identifier_char(source[at - 1])) { continue; }
        shader_call call{file, name, {}, {}};
        int depth = 0;
        std::string argument;
        std::size_t end = at + opening.size();
        for (; end < source.size(); ++end) {
            const char c = source[end];
            if (depth == 0 && (c == ',' || c == ')')) {
                call.arguments.push_back(trimmed(argument));
                argument.clear();
                if (c == ')') { break; }
                continue;
            }
            depth += c == '(' ? 1 : c == ')' ? -1 : 0;
            argument += c;
        }
        call.text = source.substr(at, end + 1 - at);
        found.push_back(call);
    }
    return found;
}

std::vector<std::filesystem::path> shader_files() {
    std::vector<std::filesystem::path> files;
    for (const auto& entry : std::filesystem::directory_iterator(shader_dir())) {
        const std::string extension = entry.path().extension().string();
        if (extension == ".frag" || extension == ".vert" || extension == ".glsl") { files.push_back(entry.path()); }
    }
    std::sort(files.begin(), files.end());
    return files;
}

bool starts_with_any(const std::string& text, const std::vector<std::string>& prefixes) {
    return std::any_of(prefixes.begin(), prefixes.end(), [&](const std::string& prefix) { return text.rfind(prefix, 0) == 0; });
}

// A call the lint cannot see is in range, and why it is. Changing the call's
// text makes it fail again until it is reviewed.
struct reviewed_call {
    const char* file;
    const char* call;
    const char* why;
};

const std::array<reviewed_call, 15> reviewed{{
    {"backdrop.frag", "asin(min(length(a - b) * 0.5, 1.0))", "half the chord between two unit vectors: 0 or more"},
    {"backdrop.frag", "atan(flat_view.x * flat_top.y - flat_view.y * flat_top.x, dot(flat_view, flat_top))",
     "the cross and dot of two unit vectors are never both 0"},
    {"backdrop.frag", "atan(around.x, around.y)", "a unit vector"},
    {"tree_image.vert", "atan(around.y, around.x)", "a unit vector"},
    {"water.vert", "atan(way.y, way.x)", "the wind, or (1, 0) in still air"},
    {"water.frag", "sqrt(waves[i].y)", "the waves' constant wavelengths are positive"},
    {"water.frag", "sqrt(1.0 + slope * slope)", "one and a square"},
    {"water.frag", "pow(1.0 - facing, vec4(5.0))", "facing is clamped to 0..1"},
    {"lighting.glsl", "pow(1.0 - facing, 5.0)", "facing is clamped to 0..1"},
    {"lighting.glsl", "sqrt(turn)", "the phase's turn is kept at 1e-6 or more"},
    {"lighting.glsl", "sqrt(roots)", "only where roots >= 0"},
    {"shadow_map_light.glsl", "sqrt(sun.x * sun.x + sun.z * sun.z)", "a sum of squares"},
    {"tree_leaf.glsl", "log2(1.0 / max(threshold_pixels * pixel, 1.0e-6))", "one over a positive number"},
    {"tree_leaf.glsl", "sqrt(nearest.z)", "a squared distance"},
    {"camcorder_adapt.frag", "log(max(dot(mean, luma_weights), 0.0001))", "kept positive"},
}};

// A failed check, saying which.
void fail(const std::string& what) {
    std::cerr << what << "\n";
    CHECK(false);
}

bool is_reviewed(const shader_call& call) {
    return std::any_of(reviewed.begin(), reviewed.end(),
                       [&](const reviewed_call& r) { return call.file == r.file && call.text == r.call; });
}
}

TEST_CASE("no shader normalizes outside the guarded unit_or") {
    // normalize(0) is NaN: a decoded, interpolated or difference vector can be 0.
    for (const std::filesystem::path& path : shader_files()) {
        if (path.filename() == "guarded.glsl") { continue; }
        const std::optional<std::string> source = read_text_file(path);
        REQUIRE(source.has_value());
        const std::vector<shader_call> found = calls_of(path.filename().string(), without_comments(*source), "normalize");
        for (const shader_call& call : found) { fail(call.file + ": " + call.text + " (use unit_or)"); }
    }
}

TEST_CASE("every shader's roots, powers, logs and arcs take arguments in their domain") {
    // pow of a negative base, sqrt or log of a negative and asin past 1 are
    // undefined, often NaN; so is atan(0, 0). A clamped argument passes; any
    // other is listed above with the reason it is in range.
    std::vector<std::string> unused;
    for (const reviewed_call& r : reviewed) { unused.push_back(std::string(r.file) + ": " + r.call); }
    for (const std::filesystem::path& path : shader_files()) {
        const std::optional<std::string> source = read_text_file(path);
        REQUIRE(source.has_value());
        const std::string file = path.filename().string();
        const std::string code = without_comments(*source);
        const auto check = [&](const shader_call& call, const bool ok) {
            const std::string key = call.file + ": " + call.text;
            if (is_reviewed(call)) {
                unused.erase(std::remove(unused.begin(), unused.end(), key), unused.end());
                return;
            }
            if (!ok) { fail(key + " (clamp its argument, or review it above)"); }
        };
        for (const char* name : {"pow", "sqrt", "inversesqrt", "log", "log2"}) {
            for (const shader_call& call : calls_of(file, code, name)) {
                check(call, !call.arguments.empty() && starts_with_any(call.arguments[0], {"max(", "clamp("}));
            }
        }
        for (const char* name : {"asin", "acos"}) {
            for (const shader_call& call : calls_of(file, code, name)) {
                check(call, !call.arguments.empty() && starts_with_any(call.arguments[0], {"clamp("}));
            }
        }
        for (const shader_call& call : calls_of(file, code, "atan")) { check(call, call.arguments.size() == 1); }
    }
    // A reviewed call that is gone is struck from the list.
    for (const std::string& stale : unused) { fail("no longer in the shaders: " + stale); }
}

TEST_CASE("every shader that guards its arithmetic includes guarded.glsl before its first use") {
    for (const std::filesystem::path& path : shader_files()) {
        if (path.extension() == ".glsl") { continue; }
        const std::optional<std::string> source = read_text_file(path);
        REQUIRE(source.has_value());
        const std::optional<std::string> expanded = expand_shader_includes(*source, [](const std::string& name) {
            return read_text_file(shader_dir() / name);
        });
        REQUIRE(expanded.has_value());
        const std::string code = without_comments(*expanded);
        const std::size_t first_use = code.find("unit_or(");
        if (first_use == std::string::npos) { continue; }
        const std::string definition = "vec3 unit_or(vec3 v";
        const std::size_t defined = code.find(definition);
        if (defined == std::string::npos || first_use != defined + std::string("vec3 ").size()) {
            fail(path.filename().string() + " calls unit_or before including guarded.glsl");
        }
    }
}
