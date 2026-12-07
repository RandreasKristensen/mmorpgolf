#pragma once

// What the keys do here now, as the HUD's prompt lines say it: first what F
// does with the nearest thing in reach (game/interactables.h), then holding F
// where that lifts a ball, then walking into a cart seat's door. Only what can
// be done is offered: a taken seat offers nothing. Controls that always work
// (G, B, C, Caps Lock, Ctrl, Tab, the wheel) are never prompts. Pure.

#include "game/game_state.h"

#include <string>
#include <vector>

enum class prompt_key {
    press_f,
    hold_f,
    walk_in  // into a cart seat's door
};

struct prompt_line {
    prompt_key key = prompt_key::press_f;
    const char* action = nullptr;  // a text id
    std::string hole;              // the hole number a tee's action names
};

std::vector<prompt_line> prompts_here(const game_state& state);
