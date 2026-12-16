#include "game/content_files.h"

#include "game/content_hash.h"
#include "game/course_loader.h"
#include "game/course_snapshot.h"
#include "game/course_world_loader.h"
#include "game/hole_loader.h"

#include <map>
#include <utility>

std::optional<std::string> load_simulation_dependency(const std::string& asset_root) {
    std::map<std::string, std::string> files;
    const std::filesystem::path root(asset_root);
    for (const auto* folder : simulation_content_folders) {
        const auto paths = json_files_under(root / folder);
        if (paths.empty()) return std::nullopt;
        for (const auto& path : paths) {
            const auto text = read_text_file(path);
            if (!text) return std::nullopt;
            files.emplace(path.lexically_relative(root).generic_string(), *text);
        }
    }
    content_files views;
    for (const auto& [path, text] : files) views.emplace(path, text);
    return simulation_dependency_hash(views);
}

parsed<loaded_course_package> load_course_package(const std::string& asset_root, const course_definition& course) {
    if (course.package_revision.size() != 64 ||
        course.package_revision.find_first_not_of("0123456789abcdef") != std::string::npos)
        return {std::nullopt, "course package: missing revision"};
    const auto dependency = load_simulation_dependency(asset_root);
    if (!dependency || *dependency != course.simulation_dependency)
        return {std::nullopt, "course package: incompatible core"};
    const auto path = course.package_file.empty()
        ? std::filesystem::path(asset_root) / "world/course_packages" / (course.package_revision + ".course")
        : std::filesystem::path(course.package_file);
    std::error_code error;
    const auto size = std::filesystem::file_size(path, error);
    if (error || size > course_package::max_decoded_bytes)
        return {std::nullopt, "course package: missing or oversized file"};
    const auto text = read_text_file(path);
    if (!text) return {std::nullopt, "course package: cannot read"};
    return parse_course_package(course_package::bytes(text->begin(), text->end()),
        course.package_revision, *dependency, &course);
}
