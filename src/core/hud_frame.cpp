#include "core/hud_frame.h"

#include "core/effect_shelf_frame.h"
#include "game/group_round.h"
#include "game/carried_clubs.h"
#include "game/club_carry_rules.h"
#include "game/left_club_play.h"
#include "game/prompts.h"
#include "game/relief_play.h"
#include "game/mode_dispatch.h"
#include "game/pixel_icon.h"
#include "game/rangefinder.h"
#include "game/scorecard.h"
#include "game/shot_number.h"
#include "game/shot_setup.h"
#include "game/swing.h"
#include "game/text_ids.h"
#include "game/vignette_strength.h"
#include "game/weather.h"
#include "physics/vector_math.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <string>
#include <vector>

namespace {
std::vector<render_xp_drop> xp_drop_rows(const game_state& game, const skill_catalog& skills) {
    std::vector<render_xp_drop> rows;
    const float lifetime = std::max(0.001f, game.tuning.xp_drops.lifetime_seconds);
    for (const xp_drop& drop : game.xp_drops) {
        const skill_definition* skill = find_skill(skills, drop.skill_id);
        render_xp_drop row;
        if (const pixel_icon* icon = skill ? find_pixel_icon(game.icons, skill->icon) : nullptr) {
            row.icon = *icon;
        }
        row.xp = drop.xp;
        row.progress = drop.age / lifetime;
        rows.push_back(row);
    }
    return rows;
}

// My shot's number over my drawn ball: falling and shrinking, fading over
// its last part, a crit bigger.
render_shot_number shot_number_row(const game_state& game, const shot_number_popup& popup, const glm::vec3& ball,
                                   const text_assets& text) {
    const shot_number_tuning& tuning = game.tuning.shot_numbers;
    const float progress = clamp01(popup.age / std::max(0.001f, tuning.lifetime_seconds));
    const float length = clamp01(popup.number.meters / std::max(1.0f, tuning.long_meters));
    float half_height = tuning.half_height + (tuning.long_half_height - tuning.half_height) * length;
    if (popup.number.crit) {
        half_height *= tuning.crit_size;
    }
    half_height *= shot_number_size(tuning, popup.age);
    render_shot_number row;
    row.position = ball;
    row.label = format_text(text, text_hud_shot_number, {{"meters", std::to_string(std::lround(popup.number.meters))}});
    row.crit = popup.number.crit;
    row.half_height = half_height;
    row.lift = tuning.fall * (1.0f - progress);
    const float fade_from = 1.0f - tuning.fade_share;
    row.alpha = progress > fade_from ? clamp01((1.0f - progress) / std::max(0.001f, tuning.fade_share)) : 1.0f;
    return row;
}

// The rangefinder's reading, and the wind as it blows across my view.
void add_rangefinder(render_data& data, const game_state& game, const text_assets& text) {
    const rangefinder_reading& reading = game.rangefinder;
    data.rangefinder_distance_label = reading.distance_meters
        ? format_text(text, text_hud_rangefinder, {{"meters", std::to_string(rounded_rangefinder_meters(*reading.distance_meters))}})
        : lookup_text(text, text_hud_rangefinder_none);
    if (reading.height_meters) {
        const int meters = static_cast<int>(std::lround(*reading.height_meters));
        const char* sign = meters > 0 ? text_hud_rangefinder_uphill : text_hud_rangefinder_downhill;
        data.rangefinder_height_label = format_text(text, text_hud_rangefinder_height,
                                                    {{"sign", meters != 0 ? lookup_text(text, sign) : ""},
                                                     {"meters", std::to_string(std::abs(meters))}});
    }
    if (const std::optional<float> plays_like = plays_like_meters(reading)) {
        data.rangefinder_plays_like_label = format_text(
            text, text_hud_rangefinder_plays_like, {{"meters", std::to_string(rounded_rangefinder_meters(*plays_like))}});
    }
    data.rangefinder_flag = reading.flag;
    data.rangefinder_lock_lit = rangefinder_lock_lit(game);
    const rangefinder_tuning& tuning = game.tuning.rangefinder;
    data.rangefinder_eyepiece = render_eyepiece{rangefinder_magnification(game), tuning.surround_brightness, tuning.surround_saturation};
    const float speed = wind_speed(game.weather);
    char speed_text[16];
    std::snprintf(speed_text, sizeof(speed_text), "%.1f", static_cast<double>(speed));
    data.rangefinder_wind_label = format_text(text, text_hud_rangefinder_wind, {{"speed", speed_text}});
    // Still air is what shows as 0.0.
    if (speed >= 0.05f) {
        data.rangefinder_wind_angle = wrap_angle(wind_heading(game.weather) - view_yaw(game));
    }
}

// The swing dial over the ball: the dialled backswing, the on-time window
// round it (game/swing.h strike_timing_at), and how the hand reads.
render_swing_dial swing_dial_of(const game_state& game, const club_definition& club) {
    const address_state& address = game.address;
    const swing_tuning& swing = game.tuning.swing;
    render_swing_dial dial;
    dial.backswing = address.setup.backswing;
    dial.backswing_max = setup_limits_for(club, game.tuning.setup).backswing_max;
    dial.window = swing.timing_window_seconds / std::max(0.001f, swing.meter_full_seconds);
    if (address.meter_elapsed) {
        dial.meter = swing_meter_rise(*address.meter_elapsed, swing);
        const float off = *dial.meter - dial.backswing;
        dial.hand = off > dial.window ? swing_hand::late : off >= -dial.window ? swing_hand::on_time : swing_hand::setting;
    } else if (address.swing_elapsed) {
        const float timing = address.setup.strike_timing;
        dial.hand = timing > 0.0f ? swing_hand::late : timing < 0.0f ? swing_hand::early : swing_hand::on_time;
    }
    return dial;
}

// Standing over my ball: the preview's start line until the swing, and the
// swing dial with any club but the putter (a putt is measured on the ground,
// core/render_frame.cpp's putt meter).
void add_address_osd(render_data& data, const game_state& game, const club_definition& club) {
    const address_state& address = game.address;
    const bool swinging = address.swing_elapsed || address.meter_elapsed;
    if (address.preview && !swinging) {
        data.osd_line = address.preview->line;
    }
    if (club.club_class != "putter") {
        data.swing_dial = swing_dial_of(game, club);
    }
}

// The club display: each carry slot (renderer/carried_clubs_overlay.h).
void add_club_display(render_data& data, const game_state& game, const text_assets& text) {
    const auto icon_of = [&](const club_definition& club) -> std::optional<pixel_icon> {
        const pixel_icon* icon = find_pixel_icon(game.icons, club.club_class);
        return icon != nullptr ? std::optional<pixel_icon>(*icon) : std::nullopt;
    };
    const auto carried = my_carried_clubs(game);
    const int capacity = my_club_capacity(game);
    for (std::size_t i = 0; i < carried.carried.size(); ++i) {
        if (const club_definition* each = find_club(game.clubs, carried.carried[i])) {
            data.carried_clubs.push_back({lookup_text(text, each->name.c_str()), icon_of(*each), i == carried.selected,
                game.bag_view && i == game.bag_view->replacement, i});
        }
    }
    for (const club_definition& each : game.clubs) {
        if (my_club_left_down(game, each.id)) {
            data.carried_clubs.push_back({format_text(text, text_carried_down, {{"club", lookup_text(text, each.name.c_str())}}),
                icon_of(each), false, false, std::nullopt});
        }
    }
    for (int slot = static_cast<int>(carried.carried.size()); slot < capacity; ++slot) {
        data.carried_clubs.push_back({lookup_text(text, text_carried_empty), std::nullopt, false,
            game.bag_view && game.bag_view->replacement == static_cast<std::size_t>(slot), static_cast<std::size_t>(slot)});
    }
    const club_carry_tuning& carry = game.tuning.player.club_carry;
    for (const int level : {carry.second_total_level, carry.third_total_level}) {
        if (capacity < carried_club_capacity(level, carry)) {
            data.carried_clubs.push_back({format_text(text, text_carried_locked, {{"level", std::to_string(level)}}),
                std::nullopt, false, false, std::nullopt});
        }
    }
}

// Looking into my bag: what F does to the highlighted club (owner): adds it
// into a marked free slot, or swaps it for the marked carried club, which
// A and D move; a carried one goes back.
void add_bag_prompts(render_data& data, const game_state& game, const text_assets& text) {
    const std::string key = lookup_text(text, text_prompt_key_interact);
    const club_definition& highlighted = game.clubs[game.bag_view->highlighted];
    const std::string club = lookup_text(text, highlighted.name.c_str());
    const std::vector<std::string>& carried = game.carried_clubs;
    std::string action;
    if (std::find(carried.begin(), carried.end(), highlighted.id) != carried.end()) {
        action = format_text(text, text_prompt_bag_put_back, {{"club", club}});
    } else if (game.bag_view->replacement >= carried.size()) {
        action = format_text(text, text_prompt_bag_add, {{"club", club}});
    } else {
        action = format_text(text, text_prompt_bag_swap, {{"club", club}});
    }
    data.prompts.push_back(format_text(text, text_prompt_bag_mark,
        {{"left", lookup_text(text, text_controls_key_q)}, {"right", lookup_text(text, text_controls_key_e)}}));
    data.prompts.insert(data.prompts.begin(), format_text(text, text_prompt_press, {{"key", key}, {"action", action}}));
}

// The prompt lines (game/prompts.h) in words: PRESS F TO ..., HOLD F TO ...,
// WALK IN TO ...; none with the setting off.
void add_prompts(render_data& data, const game_state& game, const text_assets& text, const bool interact_prompt) {
    if (game.relief) {
        const char* choices[] = {text_relief_replay, text_relief_lateral, text_relief_line, text_relief_bunker};
        const auto result = selected_relief(game);
        const bool free = game.ball && game.ball->kind != ball_kind::scored;
        const int penalty = game.relief->choice == relief_kind::bunker_outside ? 2 : 1;
        data.prompts.push_back(format_text(text, free ? text_relief_free : text_relief_cost,
            {{"choice", lookup_text(text, choices[static_cast<int>(game.relief->choice)])},
             {"penalty", std::to_string(result ? result->penalty : penalty)}}));
        if (!result) { data.prompts.push_back(lookup_text(text, text_relief_invalid)); }
        data.prompts.push_back(lookup_text(text, text_relief_controls));
        return;
    }
    if (interact_prompt && game.mode == game_mode::walking && game.ball && game.ball->relief.required && !shot_playing(game)) {
        data.prompts.push_back(lookup_text(text, text_relief_required));
    }
    if (!interact_prompt) {
        return;
    }
    const std::string key = lookup_text(text, text_prompt_key_interact);
    for (const prompt_line& line : prompts_here(game)) {
        const std::string action = format_text(text, line.action, {{"hole", line.hole}});
        switch (line.key) {
        case prompt_key::press_f:
            data.prompts.push_back(format_text(text, text_prompt_press, {{"key", key}, {"action", action}}));
            break;
        case prompt_key::hold_f:
            data.prompts.push_back(format_text(text, text_prompt_hold, {{"key", key}, {"action", action}}));
            break;
        case prompt_key::walk_in:
            data.prompts.push_back(format_text(text, text_prompt_walk_in, {{"action", action}}));
            break;
        }
    }
}
}

