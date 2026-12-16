#pragma once

// The scene fault check (renderer/scene_fault_pass.h) and the shaders' guards
// (assets/picture/shaders/guarded.glsl) on this GPU, with no course:
// - NaN, +infinity, -infinity, normalize(0), an overflow and a bright valid
//   highlight drawn into one pixel of a target in the scene's format: the check
//   counts and places exactly what a readback of the stored target finds not
//   finite, and the format keeps NaN, +infinity and normalize(0) for it to find;
// - clean frames, a one-frame fault and repeated faults, each reading matched
//   to the frame it checked;
// - the check's cost at the shipped picture's size, on the GPU and the CPU;
// - every barely covered tree image texel's stored normal decoded, and unit_or
//   at and towards nothing: finite and of unit length.

#include <filesystem>
#include <string>

struct fault_check_result {
    bool ran = false;
    int failures = 0;
};

fault_check_result check_scene_faults(const std::string& asset_root, const std::filesystem::path& out);
