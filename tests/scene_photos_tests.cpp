#include "doctest.h"

#include "core/scene_photos.h"
#include "core/startup_options.h"
#include "test_support.h"

#include <string>

namespace {
std::string spec_with(const std::string& view_extra, const std::string& weather_name = "clear") {
    return R"({
      "course": "deep_woods",
      "frames_per_photo": 30,
      "views": [{"name": "pond", "eye": [1, 2], "eye_height_meters": 1.6, "look_at": [10, 20],
                 "look_height_meters": 1, "fov_degrees": 50)" + view_extra + R"(}],
      "dates": [{"name": "summer", "date": "1989-07-05"}],
      "weathers": [{"name": ")" + weather_name + R"(", "kind": "heavy_rain", "wind": 6, "wetness": 1}],
      "hours": [5.25, 18.5]
    })";
}
}

TEST_CASE("a photo spec reads its views, dates, weathers and hours") {
    const auto spec = parse_photo_spec(spec_with(R"(, "cart": {"at": [3, 4], "yaw_degrees": 90},
        "shot": {"from": [0, 0], "toward": [0, 150], "club": "seven_iron"})"));
    REQUIRE(spec);
    CHECK(spec->course == "deep_woods");
    CHECK(spec->frames_per_photo == 30);
    CHECK(near(spec->tracer_width_scale, 1.0f));
    REQUIRE(spec->views.size() == 1);
    const photo_view& view = spec->views.front();
    CHECK(near(view.eye.y, 2.0f));
    REQUIRE(view.cart);
    CHECK(near(view.cart->yaw, 1.5707963f, 0.0001f));
    REQUIRE(view.shot);
    CHECK(view.shot->club == "seven_iron");
    CHECK(spec->weathers.front().kind == weather_kind::heavy_rain);
    CHECK(near(spec->weathers.front().wind_speed, 6.0f));
    CHECK(spec->hours.size() == 2);
    CHECK(photo_file_name(view, spec->dates.front(), spec->weathers.front(), spec->hours[1]) == "pond/summer-clear-1830.bmp");
}

TEST_CASE("a photo spec refuses names unfit for file names and broken stagings") {
    CHECK(!parse_photo_spec(spec_with("", "Clear sky")));
    CHECK(!parse_photo_spec(spec_with("", "../up")));
    CHECK(!parse_photo_spec(spec_with(R"(, "cart": {"at": [3, 4]})")));
    CHECK(!parse_photo_spec(spec_with(R"(, "shot": {"from": [0, 0], "club": "seven_iron"})")));
    CHECK(!parse_photo_spec("{}"));
}

TEST_CASE("photo hours name the minute") {
    CHECK(photo_hour_name(0.0f) == "0000");
    CHECK(photo_hour_name(5.25f) == "0515");
    CHECK(photo_hour_name(23.99f) == "2359");
}

TEST_CASE("a photo run needs its spec and its output, and replaces other review runs") {
    startup_options review = with_review_options(startup_options{}, nullptr, "shot.bmp");
    review.tour_stop = 2;
    CHECK(with_photo_options(review, "spec.json", nullptr).photos_spec.empty());
    const startup_options photos = with_photo_options(review, " spec.json ", "out");
    CHECK(photos.photos_spec == "spec.json");
    CHECK(photos.photos_output == "out");
    CHECK(photos.screenshot_path.empty());
    CHECK(!photos.tour_stop);
}

TEST_CASE("a photo spec's setup dials photograph every combination of their steps") {
    std::string text = spec_with(R"(, "shot": {"from": [0, 0], "toward": [0, 150], "club": "seven_iron"}, "address": true)");
    text.insert(text.rfind('}'), R"(, "setup_dials": [
        {"dial": "face_open_degrees", "steps": [{"name": "closed", "value": -4}, {"name": "open", "value": 4}]},
        {"dial": "backswing", "steps": [{"name": "half", "value": 0.5}, {"name": "full", "value": 1}, {"name": "over", "value": 1.1}]}])");
    const auto spec = parse_photo_spec(text);
    REQUIRE(spec);
    CHECK(spec->views.front().address);
    REQUIRE(spec->setup_dials.size() == 2);
    CHECK(spec->setup_dials[0].dial == photo_dial::face_open);
    CHECK(near(spec->setup_dials[0].steps[0].value, -0.0698132f, 0.0001f));
    const std::vector<photo_setup> setups = photo_setups(spec->setup_dials);
    REQUIRE(setups.size() == 6);
    CHECK((setups[1] == photo_setup{0, 1}));
    CHECK(photo_file_name(spec->views.front(), spec->dates.front(), spec->weathers.front(), 18.5f, spec->setup_dials, setups[5]) ==
          "pond/summer-clear-1830-open-over.bmp");
    CHECK(photo_setups({}).size() == 1);
}

TEST_CASE("a photo spec refuses setup dials out of the club's range and address views without a shot") {
    std::string text = spec_with("");
    text.insert(text.rfind('}'), R"(, "setup_dials": [{"dial": "ball_position", "steps": [{"name": "far", "value": 2}]}])");
    CHECK(!parse_photo_spec(text));
    CHECK(!parse_photo_spec(spec_with(R"(, "address": true)")));
}
