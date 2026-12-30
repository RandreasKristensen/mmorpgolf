#pragma once

// Keys into the string table (assets/interface/text/en.json) and names of text styles
// (assets/interface/text/styles.json). Tests check that every `text_*` id here exists
// in en.json and every `style_*` id exists in text_styles.json, so keep one
// constant per line in this exact form.
//
// Skill names are looked up as "skill.<skill_id>" (see skill_text_key).

#include <string>

// The browser page after signing in online (not drawn by the game)
inline constexpr const char* text_online_browser_signed_in = "online.browser.signed_in";
inline constexpr const char* text_online_browser_failed = "online.browser.failed";
// Taken out of an online round's room while still connected
inline constexpr const char* text_online_room_lost = "online.room_lost";
// The menu message after a knockout, online or offline.
inline constexpr const char* text_menu_knocked_out = "menu.knocked_out";
// The server's tee_in_use refusal, shown before asking when the tee is taken.
inline constexpr const char* text_online_tee_in_use = "online.error.tee_in_use";
// Teeing up with my ball still in its cup, offline and the server's
// ball_in_cup refusal.
inline constexpr const char* text_ball_in_cup = "online.error.ball_in_cup";
// Teeing up with my ball in play on another hole, not giving it up, offline
// and the server's ball_in_play refusal.
inline constexpr const char* text_ball_in_play = "online.error.ball_in_play";

// Startup menus
inline constexpr const char* text_menu_loading = "menu.loading";
// The title logo's name, standing in its grass (renderer/menu_logo.h).
inline constexpr const char* text_menu_logo_name = "menu.logo.name";
inline constexpr const char* text_menu_main_signed_in = "menu.main.signed_in";
inline constexpr const char* text_menu_main_signed_in_unnamed = "menu.main.signed_in_unnamed";
inline constexpr const char* text_menu_main_credits = "menu.main.credits";
inline constexpr const char* text_menu_main_play_online = "menu.main.play_online";
inline constexpr const char* text_menu_main_play_offline = "menu.main.play_offline";
inline constexpr const char* text_menu_main_link_login = "menu.main.link_login";
inline constexpr const char* text_menu_main_support_code = "menu.main.support_code";
inline constexpr const char* text_menu_main_sign_out = "menu.main.sign_out";
inline constexpr const char* text_menu_main_help = "menu.main.help";
inline constexpr const char* text_menu_main_settings = "menu.main.settings";
inline constexpr const char* text_menu_main_quit = "menu.main.quit";
inline constexpr const char* text_menu_help_title = "menu.help.title";
inline constexpr const char* text_menu_tour_picker_playing = "menu.tour_picker.playing";
inline constexpr const char* text_menu_natural_shape_title = "menu.natural_shape.title";
inline constexpr const char* text_menu_natural_shape_subtitle = "menu.natural_shape.subtitle";
inline constexpr const char* text_menu_natural_shape_draw = "menu.natural_shape.draw";
inline constexpr const char* text_menu_natural_shape_draw_hint = "menu.natural_shape.draw_hint";
inline constexpr const char* text_menu_natural_shape_neutral = "menu.natural_shape.neutral";
inline constexpr const char* text_menu_natural_shape_neutral_hint = "menu.natural_shape.neutral_hint";
inline constexpr const char* text_menu_natural_shape_fade = "menu.natural_shape.fade";
inline constexpr const char* text_menu_natural_shape_fade_hint = "menu.natural_shape.fade_hint";
inline constexpr const char* text_menu_transport_cart = "menu.transport.cart";
inline constexpr const char* text_menu_transport_carry = "menu.transport.carry";
inline constexpr const char* text_hub_transport = "hub.transport";
inline constexpr const char* text_hub_transport_hint = "hub.transport_hint";
inline constexpr const char* text_hub_carry_only = "hub.carry_only";
inline constexpr const char* text_menu_settings_title = "menu.settings.title";
inline constexpr const char* text_menu_settings_back = "menu.settings.back";
inline constexpr const char* text_menu_settings_search_hint = "menu.settings.search_hint";
inline constexpr const char* text_menu_settings_search = "menu.settings.search";

// The cart radio's display (core/cart_radio.h)
inline constexpr const char* text_radio_playing = "radio.playing";
inline constexpr const char* text_radio_playing_mix = "radio.playing_mix";
inline constexpr const char* text_radio_stopped = "radio.stopped";
inline constexpr const char* text_radio_stopped_mix = "radio.stopped_mix";
inline constexpr const char* text_radio_no_songs = "radio.no_songs";
inline constexpr const char* text_radio_search = "radio.search";

