#pragma once

// What the HUD shows this frame, decided in one place from the game state
// (the table in docs/rendering_rules.md, "What is on screen"): the effect
// shelf with its standing squares, the club label, XP drops, my shot's number,
// the prompt lines along the bottom, the club picker, the rangefinder's
// reading, the scorecard, and at address the shot preview's start line and
// the swing dial. Nothing else in the frame turns HUD elements on. GL-free,
// so it is unit tested.

#include "game/game_state.h"
#include "game/skill_catalog.h"
#include "game/text_assets.h"
#include "renderer/render_data.h"

// `interact_prompt` is the setting; `data.ball_position` is already the drawn ball's.
void add_hud(render_data& data, const game_state& game, const text_assets& text, const skill_catalog& skills,
             bool interact_prompt);
