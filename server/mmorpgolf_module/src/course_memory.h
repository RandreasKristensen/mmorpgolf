#pragma once

// Owned storage of a built server course, including nested vector capacities.
#include "server_content.h"
#include <cstddef>

std::size_t server_course_bytes(const server_course& course);