// Online menus
inline constexpr const char* text_menu_online_title = "menu.online.title";
inline constexpr const char* text_menu_login_subtitle = "menu.login.subtitle";
inline constexpr const char* text_menu_login_unavailable = "menu.login.unavailable";
inline constexpr const char* text_menu_login_needed = "menu.login.needed";
inline constexpr const char* text_menu_login_browser = "menu.login.browser";
inline constexpr const char* text_menu_login_signing_in = "menu.login.signing_in";
inline constexpr const char* text_menu_login_sign_in = "menu.login.sign_in";
inline constexpr const char* text_menu_login_sign_in_hint = "menu.login.sign_in.hint";
inline constexpr const char* text_menu_login_retry = "menu.login.retry";
inline constexpr const char* text_menu_login_retry_hint = "menu.login.retry.hint";
inline constexpr const char* text_menu_login_cancel = "menu.login.cancel";
inline constexpr const char* text_menu_login_cancel_hint = "menu.login.cancel.hint";
inline constexpr const char* text_menu_login_back = "menu.login.back";
inline constexpr const char* text_menu_login_back_hint = "menu.login.back.hint";
inline constexpr const char* text_menu_name_title = "menu.name.title";
inline constexpr const char* text_menu_name_subtitle = "menu.name.subtitle";
inline constexpr const char* text_menu_name_waiting = "menu.name.waiting";
inline constexpr const char* text_menu_name_ok = "menu.name.ok";
inline constexpr const char* text_menu_name_ok_hint = "menu.name.ok.hint";
inline constexpr const char* text_menu_name_have_account = "menu.name.have_account";
inline constexpr const char* text_menu_name_have_account_hint = "menu.name.have_account.hint";
inline constexpr const char* text_menu_link_entry_title = "menu.link_entry.title";
inline constexpr const char* text_menu_link_entry_subtitle = "menu.link_entry.subtitle";
inline constexpr const char* text_menu_link_entry_waiting = "menu.link_entry.waiting";
inline constexpr const char* text_menu_link_entry_ok = "menu.link_entry.ok";
inline constexpr const char* text_menu_link_entry_ok_hint = "menu.link_entry.ok.hint";
inline constexpr const char* text_menu_link_entry_back_hint = "menu.link_entry.back.hint";
inline constexpr const char* text_menu_link_code_waiting = "menu.link_code.waiting";
inline constexpr const char* text_menu_link_code_expires = "menu.link_code.expires";
inline constexpr const char* text_menu_link_code_done = "menu.link_code.done";
inline constexpr const char* text_menu_support_code_expires = "menu.support_code.expires";
inline constexpr const char* text_menu_privacy = "menu.privacy";
inline constexpr const char* text_menu_privacy_hint = "menu.privacy.hint";
inline constexpr const char* text_menu_joining_subtitle = "menu.joining.subtitle";
inline constexpr const char* text_menu_joining_message = "menu.joining.message";
inline constexpr const char* text_menu_joining_cancel_hint = "menu.joining.cancel.hint";

// The controls screen (renderer/controls_map.h): its tabs, its sections'
// headings, and each way to play's sections, lines "KEYS\tWHAT THEY DO".
inline constexpr const char* text_controls_tab_mouse = "controls.tab.mouse";
inline constexpr const char* text_controls_tab_touchpad = "controls.tab.touchpad";
inline constexpr const char* text_controls_tab_controller = "controls.tab.controller";
inline constexpr const char* text_controls_section_on_foot = "controls.section.on_foot";
inline constexpr const char* text_controls_section_cart = "controls.section.cart";
inline constexpr const char* text_controls_section_ball = "controls.section.ball";
inline constexpr const char* text_controls_section_menus = "controls.section.menus";
inline constexpr const char* text_controls_mouse_on_foot = "controls.mouse.on_foot";
inline constexpr const char* text_controls_mouse_cart = "controls.mouse.cart";
inline constexpr const char* text_controls_mouse_ball = "controls.mouse.ball";
inline constexpr const char* text_controls_mouse_menus = "controls.mouse.menus";
inline constexpr const char* text_controls_touchpad_on_foot = "controls.touchpad.on_foot";
inline constexpr const char* text_controls_touchpad_cart = "controls.touchpad.cart";
inline constexpr const char* text_controls_touchpad_ball = "controls.touchpad.ball";
inline constexpr const char* text_controls_touchpad_menus = "controls.touchpad.menus";
inline constexpr const char* text_controls_controller_on_foot = "controls.controller.on_foot";
inline constexpr const char* text_controls_controller_cart = "controls.controller.cart";
inline constexpr const char* text_controls_controller_ball = "controls.controller.ball";
inline constexpr const char* text_controls_controller_menus = "controls.controller.menus";
// The keys the bag's swap mark moves by (core/hud_frame.cpp).
inline constexpr const char* text_controls_key_q = "controls.key_q";
inline constexpr const char* text_controls_key_e = "controls.key_e";
// The key a prompt line names for F (a controller's in its "pad." entry).
inline constexpr const char* text_prompt_key_interact = "prompt.key_interact";

