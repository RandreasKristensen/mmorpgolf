#pragma once

// Plays my accepted shot over time, including consequences at rest, and
// returns the following camera to walking without changing the ball.

#include <glm/vec3.hpp>

struct game_state;

void stop_following(game_state& state, const glm::vec3& watched);
void update_shot_playback(game_state& state, float dt);
