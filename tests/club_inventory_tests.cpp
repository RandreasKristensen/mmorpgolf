#include "doctest.h"

#include "game/club_inventory.h"
#include "game/address_play.h"
#include "game/carried_clubs.h"
#include "game/golf_bag.h"
#include "game/interactables.h"
#include "game/left_club_play.h"
#include "test_support.h"

TEST_CASE("bag choices replace occupied slots and add only into an explicitly marked free slot") {
    const club_inventory one{{"iron"}, 0};
    const auto swap = choose_bag_club(one, "wedge", 0, 2);
    REQUIRE(swap);
    CHECK((swap->clubs.carried == std::vector<std::string>{"wedge"}));
    CHECK(swap->returned == "iron");
    const auto third_slot = choose_bag_club(one, "wedge", 2, 3);
    REQUIRE(third_slot);
    CHECK(third_slot->clubs.carried.size() == 2U);
    CHECK(third_slot->returned.empty());
    CHECK(!choose_bag_club(one, "wedge", 1, 1));
    const auto two = choose_bag_club(one, "wedge", 1, 2);
    REQUIRE(two);
    CHECK((two->clubs.carried == std::vector<std::string>{"iron", "wedge"}));
    CHECK(held_club_id(two->clubs) == "wedge");
    CHECK(two->returned.empty());
    const auto replaced = choose_bag_club(two->clubs, "putter", 0, 2);
    REQUIRE(replaced);
    CHECK((replaced->clubs.carried == std::vector<std::string>{"putter", "wedge"}));
    CHECK(held_club_id(replaced->clubs) == "putter");
    CHECK(replaced->returned == "iron");
    CHECK(!choose_bag_club(two->clubs, "putter", 2, 2));
}

TEST_CASE("returning a carried club can leave empty hands and never duplicates it") {
    const club_inventory three{{"driver", "iron", "putter"}, 2};
    const auto returned = choose_bag_club(three, "iron", 0, 3);
    REQUIRE(returned);
    CHECK((returned->clubs.carried == std::vector<std::string>{"driver", "putter"}));
    CHECK(held_club_id(returned->clubs) == "putter");
    CHECK(returned->taken.empty());
    const auto empty = choose_bag_club({{"putter"}, 0}, "putter", 0, 1);
    REQUIRE(empty);
    CHECK(empty->clubs.carried.empty());
    CHECK(held_club_id(empty->clubs).empty());
    CHECK(same_inventory(cycle_carried_club(empty->clubs, 1), empty->clubs));
}

TEST_CASE("walking club selection wraps only through carried clubs") {
    const club_inventory clubs{{"driver", "iron", "putter"}, 0};
    CHECK(held_club_id(cycle_carried_club(clubs, -1)) == "putter");
    CHECK(held_club_id(cycle_carried_club(clubs, 4)) == "iron");
    CHECK(held_club_id(cycle_carried_club(clubs, -4)) == "putter");
}

TEST_CASE("offline, stepping up lays the spare clubs in front of me beyond the ball, across the line; they stay out of my bag until F picks them up") {
    game_state state = started_hole();
    state.tuning.player.club_carry.second_total_level = 0;
    state.tuning.player.club_carry.third_total_level = 0;
    REQUIRE(my_club_capacity(state) == 3);
    const std::string held = state.clubs[0].id;
    const std::string spare = state.clubs[1].id;
    const std::string other = state.clubs[2].id;
    apply_carried_clubs(state, club_inventory{{held, spare, other}, 0});
    step_up_to_ball(state); finish_approach(state);
    REQUIRE(state.mode == game_mode::addressing);
    CHECK((state.carried_clubs == std::vector<std::string>{held}));
    CHECK(club_in_hand(state)->id == held);
    REQUIRE(state.save.clubs.left.size() == 2U);
    CHECK(state.save_requested);
    REQUIRE(state.ball.has_value());
    const glm::vec3 facing = yaw_direction(state.player.yaw);
    const float to_ball = glm::dot(state.ball->position - state.player.position, facing);
    for (const left_club& club : state.save.clubs.left) {
        CHECK(club.place_id == state.place.id);
        // In plain sight beyond the ball, still within reach of where I stand.
        CHECK(glm::dot(club.position - state.player.position, facing) > to_ball + 0.2f);
        CHECK(horizontal_distance(club.position, state.player.position) <= state.tuning.player.club_carry.pickup_reach);
        // Pointing away from me, across the line of play, not along it.
        CHECK(std::abs(wrap_angle(club.yaw - state.player.yaw)) < 0.01f);
    }
    CHECK(clubs_lying_here(state).size() == 2U);
    CHECK(my_club_left_down(state, spare));

    // Away at my bag, the laid clubs are not in it.
    game_input step_back;
    step_back.cancel = true;
    update_game(state, step_back, 0.016f);
    REQUIRE(state.mode == game_mode::walking);
    const glm::vec3 laid_at = state.save.clubs.left.front().position;
    state.player.position = bag_position(state);
    CHECK(!take_bag_club(state, spare, 0));

    // Back beside them, F picks both up.
    state.player.position = laid_at;
    const std::optional<interactable> near = nearest_interactable(state);
    REQUIRE(near.has_value());
    CHECK(near->kind == interactable_kind::left_clubs);
    update_game(state, interact_input(), 0.016f);
    CHECK(state.carried_clubs.size() == 3U);
    CHECK(state.save.clubs.left.empty());
    CHECK(clubs_lying_here(state).empty());
    CHECK(club_in_hand(state)->id == held);
}
