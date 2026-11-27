#pragma once
#include "rh/persistence.hpp"
#include <array>
namespace rh {
// 0040A370 / 0040A410: game background state shares the gameplay RNG.
struct BackgroundMotion {
    std::array<float,2> direction{};
    std::array<Vec2,2> uv{};
    float flash_u=-1, strength=0;
    Vec2 shake{};
    void reset(MsvcRandom&);
    void hit(){strength=1.f;}
    void update(float dt,MsvcRandom&);
    std::uint32_t tint(bool full) const;
};
// 00409490 / 00409E50 / 00409A80: presentation fields updated before entity traversal.
struct HudMotion {
    unsigned markers=0;
    int marker_countdown=0;
    std::uint32_t frames=0;
    unsigned penalty_age=128;
    void hit(){penalty_age=0;}
    void clear_penalty(){penalty_age=128;}
    void update(unsigned remaining,std::uint16_t ticks);
    bool penalty_visible() const{return penalty_age<128 && (penalty_age&4)==0;}
};
}
