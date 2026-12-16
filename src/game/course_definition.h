#pragma once

// A scored course manifest. Environment belongs to place_definition; only
// courses have hole files and a round.
#include "game/place_definition.h"

struct course_definition : place_definition {
    std::vector<std::string> holes;
    std::string package_revision;
    std::string profile_digest;
    std::string package_file;
    std::string simulation_dependency;
};