// HUD
inline constexpr const char* text_hud_fps = "hud.fps";
// The bag's club picker; why my ball cannot be addressed.
inline constexpr const char* text_hud_bag_on_back = "hud.bag_on_back";
inline constexpr const char* text_hud_flag_in_hand = "hud.flag_in_hand";
inline constexpr const char* text_hud_hands_full = "hud.hands_full";
inline constexpr const char* text_prompt_push_cart = "prompt.push_cart";
inline constexpr const char* text_hud_care_penalty = "hud.care_penalty";
inline constexpr const char* text_prompt_turf_pick_up = "prompt.turf_pick_up";
inline constexpr const char* text_prompt_turf_replace = "prompt.turf_replace";
inline constexpr const char* text_prompt_turf_lay_down = "prompt.turf_lay_down";
inline constexpr const char* text_prompt_bottle_take = "prompt.bottle_take";
inline constexpr const char* text_prompt_divot_fill = "prompt.divot_fill";
inline constexpr const char* text_prompt_bottle_return = "prompt.bottle_return";
inline constexpr const char* text_prompt_mark_repair = "prompt.mark_repair";
inline constexpr const char* text_prompt_rake_take = "prompt.rake_take";
inline constexpr const char* text_prompt_rake_sand = "prompt.rake_sand";
inline constexpr const char* text_prompt_rake_lay_down = "prompt.rake_lay_down";
// The swing clock's hours: the backswing from address (6) to the top (12).
inline constexpr const char* text_hud_swing_six = "hud.swing.six";
inline constexpr const char* text_hud_swing_nine = "hud.swing.nine";
inline constexpr const char* text_hud_swing_twelve = "hud.swing.twelve";
// The rangefinder: its reading and unit, the reading at the sky, its flag lock and the wind.
inline constexpr const char* text_hud_rangefinder = "hud.rangefinder";
inline constexpr const char* text_hud_rangefinder_unit = "hud.rangefinder.unit";
inline constexpr const char* text_hud_rangefinder_none = "hud.rangefinder.none";
inline constexpr const char* text_hud_rangefinder_flag = "hud.rangefinder.flag";
inline constexpr const char* text_hud_rangefinder_wind = "hud.rangefinder.wind";
// The height of what it reads over the ground under me, signed up or down hill.
inline constexpr const char* text_hud_rangefinder_height = "hud.rangefinder.height";
inline constexpr const char* text_hud_rangefinder_uphill = "hud.rangefinder.uphill";
inline constexpr const char* text_hud_rangefinder_downhill = "hud.rangefinder.downhill";
// The distance it plays like on the slope.
inline constexpr const char* text_hud_rangefinder_plays_like = "hud.rangefinder.plays_like";
// The effect shelf (game/effect_text.h): a square's minutes left and the hidden
// count, and the lines saying what an effect changes.
inline constexpr const char* text_hud_effect_minutes = "hud.effect_minutes";
inline constexpr const char* text_hud_effect_more = "hud.effect_more";
inline constexpr const char* text_hud_effect_more_many = "hud.effect_more_many";
inline constexpr const char* text_effect_change_percent = "effect.change.percent";
inline constexpr const char* text_effect_change_flat = "effect.change.flat";
inline constexpr const char* text_effect_target_walk_speed = "effect.target.walk_speed";
inline constexpr const char* text_effect_target_cart_top_speed = "effect.target.cart_top_speed";
inline constexpr const char* text_effect_target_cart_uphill = "effect.target.cart_uphill";
inline constexpr const char* text_effect_target_cart_drift = "effect.target.cart_drift";
inline constexpr const char* text_effect_target_shot_spread = "effect.target.shot_spread";
inline constexpr const char* text_effect_target_shot_club_speed = "effect.target.shot_club_speed";
inline constexpr const char* text_effect_target_all_xp = "effect.target.all_xp";
inline constexpr const char* text_effect_target_skill_xp = "effect.target.skill_xp";
inline constexpr const char* text_hud_xp_drop = "hud.xp_drop";
inline constexpr const char* text_hud_shot_number = "hud.shot_number";
inline constexpr const char* text_hud_paces = "hud.paces";
// A shot lost in water, as the ball goes back
inline constexpr const char* text_hud_water_penalty = "hud.water_penalty";
inline constexpr const char* text_hud_ball_hit_penalty = "hud.ball_hit_penalty";
inline constexpr const char* text_hud_flag_penalty = "hud.flag_penalty";
inline constexpr const char* text_hud_stroke_replayed = "hud.stroke_replayed";
inline constexpr const char* text_hud_early = "hud.early";
inline constexpr const char* text_hud_late = "hud.late";
inline constexpr const char* text_hud_taken = "hud.taken";
inline constexpr const char* text_menu_licences_title = "menu.licences.title";
inline constexpr const char* text_menu_pause_resume = "menu.pause.resume";
inline constexpr const char* text_menu_pause_home = "menu.pause.home";
inline constexpr const char* text_menu_pause_relief = "menu.pause.relief";
inline constexpr const char* text_menu_pause_main_menu = "menu.pause.main_menu";
inline constexpr const char* text_menu_tab_customization = "menu.settings.tab.customization";
inline constexpr const char* text_menu_tab_sound = "menu.settings.tab.sound";
inline constexpr const char* text_menu_tab_screen = "menu.settings.tab.screen";
inline constexpr const char* text_menu_tab_controls = "menu.settings.tab.controls";
inline constexpr const char* text_menu_tab_account = "menu.settings.tab.account";
inline constexpr const char* style_menu_tab = "menu_tab";
inline constexpr const char* style_licence_body = "licence_body";
// Online with the connection lost: the game is getting it back.
inline constexpr const char* text_hud_reconnecting = "hud.reconnecting";
// The effect shelf's standing squares (core/effect_shelf_frame.h): offline
// play, and where my bag is.
inline constexpr const char* text_hud_status_offline = "hud.status.offline";
inline constexpr const char* text_hud_status_offline_description = "hud.status.offline_description";
inline constexpr const char* text_hud_status_bag_cart = "hud.status.bag_cart";
inline constexpr const char* text_hud_status_bag_back = "hud.status.bag_back";
inline constexpr const char* text_hud_status_bag_ground = "hud.status.bag_ground";
// The prompt lines (game/prompts.h): how the key is used, and each action.
inline constexpr const char* text_prompt_press = "prompt.press";
inline constexpr const char* text_prompt_hold = "prompt.hold";
inline constexpr const char* text_prompt_walk_in = "prompt.walk_in";
inline constexpr const char* text_prompt_dap = "prompt.dap";
inline constexpr const char* text_prompt_tee_book = "prompt.tee_book";
inline constexpr const char* text_prompt_bus = "prompt.bus";
inline constexpr const char* text_prompt_tee_off = "prompt.tee_off";
inline constexpr const char* text_prompt_warmup = "prompt.warmup";
inline constexpr const char* text_prompt_address = "prompt.address";
inline constexpr const char* text_prompt_play_spare = "prompt.play_spare";
inline constexpr const char* text_prompt_cup_ball = "prompt.cup_ball";
inline constexpr const char* text_prompt_flag_out = "prompt.flag_out";
inline constexpr const char* text_prompt_flag_in = "prompt.flag_in";
inline constexpr const char* text_prompt_flag_pick_up = "prompt.flag_pick_up";
inline constexpr const char* text_prompt_flag_lay_down = "prompt.flag_lay_down";
inline constexpr const char* text_prompt_collectible = "prompt.collectible";
inline constexpr const char* text_prompt_bag = "prompt.bag";
inline constexpr const char* text_prompt_fallen_bag = "prompt.fallen_bag";
inline constexpr const char* text_prompt_left_clubs = "prompt.left_clubs";
inline constexpr const char* text_prompt_bag_add = "prompt.bag_add";
inline constexpr const char* text_prompt_bag_swap = "prompt.bag_swap";
inline constexpr const char* text_prompt_bag_put_back = "prompt.bag_put_back";
inline constexpr const char* text_prompt_bag_mark = "prompt.bag_mark";
inline constexpr const char* text_carried_down = "carried.down";
inline constexpr const char* text_carried_empty = "carried.empty";
inline constexpr const char* text_carried_locked = "carried.locked";
inline constexpr const char* text_prompt_tipped_cart = "prompt.tipped_cart";
inline constexpr const char* text_prompt_tee_station = "prompt.tee_station";
inline constexpr const char* text_prompt_tee_off_hole = "prompt.tee_off_hole";
inline constexpr const char* text_prompt_give_up_tee_off = "prompt.give_up_tee_off";
inline constexpr const char* text_prompt_pick_up_ball = "prompt.pick_up_ball";
inline constexpr const char* text_prompt_drive = "prompt.drive";
inline constexpr const char* text_prompt_ride = "prompt.ride";

