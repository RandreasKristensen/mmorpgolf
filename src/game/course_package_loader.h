#pragma once

// Semantic package admission shared by disk clients and server-owned table readers.
#include "game/course_package.h"
#include "game/course_definition.h"
#include "game/course_world_definition.h"
#include "game/hole_data.h"
#include <map>

struct loaded_course_package {
    course_definition course;
    course_world_definition world;
    std::vector<hole_data> holes;
    std::map<std::string, course_package::bytes> render_assets;
    std::string manifest;
};
// A course's holes and where each starts, without the land they lie on.
struct course_outline_package {
    std::vector<hole_data> holes;
    std::vector<course_world_hole_start> hole_starts;
};
// The rest of the package is neither decoded nor checked: loading it is what admits a course.
parsed<course_outline_package> parse_course_outline(const course_package::bytes& encoded, const course_definition& course);

parsed<loaded_course_package> parse_course_package(const course_package::bytes& encoded,
    const std::string& revision, const std::string& dependency,
    const course_definition* presentation = nullptr);

// Only for blocks whose checksums were already verified by the shared decoder.
parsed<loaded_course_package> parse_course_sections(const course_package::package& source,
    const std::string& dependency, const course_definition* presentation = nullptr);
