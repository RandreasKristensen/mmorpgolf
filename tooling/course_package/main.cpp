#define DOCTEST_CONFIG_IMPLEMENT
#include <doctest.h>
#include "game/course_package.h"
#include "game/course_snapshot.h"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>

int main(int argc, char** argv) {
    if (argc == 3 && std::string(argv[1]) == "--verify-directory") {
        std::error_code error;
        std::filesystem::directory_iterator entries(argv[2], error);
        if (error) return 1;
        std::size_t count = 0;
        for (; !error && entries != std::filesystem::directory_iterator(); entries.increment(error)) {
            if (entries->path().extension() != ".course") continue;
            std::ifstream file(entries->path(), std::ios::binary);
            if (!file) return 1;
            const course_package::bytes data{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
            const auto decoded = course_package::decode(data);
            if (!decoded.value) {
                std::cerr << entries->path() << ": " << decoded.error << '\n';
                return 1;
            }
            if (course_package::hex_digest(decoded.value->revision) != entries->path().stem().string()) {
                std::cerr << entries->path() << ": revision mismatch\n";
                return 1;
            }
            const auto snapshot = course_package::decode_snapshot(*decoded.value, std::string(64, '0'));
            if (!snapshot.value) {
                std::cerr << entries->path() << ": " << snapshot.error << '\n';
                return 1;
            }
            ++count;
        }
        if (error || count == 0) return 1;
        std::cout << "Verified " << count << " package containers\n";
        return 0;
    }
    return doctest_lite::run_tests(argc > 1 ? argv[1] : "");
}