void add_hud(render_data& data, const game_state& game, const text_assets& text, const skill_catalog& skills,
             const bool interact_prompt) {
    const club_definition* club = club_in_hand(game);
    if (game.mode == game_mode::addressing && game.ball && club != nullptr) {
        add_address_osd(data, game, *club);
    }
    add_club_display(data, game, text);
    data.show_rangefinder = game.rangefinder_active;
    if (data.show_rangefinder) {
        add_rangefinder(data, game, text);
    }
    if (game.bag_view && game.bag_view->highlighted < game.clubs.size()) {
        add_bag_prompts(data, game, text);
    } else if (!data.show_rangefinder) {
        add_prompts(data, game, text, interact_prompt);
    }
    data.show_scorecard = game.scorecard_active;
    data.show_course_results = round_results_shown(game);
    if (data.show_scorecard || data.show_course_results) {
        data.scorecard = build_scorecard_data(game, text.strings);
    }
    if (!data.show_course_results) {
        data.xp_drops = xp_drop_rows(game, skills);
    }
    if (game.shot_number && game.ball) {
        data.shot_number = shot_number_row(game, *game.shot_number, data.ball_position, text);
    }
    const shot_number_tuning& numbers = game.tuning.shot_numbers;
    for (const world_word& word : game.world_words) {
        const float progress = clamp01(word.age / std::max(0.001f, numbers.lifetime_seconds));
        const float alpha = clamp01((1.0f - progress) / std::max(0.001f, numbers.fade_share));
        data.world_words.push_back(render_shot_number{word.position, lookup_text(text, word.text_key.c_str()), false,
            numbers.half_height, numbers.fall * progress, alpha});
    }
    add_effect_shelf(data, game, text);
    data.vignettes = running_vignettes(current_effects(game), game.event_effects, shot_unix_ms(game));
}