// The weather's kinds (game/weather.h) and the compass points the wind comes from
inline constexpr const char* text_weather_clear = "weather.clear";
inline constexpr const char* text_weather_cloudy = "weather.cloudy";
inline constexpr const char* text_weather_light_fog = "weather.light_fog";
inline constexpr const char* text_weather_fog = "weather.fog";
inline constexpr const char* text_weather_light_rain = "weather.light_rain";
inline constexpr const char* text_weather_rain = "weather.rain";
inline constexpr const char* text_weather_heavy_rain = "weather.heavy_rain";
inline constexpr const char* text_weather_thunderstorm = "weather.thunderstorm";
inline constexpr const char* text_weather_sun_shower = "weather.sun_shower";
inline constexpr const char* text_compass_n = "compass.n";
inline constexpr const char* text_compass_ne = "compass.ne";
inline constexpr const char* text_compass_e = "compass.e";
inline constexpr const char* text_compass_se = "compass.se";
inline constexpr const char* text_compass_s = "compass.s";
inline constexpr const char* text_compass_sw = "compass.sw";
inline constexpr const char* text_compass_w = "compass.w";
inline constexpr const char* text_compass_nw = "compass.nw";

// The god menu (core/god_menu.h)
inline constexpr const char* text_god_title = "god.title";
inline constexpr const char* text_god_time = "god.time";
inline constexpr const char* text_god_weather = "god.weather";
inline constexpr const char* text_god_cloud = "god.cloud";
inline constexpr const char* text_god_rain = "god.rain";
inline constexpr const char* text_god_fog = "god.fog";
inline constexpr const char* text_god_thunder = "god.thunder";
inline constexpr const char* text_god_wind = "god.wind";
inline constexpr const char* text_god_wind_direction = "god.wind_direction";
inline constexpr const char* text_god_wetness = "god.wetness";
inline constexpr const char* text_god_solids = "god.solids";
inline constexpr const char* text_god_profiler = "god.profiler";
inline constexpr const char* text_god_strike = "god.strike";
inline constexpr const char* text_god_dazed = "god.dazed";
inline constexpr const char* text_god_knocked_out = "god.knocked_out";
inline constexpr const char* text_god_on = "god.on";
inline constexpr const char* text_god_off = "god.off";
inline constexpr const char* text_god_hours = "god.hours";
inline constexpr const char* text_god_speed = "god.speed";
inline constexpr const char* text_god_percent = "god.percent";
inline constexpr const char* text_god_keys = "god.keys";
inline constexpr const char* text_god_online = "god.online";

