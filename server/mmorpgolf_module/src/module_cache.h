#pragma once

// The module's memo of parsed content and built courses. It is the one piece
// of module-global mutable state AGENTS.md allows: a pure cache of the
// embedded core and immutable table revisions, built on first use and rebuilt if the instance
// restarts. It never holds game state; that lives in the tables (lib.cpp).

#include "server_content.h"

#include <string>
#include <functional>
#include <memory>

using server_course_handle = std::shared_ptr<const server_course>;

// The parsed content, or nullptr when the embedded content is broken
// (content_error says why; init refuses to publish then).
const server_content* cached_content();
const std::string& content_error();

// The course, built on first use. nullptr when it is unknown or fails to build.
server_course_handle cached_hub();

const std::string& cached_dependency();
server_course_handle cached_revision(const std::string& revision,
    const std::function<parsed<loaded_course_package>()>& reader);
