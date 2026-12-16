#pragma once

// Reconstruct retained snapshot sections for the existing shared course loaders.
// This verifies dependency and section digests; callers still validate gameplay
// schemas with course_loader, course_world_loader and hole_loader before admission.
#include "game/course_package.h"

namespace course_package {
struct snapshot {
    json course;
    json world;
    std::vector<json> holes;
    json profile;
};
parsed<snapshot> decode_snapshot(const package& source, const std::string& simulation_dependency);
}