// Tuning the look live (core/look_tuning.h); its rows' labels are in
// assets/picture/tuning_panel.json.
inline constexpr const char* text_look_title = "look.title";
inline constexpr const char* text_look_keys = "look.keys";
inline constexpr const char* text_look_failed = "look.failed";
inline constexpr const char* text_look_lighting = "look.lighting";
inline constexpr const char* text_look_picture = "look.picture";
inline constexpr const char* text_look_unreadable = "look.unreadable";
inline constexpr const char* text_look_not_json = "look.not_json";
inline constexpr const char* text_look_not_valid = "look.not_valid";
inline constexpr const char* text_look_unwritten = "look.unwritten";

// The place's clock as boards and the watch write it (core/vcr_frame.h), and
// the VCR's on-screen display
inline constexpr const char* text_clock_time = "clock.time";
inline constexpr const char* text_clock_am = "clock.am";
inline constexpr const char* text_clock_pm = "clock.pm";
inline constexpr const char* text_vcr_play = "vcr.play";
inline constexpr const char* text_vcr_pause = "vcr.pause";

// Hole signs at the tees
inline constexpr const char* text_hole_sign_number = "hole_sign.number";
inline constexpr const char* text_hole_sign_par = "hole_sign.par";
inline constexpr const char* text_hole_sign_length = "hole_sign.length";
inline constexpr const char* text_hole_sign_bay = "hole_sign.bay";
inline constexpr const char* text_hole_sign_target = "hole_sign.target";

// The course map (held up with M)
inline constexpr const char* text_course_map_hole_number = "course_map.hole_number";
inline constexpr const char* text_course_map_scale = "course_map.scale";
inline constexpr const char* text_course_map_north = "course_map.north";
inline constexpr const char* text_course_map_room = "course_map.room";

