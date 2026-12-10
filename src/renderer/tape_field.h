#pragma once

// Advance at signal rate, capped to one field per presented frame so low
// frame rates cannot alias the alternating lines into a stationary pattern.
#include <algorithm>
#include <cmath>
struct tape_field {
    float previous_seconds = 0.0f;
    float remaining = 0.0f;
    int parity = 0;
    int advance(float seconds, float rate) {
        remaining += std::max(0.0f, seconds - previous_seconds) * rate;
        previous_seconds = seconds;
        if (remaining >= 0.999f) {
            parity ^= 1;
            remaining -= std::floor(remaining + 0.001f);
            remaining = std::max(0.0f, remaining);
        }
        return parity;
    }
};
