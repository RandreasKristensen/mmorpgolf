#include "game/content_hash.h"

#include <cstddef>
#include <picosha2.h>
#include <vector>

namespace {
bool simulation_file(const std::string& path) {
    if (path.size() < 5 || path.compare(path.size() - 5, 5, ".json") != 0) {
        return false;
    }
    for (const char* folder : simulation_content_folders) {
        const std::string prefix = std::string(folder) + "/";
        if (path.compare(0, prefix.size(), prefix) == 0) {
            return true;
        }
    }
    return false;
}
}

std::uint64_t simulation_content_hash(const content_files& files) {
    std::uint64_t hash = 14695981039346656037ull;  // FNV-1a, fixed byte order
    const auto byte = [&hash](const unsigned char value) { hash = (hash ^ value) * 1099511628211ull; };
    const auto text = [&byte](const std::string_view value) {
        std::uint64_t length = 0;
        for (std::size_t i = 0; i < value.size(); ++i) {
            length += value[i] != '\r' || i + 1 == value.size() || value[i + 1] != '\n';
        }
        // Lengths frame both paths and texts, including embedded NUL bytes.
        for (unsigned shift = 0; shift < 64; shift += 8) {
            byte(static_cast<unsigned char>(length >> shift));
        }
        for (std::size_t i = 0; i < value.size(); ++i) {
            if (value[i] != '\r' || i + 1 == value.size() || value[i + 1] != '\n') {
                byte(static_cast<unsigned char>(value[i]));
            }
        }
    };
    for (const auto& [path, contents] : files) {
        if (simulation_file(path)) {
            text(path);
            text(contents);
        }
    }
    return hash;
}

std::string simulation_dependency_hash(const content_files& files) {
    std::vector<std::uint8_t> framed;
    for (const auto& [path, contents] : files) {
        if (!simulation_file(path)) continue;
        for (const std::string_view value : {std::string_view(path), contents}) {
            std::string normalized;
            for (std::size_t i = 0; i < value.size(); ++i)
                if (value[i] != '\r' || i + 1 == value.size() || value[i + 1] != '\n') normalized += value[i];
            const auto size = static_cast<std::uint64_t>(normalized.size());
            for (unsigned shift = 0; shift < 64; shift += 8) framed.push_back(static_cast<std::uint8_t>(size >> shift));
            framed.insert(framed.end(), normalized.begin(), normalized.end());
        }
    }
    return picosha2::hash256_hex_string(framed);
}
