#pragma once

// Looking back from a cart seat, as shown: past cart.look_back_degrees from
// straight ahead the shoulders turn that way and the arm on that side goes
// to the top of the seat back, on that side of the body as turned round
// (turning right, the right hand at the cart's left). Changing shoulders lets go first: the hand
// lifts clear, the torso unwinds, then the other arm reaches and plants.
// Near directly behind the shoulder looked over stays until the view is
// cart.look_cross_degrees past it, so small looks never swap the arms. The
// head follows the view throughout. Presentation only; pure.

struct seat_look_tuning {
    float back_degrees = 0.0f;     // from straight ahead, where looking back starts
    float forward_degrees = 0.0f;  // and where, coming forward again, it ends
    float cross_degrees = 0.0f;    // past directly behind, where the other shoulder takes over
    float twist_degrees = 0.0f;    // the torso's turn on the seat, the pelvis staying put
    float turn_seconds = 0.0f;     // turning and lifting the hand clear of the seat back
    float plant_seconds = 0.0f;    // lowering it onto the top
};

struct seat_look {
    int side = 0;  // 1 over the left shoulder, -1 over the right, 0 facing forward
    // 0 sat forward, 0.5 turned with the hand lifted clear, 1 the hand planted.
    float progress = 0.0f;
};

// The pose at `look`: how far the torso has turned (radians, left positive),
// how far the arm on `side` has gone from its driving pose to clear above
// the seat back, and how far down onto it from there.
struct seat_look_pose {
    int side = 0;
    float twist = 0.0f;
    float lift = 0.0f;
    float plant = 0.0f;
};

// The side `head_yaw` (radians from straight ahead, left positive) asks for
// while looking as `look` does.
int wanted_seat_look_side(const seat_look& look, float head_yaw, const seat_look_tuning& tuning);
seat_look step_seat_look(const seat_look& look, float head_yaw, float dt, const seat_look_tuning& tuning);
seat_look_pose seat_look_pose_at(const seat_look& look, const seat_look_tuning& tuning);