// Skills panel
// The book (core/book.h).
inline constexpr const char* text_book_details = "book.details";
inline constexpr const char* text_book_golfer = "book.golfer";
inline constexpr const char* text_book_total_level = "book.total_level";
inline constexpr const char* text_book_handicap = "book.handicap";
inline constexpr const char* text_book_handicap_none = "book.handicap_none";
inline constexpr const char* text_book_handicap_scores = "book.handicap_scores";
inline constexpr const char* text_book_handicap_needed = "book.handicap_needed";
inline constexpr const char* text_book_handicap_plus = "book.handicap_plus";
inline constexpr const char* text_book_courses_played = "book.courses_played";
inline constexpr const char* text_book_achievements_earned = "book.achievements_earned";
inline constexpr const char* text_book_of = "book.of";
inline constexpr const char* text_book_skill_xp = "book.skill_xp";
inline constexpr const char* text_book_skill_next = "book.skill_next";
inline constexpr const char* text_book_stamp_rounds = "book.stamp_rounds";
inline constexpr const char* text_book_each_course = "book.each_course";
inline constexpr const char* text_book_mark_achievements = "book.mark_achievements";
inline constexpr const char* text_book_statistics = "book.statistics";
inline constexpr const char* text_book_skills = "book.skills";
inline constexpr const char* text_book_passport = "book.passport";
inline constexpr const char* text_book_achievements = "book.achievements";
inline constexpr const char* text_book_history = "book.history";
inline constexpr const char* text_book_hours = "book.hours";
inline constexpr const char* text_book_holes = "book.holes";
inline constexpr const char* text_book_rounds = "book.rounds";
inline constexpr const char* text_book_hole_length = "book.hole_length";
inline constexpr const char* text_book_holes_in_one = "book.holes_in_one";
inline constexpr const char* text_book_albatrosses = "book.albatrosses";
inline constexpr const char* text_book_eagles = "book.eagles";
inline constexpr const char* text_book_birdies = "book.birdies";
inline constexpr const char* text_book_pars = "book.pars";
inline constexpr const char* text_book_bogeys = "book.bogeys";
inline constexpr const char* text_book_double_bogeys = "book.double_bogeys";
inline constexpr const char* text_book_fairways = "book.fairways";
inline constexpr const char* text_book_greens = "book.greens";
inline constexpr const char* text_book_putts = "book.putts";
inline constexpr const char* text_book_longest_drive = "book.longest_drive";
inline constexpr const char* text_book_longest_putt = "book.longest_putt";
inline constexpr const char* text_book_balls_lost = "book.balls_lost";
inline constexpr const char* text_book_walked = "book.walked";
inline constexpr const char* text_book_driven = "book.driven";
inline constexpr const char* text_book_carts_tipped = "book.carts_tipped";
inline constexpr const char* text_book_best_rounds = "book.best_rounds";
inline constexpr const char* text_book_best_round = "book.best_round";
inline constexpr const char* text_book_score = "book.score";
inline constexpr const char* text_book_even = "book.even";
inline constexpr const char* text_book_share = "book.share";
inline constexpr const char* text_book_km = "book.km";
inline constexpr const char* text_book_m = "book.m";
inline constexpr const char* text_book_level = "book.level";
inline constexpr const char* text_book_no_courses = "book.no_courses";
inline constexpr const char* text_book_done = "book.done";
inline constexpr const char* text_book_on_course = "book.on_course";
inline constexpr const char* text_book_thru = "book.thru";
inline constexpr const char* text_book_no_rounds = "book.no_rounds";
inline constexpr const char* text_book_older_rounds = "book.older_rounds";
// A title by a name (game/achievements.h): "title.<achievement id>" is its words.
inline constexpr const char* text_title_before = "title.before";
inline constexpr const char* text_title_after = "title.after";
inline constexpr const char* text_title_joined = "title.joined";
inline constexpr const char* text_menu_settings_title_none = "menu.settings.title_none";

// Scorecard
inline constexpr const char* text_scorecard_title = "scorecard.title";
inline constexpr const char* text_scorecard_results_title = "scorecard.results_title";
inline constexpr const char* text_scorecard_header_hole = "scorecard.header.hole";
inline constexpr const char* text_scorecard_header_par = "scorecard.header.par";
inline constexpr const char* text_scorecard_header_score = "scorecard.header.score";
inline constexpr const char* text_scorecard_header_relative = "scorecard.header.relative";
inline constexpr const char* text_scorecard_out = "scorecard.out";
inline constexpr const char* text_scorecard_in = "scorecard.in";
inline constexpr const char* text_scorecard_total = "scorecard.total";
inline constexpr const char* text_scorecard_results_hint = "scorecard.results_hint";
inline constexpr const char* text_scorecard_results_hint_online = "scorecard.results_hint_online";
inline constexpr const char* text_scorecard_even = "scorecard.even";
inline constexpr const char* text_scorecard_over = "scorecard.over";
inline constexpr const char* text_scorecard_under = "scorecard.under";
inline constexpr const char* text_scorecard_waiting_for_group = "scorecard.waiting_for_group";

