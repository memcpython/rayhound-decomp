#include "rh/frame_clock.hpp"
namespace rh {
void FrameClock::reset(std::uint16_t hz) {
    *this = FrameClock{};
    seconds_per_tick = static_cast<float>(1.0 / hz);
}
std::uint16_t FrameClock::advance(std::uint32_t timer) {
    ++frame_count;
    tick_delta = variable_tick_mode ? static_cast<std::uint16_t>(timer - previous_timer) : 1;
    previous_timer = timer;
    scaled_tick_delta = static_cast<std::uint16_t>(static_cast<std::uint32_t>(tick_delta) * scale);
    real_ticks += tick_delta;
    scaled_ticks += scaled_tick_delta;
    delta_seconds = static_cast<float>(static_cast<double>(scaled_tick_delta) * seconds_per_tick);
    elapsed_seconds += delta_seconds;
    return scaled_tick_delta;
}
}
