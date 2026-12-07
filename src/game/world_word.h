#pragma once

// Brief consequences at the place they happen, drawn through the shot-number
// path. Local presentation only; authoritative game state still decides them.

#include <string>
#include <glm/vec3.hpp>

struct game_state;

struct world_word {
    std::string text_key;
    glm::vec3 position{0.0f};
    float age = 0.0f;
};

void push_world_word(game_state& state, const char* text_key, const glm::vec3& position);
void update_world_words(game_state& state, float dt);