// Text styles
inline constexpr const char* style_title = "title";
inline constexpr const char* style_subtitle = "subtitle";
inline constexpr const char* style_body = "body";
inline constexpr const char* style_input = "input";
inline constexpr const char* style_error = "error";
inline constexpr const char* style_link_code = "link_code";
inline constexpr const char* style_tile_label = "tile_label";
inline constexpr const char* style_tile_hint = "tile_hint";
inline constexpr const char* style_tile_label_small = "tile_label_small";
inline constexpr const char* style_tile_hint_small = "tile_hint_small";
inline constexpr const char* style_card_name = "card_name";
inline constexpr const char* style_card_figures = "card_figures";
inline constexpr const char* style_card_detail = "card_detail";
inline constexpr const char* style_heading = "heading";
inline constexpr const char* style_control_key = "control_key";
inline constexpr const char* style_name_tag = "name_tag";
inline constexpr const char* style_name_tag_group = "name_tag_group";
inline constexpr const char* style_hud_scale = "hud_scale";
inline constexpr const char* style_club_in_hand = "club_in_hand";
inline constexpr const char* style_club_carried = "club_carried";
inline constexpr const char* style_effect_seconds = "effect_seconds";
inline constexpr const char* style_god_title = "god_title";
inline constexpr const char* style_god_label = "god_label";
inline constexpr const char* style_god_live = "god_live";
inline constexpr const char* style_god_held = "god_held";
inline constexpr const char* style_god_note = "god_note";
inline constexpr const char* style_xp_drop = "xp_drop";
inline constexpr const char* style_shot_number = "shot_number";
inline constexpr const char* style_shot_number_crit = "shot_number_crit";
inline constexpr const char* style_rangefinder = "rangefinder";
inline constexpr const char* style_rangefinder_unit = "rangefinder_unit";
inline constexpr const char* style_rangefinder_tag = "rangefinder_tag";
inline constexpr const char* style_rangefinder_wind = "rangefinder_wind";
inline constexpr const char* style_rangefinder_height = "rangefinder_height";
inline constexpr const char* style_hole_sign_number = "hole_sign_number";
inline constexpr const char* style_way_sign_number = "way_sign_number";
inline constexpr const char* style_prop_board = "prop_board";
inline constexpr const char* style_hole_sign_detail = "hole_sign_detail";
inline constexpr const char* style_course_map_hole_number = "course_map_hole_number";
inline constexpr const char* style_course_map_scale = "course_map_scale";
inline constexpr const char* style_book_title = "book_title";
inline constexpr const char* style_book_heading = "book_heading";
inline constexpr const char* style_book_line = "book_line";
inline constexpr const char* style_book_value = "book_value";
inline constexpr const char* style_book_badge = "book_badge";
inline constexpr const char* style_book_number = "book_number";
inline constexpr const char* style_book_stamp = "book_stamp";
inline constexpr const char* style_scorecard_title = "scorecard_title";
inline constexpr const char* style_scorecard_subtitle = "scorecard_subtitle";
inline constexpr const char* style_scorecard_header = "scorecard_header";
inline constexpr const char* style_scorecard_row = "scorecard_row";
inline constexpr const char* style_scorecard_row_current = "scorecard_row_current";
inline constexpr const char* style_scorecard_total = "scorecard_total";
inline constexpr const char* style_scorecard_hint = "scorecard_hint";
inline constexpr const char* style_burn_in = "burn_in";
inline constexpr const char* style_vcr_tag = "vcr_tag";
inline constexpr const char* style_tour_title = "tour_title";
inline constexpr const char* style_burn_in_shadow = "burn_in_shadow";
inline constexpr const char* style_debug_fps = "debug_fps";
inline constexpr const char* style_debug_profile = "debug_profile";

inline std::string season_text_key(const std::string& season) {
    return "hub.season." + season;
}
inline std::string skill_text_key(const std::string& skill_id) {
    return "skill." + skill_id;
}

