cmake_minimum_required(VERSION 3.25)
project(course_package_check LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
get_filename_component(MMORPGOLF_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
find_path(MMORPGOLF_GLM_INCLUDE_DIR glm/glm.hpp
    HINTS "$ENV{GLM_INCLUDE_DIR}" "C:/msys64/mingw64/include" "/usr/include" "/usr/local/include" "/opt/homebrew/include"
    NO_CMAKE_FIND_ROOT_PATH REQUIRED)
add_executable(course_package_check
    main.cpp
    "${MMORPGOLF_ROOT}/tests/course_package_tests.cpp"
    "${MMORPGOLF_ROOT}/src/game/course_package.cpp"
    "${MMORPGOLF_ROOT}/src/game/course_snapshot.cpp")
target_include_directories(course_package_check PRIVATE "${MMORPGOLF_ROOT}/src")
target_include_directories(course_package_check SYSTEM PRIVATE "${MMORPGOLF_ROOT}/vendor")
target_compile_options(course_package_check PRIVATE -O2 -Wall -Wextra -Wpedantic -Wshadow -Werror -ffp-contract=off
    "SHELL:-idirafter \"${MMORPGOLF_GLM_INCLUDE_DIR}\"")
if (EMSCRIPTEN)
    set_source_files_properties("${MMORPGOLF_ROOT}/src/game/course_package.cpp" "${MMORPGOLF_ROOT}/src/game/course_snapshot.cpp" PROPERTIES COMPILE_OPTIONS -fno-exceptions)
    target_compile_options(course_package_check PRIVATE "SHELL:-sUSE_ZLIB=1")
    target_link_options(course_package_check PRIVATE "SHELL:-sUSE_ZLIB=1" "SHELL:-sALLOW_MEMORY_GROWTH=1" "SHELL:-sEXIT_RUNTIME=1")
    set_target_properties(course_package_check PROPERTIES SUFFIX ".js")
else()
    if (NOT APPLE)
        set(ZLIB_USE_STATIC_LIBS ON)
    endif()
    find_package(ZLIB REQUIRED)
    target_link_libraries(course_package_check PRIVATE ZLIB::ZLIB)
endif()
