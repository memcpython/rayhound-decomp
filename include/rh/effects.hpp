#pragma once
#include "rh/combat.hpp"
#include <array>
#include <string_view>
namespace rh {
struct ScorePopup { std::int32_t base=0,multiplier=1; };
// Semantic draw packets: not D3D9 command buffers. Geometry retains observed vertex order.
struct EffectVertex { Vec2 position; float z=0.5f,u=0,v=0; };
struct EffectDraw {
    std::uint16_t id=0; unsigned pass=0,count=0;
    std::uint32_t color=0;
    std::array<EffectVertex,13> vertices{};
    Vec2 text_position{}; std::string_view text{};
};
struct EffectServices {
    virtual ~EffectServices()=default;
    virtual CombatFrame effect_frame() const=0;
    virtual unsigned effect_random15()=0; // same RNG stream as CombatServices
    virtual float pulse_texture_scale() const=0; // original texture field +76, times 120
    virtual void effect_draw(const EffectDraw&)=0; // consume synchronously; text view not owned
};
std::uint32_t pack_effect_rgba(const std::array<float,4>&); // 00406410
class EffectController {
public:
    static int initialize(Entity&,const ScorePopup*,EffectServices&);
    static void update(EntityManager&,Entity&,const Entity*,EffectServices&);
    static EffectDraw describe(const Entity&,Vec2 camera,float pulse_texture_scale);
};
class EffectHooks final: public EntityHooks {
public:
    EffectHooks(EffectServices& s,EntityHooks& rest):s_(s),rest_(rest){}
    int initialize(EntityManager&,Entity&,std::uintptr_t) override;
    void update(EntityManager&,Entity&,const Entity*) override;
    void draw(EntityManager&,Entity&) override;
    void finish(EntityManager&,Entity&) override;
    void destroy(EntityManager&,Entity&) override;
    void kill(EntityManager&,Entity&) override;
    void collision_pass(EntityManager&,Entity*) override;
private: EffectServices& s_; EntityHooks& rest_;
};
}