// Online failures arrive as ids: the server's reducer errors
// (game/server_errors.h) and the bridge's own
// (net_failure_* in game/net_types.h). Tests check each has a string.
inline std::string online_error_text_key(const std::string& error_id) {
    return "online.error." + error_id;
}

// What a link code redemption did (link_result_* in game/net_types.h, the
// my_link_status view).
inline std::string online_link_text_key(const std::string& result_id) {
    return "online.link." + result_id;
}

inline constexpr const char* text_hub_book_title = "hub.book_title";
inline constexpr const char* text_hub_bus_title = "hub.bus_title";
inline constexpr const char* text_hub_bus_board_hub = "hub.bus_board_hub";
inline constexpr const char* text_hub_departures_title = "hub.departures_title";
inline constexpr const char* text_hub_departure_row = "hub.departure_row";
inline constexpr const char* text_hub_departure_more = "hub.departure_more";
inline constexpr const char* text_hub_distance_board = "hub.distance_board";
inline constexpr const char* text_hub_no_booking = "hub.no_booking";
inline constexpr const char* text_hub_booking = "hub.booking";
inline constexpr const char* text_hub_completed = "hub.completed";
inline constexpr const char* text_hub_expired = "hub.expired";
inline constexpr const char* text_dap_offer = "hud.dap_offer";
inline constexpr const char* text_hub_pending = "hub.pending";
inline constexpr const char* text_hub_slot_elapsed = "hub.slot_elapsed";
inline constexpr const char* text_hub_slot_full = "hub.slot_full";
inline constexpr const char* text_hub_count = "hub.count";
inline constexpr const char* text_hub_count_unknown = "hub.count_unknown";
inline constexpr const char* text_hub_count_updating = "hub.count_updating";
inline constexpr const char* text_hub_count_old = "hub.count_old";
inline constexpr const char* text_hub_own_slot = "hub.own_slot";
inline constexpr const char* text_hub_list_pending = "hub.list_pending";
inline constexpr const char* text_hub_list_failed = "hub.list_failed";
inline constexpr const char* text_hub_list_timeout = "hub.list_timeout";
inline constexpr const char* text_hub_courses = "hub.courses";
inline constexpr const char* text_hub_cancel = "hub.cancel";
inline constexpr const char* text_hub_return = "hub.return";
inline constexpr const char* text_hub_travel = "hub.travel";
inline constexpr const char* text_hub_leave_group = "hub.leave_group";
inline constexpr const char* text_online_error_booking_required = "online.error.booking_required";
inline constexpr const char* text_online_error_booking_expired = "online.error.booking_expired";
inline constexpr const char* text_online_error_first_tee_required = "online.error.first_tee_required";
inline constexpr const char* text_hub_started = "hub.started";
inline constexpr const char* text_hub_time_tomorrow = "hub.time_tomorrow";
inline constexpr const char* text_hub_book_today = "hub.book_today";
inline constexpr const char* text_hub_book_tomorrow = "hub.book_tomorrow";


inline constexpr const char* text_hub_course_figures = "hub.course_figures";
inline constexpr const char* text_hub_course_wind = "hub.course_wind";
inline constexpr const char* text_hub_course_detail_carry_only = "hub.course_detail_carry_only";
inline constexpr const char* text_hub_course_time = "hub.course_time";
inline constexpr const char* text_hub_slot_there = "hub.slot_there";
inline constexpr const char* text_hub_part_night = "hub.part.night";
inline constexpr const char* text_hub_part_dawn = "hub.part.dawn";
inline constexpr const char* text_hub_part_sunrise = "hub.part.sunrise";
inline constexpr const char* text_hub_part_morning = "hub.part.morning";
inline constexpr const char* text_hub_part_midday = "hub.part.midday";
inline constexpr const char* text_hub_part_afternoon = "hub.part.afternoon";
inline constexpr const char* text_hub_part_sunset = "hub.part.sunset";
inline constexpr const char* text_hub_part_dusk = "hub.part.dusk";

// Relief choices and penalties.
inline constexpr const char* text_prompt_relief = "prompt.relief";
inline constexpr const char* text_relief_replay = "relief.replay";
inline constexpr const char* text_relief_lateral = "relief.lateral";
inline constexpr const char* text_relief_line = "relief.line";
inline constexpr const char* text_relief_bunker = "relief.bunker";
inline constexpr const char* text_relief_controls = "relief.controls";
inline constexpr const char* text_relief_cost = "relief.cost";
inline constexpr const char* text_relief_free = "relief.free";
inline constexpr const char* text_relief_invalid = "relief.invalid";
inline constexpr const char* text_relief_required = "relief.required";
