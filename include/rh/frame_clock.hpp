#pragma once
#include <cstdint>
namespace rh {
// Reconstructed counters only: OS timer creation, waiting and event callbacks are separate.
struct FrameClock {
    std::uint16_t frame_count = 0, tick_delta = 0, scaled_tick_delta = 0, scale = 1;
    std::uint32_t previous_timer = 0, real_ticks = 0, scaled_ticks = 0;
    float seconds_per_tick = 1.0f / 60.0f, delta_seconds = 0, elapsed_seconds = 0;
    bool variable_tick_mode = false;
    void reset(std::uint16_t hz); // counter portion of 0040FCA0
    std::uint16_t advance(std::uint32_t timer); // counter portion of 0040FA30
};
}
