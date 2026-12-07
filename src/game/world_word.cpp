#include "game/world_word.h"
#include "game/game_state.h"

#include <algorithm>
#include <glm/geometric.hpp>

void push_world_word(game_state& state, const char* text_key, const glm::vec3& position) {
    // Holding a control against the same obstruction is one consequence.
    const auto duplicate = std::find_if(state.world_words.begin(), state.world_words.end(), [&](const world_word& word) {
        return word.text_key == text_key && glm::length(word.position - position) < 0.01f;
    });
    if (duplicate == state.world_words.end()) { state.world_words.push_back({text_key, position, 0.0f}); }
}

void update_world_words(game_state& state, const float dt) {
    for (world_word& word : state.world_words) { word.age += std::max(0.0f, dt); }
    const float lifetime = state.tuning.shot_numbers.lifetime_seconds;
    state.world_words.erase(std::remove_if(state.world_words.begin(), state.world_words.end(),
        [lifetime](const world_word& word) { return word.age >= lifetime; }), state.world_words.end());
}
