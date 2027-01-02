cmake_minimum_required(VERSION 3.25)
project(mmorpgolf VERSION 0.3.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(MMORPGOLF_BUILD_TESTS "Build tests" OFF)
# Online play: the Rust bridge to the SpacetimeDB server (net/client_bridge),
# built with cargo. Off, the game is offline only and needs no Rust.
option(MMORPGOLF_NET "Build online play (needs Rust and cargo)" ON)
# Players' builds (tooling/release) open no console window; startup errors
# are then only in SDL's log, so development builds keep the console.
option(MMORPGOLF_NO_CONSOLE "Build mmorpgolf without a console window (Windows)" OFF)

# Builds leave room to playtest alongside: compiles and cargo take a quarter
# of the logical cores and one link runs at a time (links are the
# memory-hungry step).
cmake_host_system_information(RESULT MMORPGOLF_LOGICAL_CORES QUERY NUMBER_OF_LOGICAL_CORES)
math(EXPR MMORPGOLF_QUARTER_CORES "(${MMORPGOLF_LOGICAL_CORES} + 3) / 4")
set(MMORPGOLF_COMPILE_JOBS "" CACHE STRING "Parallel compile jobs (empty: a quarter of the logical cores)")
if (MMORPGOLF_COMPILE_JOBS)
    set(MMORPGOLF_BUILD_JOBS ${MMORPGOLF_COMPILE_JOBS})
else()
    set(MMORPGOLF_BUILD_JOBS ${MMORPGOLF_QUARTER_CORES})
endif()
set_property(GLOBAL PROPERTY JOB_POOLS mmorpgolf_compile=${MMORPGOLF_BUILD_JOBS} mmorpgolf_link=1)
set(CMAKE_JOB_POOL_COMPILE mmorpgolf_compile)
set(CMAKE_JOB_POOL_LINK mmorpgolf_link)

# LLVM's lld links several times faster than GNU ld (the test executable's
# link dominated incremental builds); toolchains without it keep their own.
include(CheckLinkerFlag)
check_linker_flag(CXX "-fuse-ld=lld" MMORPGOLF_HAS_LLD)
if (MMORPGOLF_HAS_LLD)
    add_link_options(-fuse-ld=lld)
endif()

find_package(Python3 REQUIRED COMPONENTS Interpreter)
file(GLOB_RECURSE MMORPGOLF_PACKAGE_INPUTS CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/world/courses/*.json"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/play/*.json"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/world/hub/*.json"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/world/props/*.json"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/interface/fonts/*.json")
add_custom_command(OUTPUT "${CMAKE_CURRENT_SOURCE_DIR}/assets/world/course_packages/catalog.json"
    COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/tooling/course_package/install_runtime.py"
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/assets"
    DEPENDS ${MMORPGOLF_PACKAGE_INPUTS}
        tooling/course_package/install_runtime.py tooling/course_package/compile_snapshots.py
    VERBATIM)
add_custom_target(mmorpgolf-course-packages ALL
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/assets/world/course_packages/catalog.json")

# --- Third-party -------------------------------------------------------------

# MSYS2's SDL3_mixer config looks up its codec libraries (opus, wavpack, ...)
# by plain name, which CMake only finds under the compiler's prefix.
get_filename_component(MMORPGOLF_TOOLCHAIN_BIN "${CMAKE_CXX_COMPILER}" DIRECTORY)
if (MINGW)
    list(APPEND CMAKE_PREFIX_PATH "${MMORPGOLF_TOOLCHAIN_BIN}/..")
endif()

find_package(SDL3 REQUIRED)
find_package(OpenGL REQUIRED)

# Releases link SDL3 and SDL3_mixer statically (tooling/release/build_deps.sh),
# so players need neither installed; development builds use the system ones.
if (TARGET SDL3::SDL3)
    set(MMORPGOLF_SDL3 SDL3::SDL3)
elseif (TARGET SDL3::SDL3-static)
    set(MMORPGOLF_SDL3 SDL3::SDL3-static)
else()
    set(MMORPGOLF_SDL3 SDL3::SDL3-shared)
endif()

find_package(SDL3_mixer QUIET)
if (TARGET SDL3_mixer::SDL3_mixer)
    set(MMORPGOLF_SDL3_MIXER SDL3_mixer::SDL3_mixer)
elseif (TARGET SDL3_mixer::SDL3_mixer-static)
    set(MMORPGOLF_SDL3_MIXER SDL3_mixer::SDL3_mixer-static)
elseif (TARGET SDL3_mixer::SDL3_mixer-shared)
    set(MMORPGOLF_SDL3_MIXER SDL3_mixer::SDL3_mixer-shared)
else()
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(SDL3_MIXER REQUIRED IMPORTED_TARGET sdl3-mixer)
    set(MMORPGOLF_SDL3_MIXER PkgConfig::SDL3_MIXER)
endif()

find_package(glm CONFIG REQUIRED)
find_package(Threads REQUIRED)
if (NOT APPLE)
    set(ZLIB_USE_STATIC_LIBS ON)
endif()
find_package(ZLIB REQUIRED)

# Vendored header-only libraries (nlohmann/json, doctest) are SYSTEM so their
# warnings stay out of ours.
add_library(mmorpgolf-third-party INTERFACE)
target_include_directories(mmorpgolf-third-party SYSTEM INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/vendor)
target_link_libraries(mmorpgolf-third-party INTERFACE glm::glm)

# The test preset makes warnings errors, so the build stays warning-free on
# every compiler a release is built with; other builds only warn, so a newer
# compiler's new warning never stops one.
option(MMORPGOLF_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)
add_library(mmorpgolf-warnings INTERFACE)
if (MSVC)
    target_compile_options(mmorpgolf-warnings INTERFACE /W4 $<$<BOOL:${MMORPGOLF_WARNINGS_AS_ERRORS}>:/WX>)
else()
    target_compile_options(mmorpgolf-warnings INTERFACE -Wall -Wextra -Wpedantic -Wshadow
        $<$<BOOL:${MMORPGOLF_WARNINGS_AS_ERRORS}>:-Werror>)
endif()

file(TO_CMAKE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/assets" MMORPGOLF_ASSETS_DIR)

# Every library below is free of SDL and OpenGL so tests can link it without a
# window. Only the mmorpgolf executable touches SDL/GL.
# Shots must land in the same place here and in the server module
# (server/mmorpgolf_module), so floating point is never fused into FMAs.
add_library(mmorpgolf-determinism INTERFACE)
if (NOT MSVC)
    target_compile_options(mmorpgolf-determinism INTERFACE -ffp-contract=off)
endif()

function(mmorpgolf_library name)
    add_library(${name} STATIC ${ARGN})
    target_include_directories(${name} PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(${name} PUBLIC mmorpgolf-third-party PRIVATE mmorpgolf-warnings mmorpgolf-determinism)
endfunction()

# Pure functional zone: see AGENTS.md.
mmorpgolf_library(mmorpgolf-physics
    src/physics/ball_physics.cpp
    src/physics/collision.cpp
    src/physics/det_math.cpp
    src/physics/flight_model.cpp
    src/physics/cup.cpp
    src/physics/ground_contact.cpp
    src/physics/turf_contact.cpp
    src/physics/ground_mesh.cpp
    src/physics/surface_index.cpp
    src/physics/ground_pad.cpp
    src/physics/impact.cpp
    src/physics/land_relief.cpp
    src/physics/launch.cpp
    src/physics/material_zone.cpp
    src/physics/terrain.cpp
    src/physics/body_collision.cpp
    src/physics/cart_dynamics.cpp
    src/physics/cart_fall.cpp
    src/physics/solid.cpp
    src/physics/wind.cpp
)
target_link_libraries(mmorpgolf-physics PUBLIC Threads::Threads)

mmorpgolf_library(mmorpgolf-profiling
    src/profiling/process_memory.cpp
    src/profiling/profiling.cpp
)

mmorpgolf_library(mmorpgolf-game
    src/game/relief.cpp
    src/game/relief_play.cpp
    src/game/mode_relief.cpp
    src/game/address_approach.cpp
    src/game/address_play.cpp
    src/game/course_care.cpp
    src/game/cart_push.cpp
    src/game/address_view.cpp
    src/game/asset_resolver.cpp
    src/game/bag_place.cpp
    src/game/cart_seats.cpp
    src/game/seated_body.cpp
    src/game/cart_toppling.cpp
    src/game/content_files.cpp
    src/game/course_package_files.cpp
    src/game/content_hash.cpp
    src/game/course_package.cpp
    src/game/course_snapshot.cpp
    src/game/course_package_loader.cpp
    src/game/course_loader.cpp
    src/game/course_map_view.cpp
    src/game/course_session.cpp
    src/game/course_world_loader.cpp
    src/game/delivery.cpp
    src/game/ground_marks.cpp
    src/game/shot_marks.cpp
    src/game/care_rules.cpp
    src/game/movement_marks.cpp
    src/game/effects.cpp
    src/game/effect_catalog.cpp
    src/game/effect_shelf.cpp
    src/game/effect_text.cpp
    src/game/game_content.cpp
    src/game/game_walking.cpp
    src/game/ball_lift.cpp
    src/game/game_state.cpp
    src/game/interactables.cpp
    src/game/prompts.cpp
    src/game/dap_rules.cpp
    src/game/social_dap.cpp
    src/game/place_entry.cpp
    src/game/my_balls.cpp
    src/game/loose_shots.cpp
    src/game/hub_session.cpp
    src/game/boarding.cpp
    src/game/hub_flow.cpp
    src/game/my_balls_rules.cpp
    src/game/hub_loader.cpp
    src/game/hub_scene.cpp
    src/game/body_contact.cpp
    src/game/golf_cart.cpp
    src/game/bag_handling.cpp
    src/game/bag_view.cpp
    src/game/bag_sync.cpp
    src/game/golf_bag.cpp
    src/game/carried_clubs.cpp
    src/game/club_save.cpp
    src/game/left_club_play.cpp
    src/game/gear_paint.cpp
    src/game/golfer.cpp
    src/game/group_round.cpp
    src/game/hole_loader.cpp
    src/game/item_catalog.cpp
    src/game/json_edit.cpp
    src/game/loadout.cpp
    src/game/model_kinds.cpp
    src/game/floodlights.cpp
    src/game/cart_bridge.cpp
    src/game/cart_path.cpp
    src/game/hole_sign.cpp
    src/game/way_sign.cpp
    src/game/tee_box.cpp
    src/game/json_util.cpp
    src/game/lighting_loader.cpp
    src/game/lighting_numbers.cpp
    src/game/look_reload.cpp
    src/game/sun_lighting.cpp
    src/game/mode_dispatch.cpp
    src/game/online_play.cpp
    src/game/motion_sync.cpp
    src/game/movement_step.cpp
    src/game/fallen_body.cpp
    src/game/flag_play.cpp
    src/game/flag_shots.cpp
    src/game/knockout.cpp
    src/game/lightning_play.cpp
    src/game/sent_setup.cpp
    src/game/sync_reconciliation.cpp
    src/game/cart_prediction.cpp
    src/game/picture_loader.cpp
    src/game/visual_tour_loader.cpp
    src/game/pixel_font_data.cpp
    src/game/area_solids.cpp
    src/game/area_surface.cpp
    src/game/play_area.cpp
    src/game/tree_season.cpp
    src/game/tree_looks.cpp
    src/game/progress_rules.cpp
    src/game/statistics.cpp
    src/game/handicap.cpp
    src/game/achievements.cpp
    src/game/progression.cpp
    src/game/rangefinder.cpp
    src/game/green_flags.cpp
    src/game/flight_flags.cpp
    src/game/green_read.cpp
    src/game/pacing.cpp
    src/game/sight_line.cpp
    src/game/radio_playlist.cpp
    src/game/radio_share.cpp
    src/game/radio_index.cpp
    src/game/shared_radio.cpp
    src/game/seat_look.cpp
    src/game/remote_players.cpp
    src/game/ride_sync.cpp
    src/game/reward_rules.cpp
    src/game/skill_catalog.cpp
    src/game/pixel_icon.cpp
    src/game/condition_icons.cpp
    src/game/cursor_art.cpp
    src/game/gamepad_tuning.cpp
    src/game/round_state.cpp
    src/game/save_data.cpp
    src/game/ground_marks_json.cpp
    src/game/save_manager.cpp
    src/game/settings.cpp
    src/game/scorecard.cpp
    src/game/shot_ability.cpp
    src/game/shot_dice.cpp
    src/game/vignette_strength.cpp
    src/game/ball_hit_rules.cpp
    src/game/lightning_rules.cpp
    src/game/shot_number.cpp
    src/game/world_word.cpp
    src/game/watch_action.cpp
    src/game/shot_playback.cpp
    src/game/shot_setup.cpp
    src/game/shot_simulation.cpp
    src/game/flight_cursor.cpp
    src/game/ball_flight.cpp
    src/game/ball_contact.cpp
    src/game/contact_settle.cpp
    src/game/contact_prediction.cpp
    src/game/contact_play.cpp
    src/game/mover_path.cpp
    src/game/step_timeline.cpp
    src/game/shot_snapshot.cpp
    src/game/sky_clock.cpp
    src/game/weather.cpp
    src/game/weather_lighting.cpp
    src/game/string_table.cpp
    src/game/swing.cpp
    src/game/text_assets.cpp
    src/game/prop_loader.cpp
    src/game/text_style.cpp
    src/game/tuning_loader.cpp
    src/game/tuning_panel.cpp
    src/game/utf8.cpp
    src/game/walking.cpp
    src/game/world_sounds.cpp
)
target_link_libraries(mmorpgolf-game PUBLIC mmorpgolf-physics mmorpgolf-profiling ZLIB::ZLIB)
add_dependencies(mmorpgolf-game mmorpgolf-course-packages)
target_compile_definitions(mmorpgolf-game PRIVATE MMORPGOLF_ASSETS_DIR="${MMORPGOLF_ASSETS_DIR}")

# GL-free render data: overlay/menu drawing, world marker and cart batches,
# culling, camera blending. The GL side lives in the executable.
mmorpgolf_library(mmorpgolf-render-data
    src/renderer/bmp_image.cpp
    src/renderer/camera_local.cpp
    src/renderer/camera_transition.cpp
    src/renderer/menu_backdrop.cpp
    src/renderer/bag_batch.cpp
    src/renderer/cart_batch.cpp
    src/renderer/control_icons.cpp
    src/renderer/effect_icons.cpp
    src/renderer/effect_shelf_layout.cpp
    src/renderer/carried_clubs_overlay.cpp
    src/renderer/effect_shelf_overlay.cpp
    src/renderer/vignette_overlay.cpp
    src/renderer/course_map_card.cpp
    src/renderer/course_map_layout.cpp
    src/renderer/course_map_overlay.cpp
    src/renderer/course_map_paint.cpp
    src/renderer/course_map_sheet.cpp
    src/renderer/held_props.cpp
    src/renderer/mesh_instance.cpp
    src/renderer/prop_batch.cpp
    src/renderer/prop_light.cpp
    src/renderer/scattered_light.cpp
    src/renderer/prop_pieces.cpp
    src/renderer/frustum.cpp
    src/renderer/fence_batch.cpp
    src/renderer/floodlight_batch.cpp
    src/renderer/hole_sign_batch.cpp
    src/renderer/plane_mirror.cpp
    src/renderer/cart_mirror.cpp
    src/renderer/water_reflection.cpp
    src/renderer/water_crop.cpp
    src/renderer/water_batch.cpp
    src/renderer/grass_bake.cpp
    src/renderer/grass_baker.cpp
    src/renderer/grass_cache.cpp
    src/renderer/grass_distance.cpp
    src/renderer/grass_pack.cpp
    src/renderer/grass_tile_backing.cpp
    src/renderer/grass_field.cpp
    src/renderer/grass_tile_cache.cpp
    src/renderer/grass_tiles.cpp
    src/renderer/tree_skeleton.cpp
    src/renderer/tree_model.cpp
    src/renderer/falling_leaf.cpp
    src/renderer/flight_ribbon.cpp
    src/renderer/flagstick_shadow.cpp
    src/renderer/scene_capture.cpp
    src/renderer/scene_fault_watch.cpp
    src/renderer/hole_sign_face.cpp
    src/renderer/hole_sign_map.cpp
    src/renderer/map_ink.cpp
    src/renderer/god_menu_overlay.cpp
    src/renderer/hud_overlay.cpp
    src/renderer/book_overlay.cpp
    src/renderer/pixel_icon_draw.cpp
    src/renderer/mouse_cursor_overlay.cpp
    src/renderer/shot_number_overlay.cpp
    src/renderer/osd_overlay.cpp
    src/renderer/swing_dial.cpp
    src/renderer/solid_outline.cpp
    src/renderer/hud_panel.cpp
    src/renderer/menu_logo.cpp
    src/renderer/menu_panel.cpp
    src/renderer/menu_overlay.cpp
    src/renderer/menu_card.cpp
    src/renderer/menu_layout.cpp
    src/renderer/controls_map.cpp
    src/renderer/online_overlay.cpp
    src/renderer/overlay_batch.cpp
    src/renderer/overlay_shading.cpp
    src/renderer/overlay_raster.cpp
    src/renderer/picture_size.cpp
    src/renderer/pixel_font.cpp
    src/renderer/primitive_mesh.cpp
    src/renderer/rangefinder_overlay.cpp
    src/renderer/render_mesh_chunks.cpp
    src/renderer/chunk_thinner.cpp
    src/renderer/render_mesh_lod.cpp
    src/renderer/dap_pose.cpp
    src/renderer/remote_avatar_batch.cpp
    src/renderer/lying_body.cpp
    src/renderer/render_tree.cpp
    src/renderer/scene_lights.cpp
    src/renderer/lamp_shadows.cpp
    src/renderer/scorecard_overlay.cpp
    src/renderer/shadow_casters.cpp
    src/renderer/prop_frame.cpp
    src/renderer/marker_scene.cpp
    src/renderer/caster_index.cpp
    src/renderer/shadow_map_fit.cpp
    src/renderer/shadow_map_schedule.cpp
    src/renderer/tee_mat_batch.cpp
    src/renderer/swing_club.cpp
    src/renderer/swing_pose.cpp
    src/renderer/watch_pose.cpp
    src/renderer/compass_pose.cpp
    src/renderer/figure_arms.cpp
    src/renderer/shader_source.cpp
    src/renderer/sky_visibility.cpp
    src/renderer/terrain_palette.cpp
    src/renderer/cart_path_mesh.cpp
    src/renderer/terrain_render_mesh.cpp
    src/renderer/text_input.cpp
    src/renderer/ui_rect.cpp
    src/renderer/vcr_overlay.cpp
    src/renderer/xp_drop_layout.cpp
    src/renderer/world_bolt.cpp
    src/renderer/world_marker_batch.cpp
    src/renderer/ground_mark_batch.cpp
)
target_link_libraries(mmorpgolf-render-data PUBLIC mmorpgolf-game)

# The game's side of online play (src/net): plain C++ over the bridge's C
# API. The game links the real bridge; tests link a fake one.
mmorpgolf_library(mmorpgolf-net
    src/net/net_client.cpp
    src/net/course_transfer.cpp
    src/net/online_config.cpp
    src/net/room_rows.cpp
)
target_link_libraries(mmorpgolf-net PUBLIC mmorpgolf-game)

if (MMORPGOLF_NET)
    find_program(MMORPGOLF_CARGO cargo REQUIRED)
    set(MMORPGOLF_BRIDGE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/net/client_bridge")
    set(MMORPGOLF_BRIDGE_TARGET_DIR "${CMAKE_BINARY_DIR}/client_bridge")
    set(MMORPGOLF_BRIDGE_CARGO_BUILD "${MMORPGOLF_CARGO}" build --release --manifest-path "${MMORPGOLF_BRIDGE_DIR}/Cargo.toml"
        --target-dir "${MMORPGOLF_BRIDGE_TARGET_DIR}" --jobs ${MMORPGOLF_BUILD_JOBS})
    # MinGW builds link the GNU Rust target; a macOS build links one library
    # for each of CMAKE_OSX_ARCHITECTURES, joined by lipo; other toolchains
    # use cargo's default.
    if (MINGW)
        set(MMORPGOLF_BRIDGE_RUST_TARGET x86_64-pc-windows-gnu)
        set(MMORPGOLF_BRIDGE_LIBRARY "${MMORPGOLF_BRIDGE_TARGET_DIR}/${MMORPGOLF_BRIDGE_RUST_TARGET}/release/libmmorpgolf_client_bridge.a")
        set(MMORPGOLF_BRIDGE_COMMANDS COMMAND ${MMORPGOLF_BRIDGE_CARGO_BUILD} --target ${MMORPGOLF_BRIDGE_RUST_TARGET})
    elseif (APPLE AND CMAKE_OSX_ARCHITECTURES)
        set(MMORPGOLF_BRIDGE_LIBRARY "${MMORPGOLF_BRIDGE_TARGET_DIR}/universal/libmmorpgolf_client_bridge.a")
        set(MMORPGOLF_BRIDGE_COMMANDS)
        set(MMORPGOLF_BRIDGE_ARCH_LIBRARIES)
        set(MMORPGOLF_BRIDGE_ENV)
        if (CMAKE_OSX_DEPLOYMENT_TARGET)
            set(MMORPGOLF_BRIDGE_ENV "MACOSX_DEPLOYMENT_TARGET=${CMAKE_OSX_DEPLOYMENT_TARGET}")
        endif()
        foreach (arch IN LISTS CMAKE_OSX_ARCHITECTURES)
            if (arch STREQUAL "arm64")
                set(rust_target aarch64-apple-darwin)
            else()
                set(rust_target ${arch}-apple-darwin)
            endif()
            list(APPEND MMORPGOLF_BRIDGE_COMMANDS COMMAND "${CMAKE_COMMAND}" -E env ${MMORPGOLF_BRIDGE_ENV}
                ${MMORPGOLF_BRIDGE_CARGO_BUILD} --target ${rust_target})
            list(APPEND MMORPGOLF_BRIDGE_ARCH_LIBRARIES "${MMORPGOLF_BRIDGE_TARGET_DIR}/${rust_target}/release/libmmorpgolf_client_bridge.a")
        endforeach()
        list(APPEND MMORPGOLF_BRIDGE_COMMANDS
            COMMAND "${CMAKE_COMMAND}" -E make_directory "${MMORPGOLF_BRIDGE_TARGET_DIR}/universal"
            COMMAND lipo -create -output "${MMORPGOLF_BRIDGE_LIBRARY}" ${MMORPGOLF_BRIDGE_ARCH_LIBRARIES})
    else()
        set(MMORPGOLF_BRIDGE_LIBRARY "${MMORPGOLF_BRIDGE_TARGET_DIR}/release/${CMAKE_STATIC_LIBRARY_PREFIX}mmorpgolf_client_bridge${CMAKE_STATIC_LIBRARY_SUFFIX}")
        set(MMORPGOLF_BRIDGE_COMMANDS COMMAND ${MMORPGOLF_BRIDGE_CARGO_BUILD})
    endif()
    file(GLOB_RECURSE MMORPGOLF_BRIDGE_SOURCES CONFIGURE_DEPENDS "${MMORPGOLF_BRIDGE_DIR}/src/*.rs")
    add_custom_command(
        OUTPUT "${MMORPGOLF_BRIDGE_LIBRARY}"
        ${MMORPGOLF_BRIDGE_COMMANDS}
        # cargo leaves an unchanged library's time alone; touch it so this
        # step does not run again on every build.
        COMMAND "${CMAKE_COMMAND}" -E touch "${MMORPGOLF_BRIDGE_LIBRARY}"
        DEPENDS ${MMORPGOLF_BRIDGE_SOURCES} "${MMORPGOLF_BRIDGE_DIR}/Cargo.toml" "${MMORPGOLF_BRIDGE_DIR}/Cargo.lock"
        COMMENT "Building the online client bridge (cargo)"
        USES_TERMINAL
        VERBATIM)
    add_custom_target(mmorpgolf-client-bridge-build DEPENDS "${MMORPGOLF_BRIDGE_LIBRARY}")
    add_library(mmorpgolf-client-bridge STATIC IMPORTED)
    set_target_properties(mmorpgolf-client-bridge PROPERTIES IMPORTED_LOCATION "${MMORPGOLF_BRIDGE_LIBRARY}")
    add_dependencies(mmorpgolf-client-bridge mmorpgolf-client-bridge-build)
    if (WIN32)
        # What the Rust standard library, tokio, rustls and keyring need.
        set_property(TARGET mmorpgolf-client-bridge PROPERTY INTERFACE_LINK_LIBRARIES
            ws2_32 userenv bcrypt ntdll secur32 crypt32 ncrypt advapi32 ole32 oleaut32 propsys runtimeobject credui)
    elseif (APPLE)
        set_property(TARGET mmorpgolf-client-bridge PROPERTY INTERFACE_LINK_LIBRARIES
            "-framework CoreFoundation" "-framework Security" iconv)
    else()
        # TLS (OpenSSL) and the Secret Service (D-Bus).
        find_package(PkgConfig REQUIRED)
        pkg_check_modules(MMORPGOLF_BRIDGE_SYSTEM REQUIRED IMPORTED_TARGET openssl dbus-1)
        set_property(TARGET mmorpgolf-client-bridge PROPERTY INTERFACE_LINK_LIBRARIES
            PkgConfig::MMORPGOLF_BRIDGE_SYSTEM pthread dl m)
    endif()
endif()

# SDL-free app logic: startup options, menu flow, audio manifest.
mmorpgolf_library(mmorpgolf-app-logic
    src/audio/audio_manifest.cpp
    src/audio/radio_feed.cpp
    src/audio/sound_placement.cpp
    src/audio/underwater_filter.cpp
    src/audio/voice_pool.cpp
    src/core/god_menu.cpp
    src/core/cart_radio.cpp
    src/core/effect_cursor.cpp
    src/core/mouse_cursor.cpp
    src/core/effect_shelf_frame.cpp
    src/core/hud_frame.cpp
    src/core/input.cpp
    src/core/gamepad.cpp
    src/core/key_bindings.cpp
    src/core/touchpad_drag.cpp
    src/core/light_frame.cpp
    src/core/look_tuning.cpp
    src/core/menu_controls.cpp
    src/core/progress_saver.cpp
    src/core/online_menus.cpp
    src/core/play_screen.cpp
    src/core/tee_book.cpp
    src/core/tee_book_list.cpp
    src/core/tee_book_text.cpp
    src/core/departure_board.cpp
    src/core/render_club.cpp
    src/core/render_frame.cpp
    src/core/render_marks.cpp
    src/core/render_turf.cpp
    src/core/render_held.cpp
    src/core/render_bodies.cpp
    src/core/watch_frame.cpp
    src/core/render_gear.cpp
    src/core/render_online.cpp
    src/core/render_putting.cpp
    src/core/scene_signs.cpp
    src/core/settings_menu.cpp
    src/core/book.cpp
    src/core/book_pages.cpp
    src/core/titles.cpp
    src/core/sky_frame.cpp
    src/core/startup_flow.cpp
    src/core/startup_catalog.cpp
    src/core/settings_flow.cpp
    src/core/controls_screen.cpp
    src/core/visual_tour.cpp
    src/core/scene_photos.cpp
    src/core/startup_options.cpp
    src/core/tape_tracking.cpp
    src/core/vcr_frame.cpp
    src/core/lightning_frame.cpp
    src/core/weather_frame.cpp
)
target_link_libraries(mmorpgolf-app-logic PUBLIC mmorpgolf-render-data Threads::Threads)
# The version the main menu shows: major.minor, and the patch when there is one.
set(MMORPGOLF_VERSION_SHOWN "${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}")
if (PROJECT_VERSION_PATCH)
    string(APPEND MMORPGOLF_VERSION_SHOWN ".${PROJECT_VERSION_PATCH}")
endif()
target_compile_definitions(mmorpgolf-app-logic PRIVATE MMORPGOLF_VERSION="${MMORPGOLF_VERSION_SHOWN}")

# app's side of online play: between the menus and the network client.
mmorpgolf_library(mmorpgolf-online-session
    src/core/online_session.cpp
)
target_link_libraries(mmorpgolf-online-session PUBLIC mmorpgolf-app-logic mmorpgolf-net)

add_executable(mmorpgolf
    src/audio/audio_engine.cpp
    src/audio/radio_stream.cpp
    src/core/app.cpp
    src/core/app_loop.cpp
    src/core/app_benchmark.cpp
    src/core/app_photos.cpp
    src/core/benchmark_driver.cpp
    src/core/benchmark_csv.cpp
    src/core/app_hub.cpp
    src/core/app_radio.cpp
    src/core/app_scene.cpp
    src/core/app_look.cpp
    src/core/app_capture.cpp
    src/core/event_loop.cpp
    src/core/main.cpp
    src/core/screenshot.cpp
    src/core/window.cpp
    src/renderer/backdrop_pass.cpp
    src/renderer/blob_shadow_renderer.cpp
    src/renderer/camcorder_pass.cpp
    src/renderer/scene_fault_pass.cpp
    src/renderer/dynamic_buffer.cpp
    src/renderer/instance_meshes.cpp
    src/renderer/framebuffer.cpp
    src/renderer/gl_loader.cpp
    src/renderer/gl_timer.cpp
    src/renderer/gl_storage.cpp
    src/renderer/fence_renderer.cpp
    src/renderer/floodlight_renderer.cpp
    src/renderer/hole_sign_renderer.cpp
    src/renderer/watch_display.cpp
    src/renderer/club_stamp_display.cpp
    src/renderer/course_map_renderer.cpp
    src/renderer/lighting_uniforms.cpp
    src/renderer/reflection_pass.cpp
    src/renderer/water_renderer.cpp
    src/renderer/grass_renderer.cpp
    src/renderer/grass_tile_store.cpp
    src/renderer/eyepiece_pass.cpp
    src/renderer/overlay_pass.cpp
    src/renderer/prop_renderer.cpp
    src/renderer/renderer_scene.cpp
    src/renderer/renderer_static.cpp
    src/renderer/renderer_frame.cpp
    src/renderer/renderer.cpp
    src/renderer/renderer_look.cpp
    src/renderer/shader.cpp
    src/renderer/shadow_map_pass.cpp
    src/renderer/lamp_shadow_pass.cpp
    src/renderer/sun_shaft_pass.cpp
    src/renderer/tape_pass.cpp
    src/renderer/terrain_renderer.cpp
    src/renderer/texture.cpp
    src/renderer/tree_impostor_renderer.cpp
    src/renderer/tree_renderer.cpp
    src/renderer/falling_leaf_renderer.cpp
    src/renderer/tv_pass.cpp
    src/renderer/weather_renderer.cpp
    src/renderer/world_bolt_renderer.cpp
    src/renderer/world_marker_renderer.cpp
)
set_target_properties(mmorpgolf PROPERTIES OUTPUT_NAME "mmorpgolf")
target_compile_definitions(mmorpgolf PRIVATE SDL_MAIN_HANDLED)
target_link_libraries(mmorpgolf PRIVATE
    mmorpgolf-app-logic
    mmorpgolf-warnings
    ${MMORPGOLF_SDL3}
    ${MMORPGOLF_SDL3_MIXER}
    OpenGL::GL
)
if (WIN32)
    target_sources(mmorpgolf PRIVATE src/platform/windows/mmorpgolf.rc)
    set_source_files_properties(src/platform/windows/mmorpgolf.rc PROPERTIES
        OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/assets/interface/icons/mmorpgolf-icon.ico")
endif()
if (WIN32 AND MMORPGOLF_NO_CONSOLE)
    set_target_properties(mmorpgolf PROPERTIES WIN32_EXECUTABLE ON)
endif()
if (APPLE)
    # mmorpgolf.app. Its icon is the window icon, made into an .icns by macOS's
    # own sips and iconutil.
    set(MMORPGOLF_ICON_BMP "${CMAKE_CURRENT_SOURCE_DIR}/assets/interface/icons/mmorpgolf-icon.bmp")
    set(MMORPGOLF_ICONSET "${CMAKE_BINARY_DIR}/mmorpgolf.iconset")
    set(MMORPGOLF_ICNS "${CMAKE_BINARY_DIR}/mmorpgolf.icns")
    set(MMORPGOLF_ICON_COMMANDS COMMAND "${CMAKE_COMMAND}" -E make_directory "${MMORPGOLF_ICONSET}")
    foreach (icon IN ITEMS 16x16:16 16x16@2x:32 32x32:32 32x32@2x:64 128x128:128 128x128@2x:256 256x256:256)
        string(REPLACE ":" ";" icon_parts "${icon}")
        list(GET icon_parts 0 icon_name)
        list(GET icon_parts 1 icon_pixels)
        list(APPEND MMORPGOLF_ICON_COMMANDS COMMAND sips -s format png -z ${icon_pixels} ${icon_pixels}
            "${MMORPGOLF_ICON_BMP}" --out "${MMORPGOLF_ICONSET}/icon_${icon_name}.png")
    endforeach()
    add_custom_command(
        OUTPUT "${MMORPGOLF_ICNS}"
        ${MMORPGOLF_ICON_COMMANDS}
        COMMAND iconutil -c icns -o "${MMORPGOLF_ICNS}" "${MMORPGOLF_ICONSET}"
        DEPENDS "${MMORPGOLF_ICON_BMP}"
        VERBATIM)
    target_sources(mmorpgolf PRIVATE "${MMORPGOLF_ICNS}")
    set_source_files_properties("${MMORPGOLF_ICNS}" PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    set_target_properties(mmorpgolf PROPERTIES
        MACOSX_BUNDLE ON
        MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/src/platform/macos/Info.plist.in"
        MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}")
endif()
if (MMORPGOLF_NET)
    # The bridge after mmorpgolf-net, which calls it: static libraries link in order.
    target_link_libraries(mmorpgolf PRIVATE mmorpgolf-online-session mmorpgolf-net mmorpgolf-client-bridge)
    target_compile_definitions(mmorpgolf PRIVATE MMORPGOLF_NET=1)
endif()

# Hits the bag through the game's own simulation and prints what each shot
# did (tooling/shot_lab).
add_executable(mmorpgolf-shot-lab EXCLUDE_FROM_ALL tooling/shot_lab/shot_lab_main.cpp)
target_link_libraries(mmorpgolf-shot-lab PRIVATE mmorpgolf-game mmorpgolf-warnings)
target_compile_definitions(mmorpgolf-shot-lab PRIVATE MMORPGOLF_ASSETS_DIR="${MMORPGOLF_ASSETS_DIR}")

# Website artwork uses the same GL-free drawing as the game's title.
add_executable(mmorpgolf-logo EXCLUDE_FROM_ALL tooling/art/logo_export_main.cpp)
target_link_libraries(mmorpgolf-logo PRIVATE mmorpgolf-render-data mmorpgolf-warnings)

# Window and installer artwork uses the title renderer too.
add_executable(mmorpgolf-icon EXCLUDE_FROM_ALL tooling/art/icon_main.cpp)
target_link_libraries(mmorpgolf-icon PRIVATE mmorpgolf-render-data mmorpgolf-warnings)
target_compile_definitions(mmorpgolf-icon PRIVATE MMORPGOLF_ASSETS_DIR="${MMORPGOLF_ASSETS_DIR}")

# Prop inspection uses the executable's actual GL renderer and recording pipeline.
get_target_property(MMORPGOLF_GL_SOURCES mmorpgolf SOURCES)
list(FILTER MMORPGOLF_GL_SOURCES INCLUDE REGEX "^src/renderer/")
add_executable(mmorpgolf-preview-prop EXCLUDE_FROM_ALL
    tooling/art/preview_prop/preview_prop_main.cpp
    src/core/window.cpp src/core/screenshot.cpp ${MMORPGOLF_GL_SOURCES})
target_compile_definitions(mmorpgolf-preview-prop PRIVATE SDL_MAIN_HANDLED MMORPGOLF_ASSETS_DIR="${MMORPGOLF_ASSETS_DIR}")
target_link_libraries(mmorpgolf-preview-prop PRIVATE mmorpgolf-app-logic mmorpgolf-warnings ${MMORPGOLF_SDL3} OpenGL::GL)

# Rendered checks of the picture through the same GL renderer (tooling/picture_check).
add_executable(mmorpgolf-picture-check EXCLUDE_FROM_ALL
    tooling/picture_check/pixel_ball_check.cpp
    tooling/picture_check/picture_check_main.cpp
    tooling/picture_check/check_support.cpp
    tooling/picture_check/grass_check.cpp
    tooling/picture_check/grass_ground_check.cpp
    tooling/picture_check/grass_pond_check.cpp
    tooling/picture_check/grass_horizon_check.cpp
    tooling/picture_check/grass_motion_check.cpp
    tooling/picture_check/grass_tile_check.cpp
    tooling/picture_check/picture_rig.cpp
    tooling/picture_check/water_check.cpp
    tooling/picture_check/water_scene_check.cpp
    tooling/picture_check/water_crop_check.cpp
    tooling/picture_check/tree_check.cpp
    tooling/picture_check/tree_season_check.cpp
    tooling/picture_check/shadow_receiver_check.cpp
    tooling/picture_check/tree_image_check.cpp
    tooling/picture_check/turf_review_check.cpp
    tooling/picture_check/crowd_review_check.cpp
    tooling/picture_check/dap_review_check.cpp
    tooling/picture_check/own_view_review_check.cpp
    tooling/picture_check/pond_review_check.cpp
    tooling/picture_check/blip_sweep_check.cpp
    tooling/picture_check/capture_replay_check.cpp
    tooling/picture_check/fault_check.cpp
    tooling/picture_check/eyepiece_check.cpp
    tooling/picture_check/size_check.cpp
    tooling/picture_check/terrain_lod_check.cpp
    tooling/picture_check/profile_check.cpp
    src/core/window.cpp ${MMORPGOLF_GL_SOURCES})
target_compile_definitions(mmorpgolf-picture-check PRIVATE SDL_MAIN_HANDLED MMORPGOLF_ASSETS_DIR="${MMORPGOLF_ASSETS_DIR}"
    MMORPGOLF_BUILD_DIR="${CMAKE_BINARY_DIR}")
target_link_libraries(mmorpgolf-picture-check PRIVATE mmorpgolf-app-logic mmorpgolf-warnings ${MMORPGOLF_SDL3} OpenGL::GL)

if (MMORPGOLF_NET)
    # A headless client that checks a running server (tooling/net/online_check).
    add_executable(mmorpgolf-online-check EXCLUDE_FROM_ALL
        tooling/net/online_check/online_check_main.cpp
        tooling/net/online_check/check_runtime.cpp
        tooling/net/online_check/booking_checks.cpp
        tooling/net/online_check/practice_checks.cpp
        tooling/net/online_check/hud_checks.cpp
        tooling/net/online_check/radio_checks.cpp
        tooling/net/online_check/social_checks.cpp
        tooling/net/online_check/round_checks.cpp
        tooling/net/online_check/tee_book_timing.cpp)
    target_link_libraries(mmorpgolf-online-check PRIVATE mmorpgolf-net mmorpgolf-client-bridge mmorpgolf-warnings)
    target_compile_definitions(mmorpgolf-online-check PRIVATE MMORPGOLF_ASSETS_DIR="${MMORPGOLF_ASSETS_DIR}")
endif()

# `cmake --install <build> --prefix <dir>`: everything a player's computer
# needs to run the game from <dir>, which tooling/release packs.
if (APPLE)
    # mmorpgolf.app, with assets/ in its Resources, where SDL_GetBasePath points.
    install(TARGETS mmorpgolf BUNDLE DESTINATION .)
    install(DIRECTORY assets DESTINATION mmorpgolf.app/Contents/Resources)
elseif (WIN32)
    # The DLLs are whichever the exe loads from outside Windows, found at
    # install time next to the compiler: MinGW's runtime (a release links SDL
    # statically; a development build with MSYS2's SDL3 also gets its DLLs).
    if (POLICY CMP0207)
        cmake_policy(SET CMP0207 NEW)  # match the DLLs' paths with forward slashes
    endif()
    install(TARGETS mmorpgolf RUNTIME_DEPENDENCY_SET mmorpgolf-runtime RUNTIME DESTINATION .)
    install(RUNTIME_DEPENDENCY_SET mmorpgolf-runtime
        DIRECTORIES "${MMORPGOLF_TOOLCHAIN_BIN}"
        PRE_EXCLUDE_REGEXES "^api-ms-" "^ext-ms-"
        POST_EXCLUDE_REGEXES "/[Ww][Ii][Nn][Dd][Oo][Ww][Ss]/"
        DESTINATION .)
    install(DIRECTORY assets DESTINATION .)
else()
    install(TARGETS mmorpgolf RUNTIME DESTINATION .)
    install(DIRECTORY assets DESTINATION .)
endif()

if (MMORPGOLF_BUILD_TESTS)
    # The server module's plain C++ (server/mmorpgolf_module/src), without the
    # SpacetimeDB parts, so tests check it natively against the game.
    add_library(mmorpgolf-server-rules STATIC
        server/mmorpgolf_module/src/account_rules.cpp
        server/mmorpgolf_module/src/tee_rules.cpp
        server/mmorpgolf_module/src/play_rules.cpp
        server/mmorpgolf_module/src/cart_rules.cpp
        server/mmorpgolf_module/src/movement_rules.cpp
        server/mmorpgolf_module/src/hit_effect_rules.cpp
        server/mmorpgolf_module/src/knockout_rules.cpp
        server/mmorpgolf_module/src/lightning_check_rules.cpp
        server/mmorpgolf_module/src/flight_rules.cpp
        server/mmorpgolf_module/src/flight_codec.cpp
        server/mmorpgolf_module/src/progress_rollup.cpp
        server/mmorpgolf_module/src/server_content.cpp
        server/mmorpgolf_module/src/course_memory.cpp
    )
    target_include_directories(mmorpgolf-server-rules PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/server/mmorpgolf_module/src)
    target_link_libraries(mmorpgolf-server-rules PUBLIC mmorpgolf-game PRIVATE mmorpgolf-warnings mmorpgolf-determinism)

    set(MMORPGOLF_RUNTIME_FIXTURES "${CMAKE_CURRENT_BINARY_DIR}/runtime_fixtures")
    file(GLOB_RECURSE MMORPGOLF_FIXTURE_INPUTS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/*")
    add_custom_command(OUTPUT "${MMORPGOLF_RUNTIME_FIXTURES}/world/course_packages/catalog.json"
        COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/tooling/course_package/install_runtime.py"
            --assets "${CMAKE_CURRENT_SOURCE_DIR}/assets"
            --fixtures "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures" --output "${MMORPGOLF_RUNTIME_FIXTURES}"
        DEPENDS ${MMORPGOLF_FIXTURE_INPUTS} ${MMORPGOLF_PACKAGE_INPUTS}
            tooling/course_package/install_runtime.py tooling/course_package/compile_snapshots.py
        VERBATIM)
    add_custom_target(mmorpgolf-fixture-packages DEPENDS "${MMORPGOLF_RUNTIME_FIXTURES}/world/course_packages/catalog.json")
    add_executable(mmorpgolf-tests
        tests/course_package_tests.cpp
        tests/account_rules_tests.cpp
        tests/audio_manifest_tests.cpp
        tests/radio_tests.cpp
        tests/cart_radio_tests.cpp
        tests/sound_placement_tests.cpp
        tests/underwater_filter_tests.cpp
        tests/voice_pool_tests.cpp
        tests/shot_ability_tests.cpp
        tests/shot_number_tests.cpp
        tests/golf_bag_tests.cpp
        tests/bag_handling_tests.cpp
        tests/practice_tests.cpp
        tests/ball_lift_tests.cpp
        tests/my_balls_tests.cpp
        tests/osd_tests.cpp
        tests/swing_pose_tests.cpp
        tests/body_shape_tests.cpp
        tests/seated_body_tests.cpp
        tests/menu_backdrop_tests.cpp
        tests/course_care_tests.cpp
        tests/hud_snapshots_tests.cpp
    tests/watch_tests.cpp
    tests/compass_tests.cpp
    tests/seat_look_tests.cpp
    tests/hand_motion_tests.cpp
    tests/radio_share_tests.cpp
    tests/club_inventory_tests.cpp
    tests/bag_view_tests.cpp
        tests/hud_frame_tests.cpp
        tests/flight_ribbon_tests.cpp
        tests/shot_snapshot_tests.cpp
        tests/ball_hit_tests.cpp
        tests/knockout_tests.cpp
        tests/lightning_tests.cpp
        tests/lying_body_tests.cpp
        tests/camera_transition_tests.cpp
        tests/cart_dynamics_tests.cpp
        tests/cart_fall_tests.cpp
        tests/cart_righting_tests.cpp
        tests/cart_path_tests.cpp
        tests/cart_path_mesh_tests.cpp
        tests/cart_tests.cpp
        tests/shared_carts_tests.cpp
        tests/content_tests.cpp
        tests/prop_tests.cpp
        tests/controls_tests.cpp
        tests/area_surface_tests.cpp
        tests/course_map_card_tests.cpp
        tests/course_map_sheet_tests.cpp
        tests/course_map_tests.cpp
        tests/course_map_zoom_tests.cpp
        tests/course_tests.cpp
        tests/det_math_tests.cpp
        tests/dynamic_buffer_tests.cpp
        tests/static_cache_tests.cpp
        tests/fence_tests.cpp
        tests/flight_tests.cpp
        tests/impact_tests.cpp
        tests/lie_tests.cpp
        tests/ground_marks_tests.cpp
        tests/cart_push_tests.cpp
        tests/tyre_track_tests.cpp
        tests/floodlight_tests.cpp
        tests/relief_tests.cpp
    tests/gameplay_tests.cpp
        tests/god_menu_tests.cpp
        tests/hazard_tests.cpp
        tests/grass_field_tests.cpp
        tests/grass_oracle.cpp
        tests/grass_pack_tests.cpp
        tests/grass_cache_tests.cpp
        tests/grass_tile_tests.cpp
        tests/tree_season_tests.cpp
        tests/tree_model_tests.cpp
        tests/falling_leaf_tests.cpp
        tests/hole_sign_tests.cpp
        tests/effect_tests.cpp
        tests/effect_cursor_tests.cpp
        tests/mouse_cursor_tests.cpp
        tests/gamepad_tests.cpp
        tests/course_card_tests.cpp
        tests/effect_shelf_tests.cpp
        tests/effect_shelf_overlay_tests.cpp
        tests/xp_drop_layout_tests.cpp
        tests/item_tests.cpp
        tests/tee_box_tests.cpp
        tests/light_frame_tests.cpp
        tests/material_zone_tests.cpp
        tests/menu_logo_tests.cpp
        tests/movement_tests.cpp
        tests/fake_stdb_bridge.cpp
        tests/mode_dispatch_tests.cpp
        tests/net_client_tests.cpp
        tests/interest_rules_tests.cpp
        tests/privacy_inventory_tests.cpp
        tests/progress_rollup_tests.cpp
        tests/online_menus_tests.cpp
        tests/name_tag_zoom_tests.cpp
        tests/scene_capture_tests.cpp
        tests/social_dap_tests.cpp
        tests/hub_flow_tests.cpp
        tests/hub_built_tests.cpp
        tests/online_play_tests.cpp
        tests/live_world_tests.cpp
        tests/bag_sync_tests.cpp
        tests/scorecard_tests.cpp
        tests/sync_harness.cpp
        tests/sync_tests.cpp
        tests/online_session_tests.cpp
        tests/overlay_batch_tests.cpp
        tests/tee_rules_tests.cpp
        tests/play_rules_tests.cpp
        tests/physics_tests.cpp
        tests/swept_contact_tests.cpp
        tests/ball_contact_tests.cpp
        tests/contact_prediction_tests.cpp
        tests/flight_rules_tests.cpp
        tests/profiling_tests.cpp
        tests/progression_tests.cpp
        tests/statistics_tests.cpp
        tests/handicap_tests.cpp
        tests/book_tests.cpp
        tests/save_persistence_tests.cpp
        tests/rangefinder_tests.cpp
        tests/putting_read_tests.cpp
        tests/render_culling_tests.cpp
        tests/render_lod_tests.cpp
        tests/terrain_vertex_tests.cpp
        tests/render_frame_tests.cpp
        tests/server_content_tests.cpp
        tests/shader_tests.cpp
        tests/shader_guard_tests.cpp
        tests/scene_fault_watch_tests.cpp
        tests/scattered_light_tests.cpp
        tests/lamp_shadow_tests.cpp
        tests/look_tuning_tests.cpp
        tests/shadow_map_tests.cpp
        tests/shadow_map_schedule_tests.cpp
        tests/shot_simulation_tests.cpp
        tests/sky_clock_tests.cpp
        tests/water_light_tests.cpp
        tests/water_crop_tests.cpp
        tests/cart_mirror_tests.cpp
        tests/weather_tests.cpp
        tests/weather_frame_tests.cpp
        tests/sky_visibility_tests.cpp
        tests/settings_tests.cpp
        tests/startup_flow_tests.cpp
        tests/visual_tour_tests.cpp
        tests/scene_photos_tests.cpp
        tests/startup_options_tests.cpp
        tests/text_assets_tests.cpp
        tests/text_input_tests.cpp
        tests/text_layout_tests.cpp
        tests/utf8_tests.cpp
        tests/world_bolt_tests.cpp
        tests/world_marker_tests.cpp
    )
    add_dependencies(mmorpgolf-tests mmorpgolf-fixture-packages)
    set_target_properties(mmorpgolf-tests PROPERTIES OUTPUT_NAME "mmorpgolf-tests")
    target_link_libraries(mmorpgolf-tests PRIVATE mmorpgolf-online-session mmorpgolf-server-rules mmorpgolf-determinism)
    target_include_directories(mmorpgolf-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests)
    file(TO_CMAKE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures" MMORPGOLF_TEST_FIXTURES_DIR)
    file(TO_CMAKE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/src" MMORPGOLF_SOURCE_DIR)
    target_compile_definitions(mmorpgolf-tests PRIVATE
        MMORPGOLF_ASSETS_DIR="${MMORPGOLF_ASSETS_DIR}"
        MMORPGOLF_TEST_FIXTURES_DIR="${MMORPGOLF_TEST_FIXTURES_DIR}"
        MMORPGOLF_RUNTIME_FIXTURES_DIR="${MMORPGOLF_RUNTIME_FIXTURES}"
        MMORPGOLF_SOURCE_DIR="${MMORPGOLF_SOURCE_DIR}"
    )
endif()
