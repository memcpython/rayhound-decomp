#pragma once
#include "rh/player.hpp"
#include <array>
#include <cstdint>

namespace rh {
// Values recovered from 00405DC0 / 00406110 / 00405780 / 00405870.
namespace combat_flag {
inline constexpr std::uint32_t active=2,variant=0x100,attract=0x200,accelerate=0x400;
}
struct CombatFrame { float dt=1.f/60,arena_radius=600; Vec2 camera_offset{320,240}; };
struct CoreSpawn { unsigned requested=0,created=0; std::uint32_t callback_arg=0; };
struct TrailVertex { Vec2 position; float u,v; std::uint32_t color; };
struct TrailStrip { std::array<TrailVertex,60> vertices{}; unsigned count=0; };
struct EnemySprite { unsigned index; std::uint32_t color; float scale; Affine2 transform; };
struct CoreIndicator { Vec2 position; float angle,scale; std::uint32_t color; };
enum class CombatSound { enemy_fire=220,core_spawn=264,enemy_launch=308,enemy_defeat=0,enemy_defeat_alt=44 };
struct CombatServices {
    virtual ~CombatServices()=default;
    virtual CombatFrame combat_frame() const=0;
    // Must return an original-style 15-bit rand() value. State/seed shared by caller.
    virtual unsigned random15()=0;
    virtual void combat_sound(CombatSound)=0;
    virtual void trail(const TrailStrip&)=0;
    virtual void enemy_sprite(const EnemySprite&)=0;
    virtual void core_indicator(const CoreIndicator&)=0;
    // Original core callback +204, scoring callback and missing collision routine 004035F0.
    virtual void core_empty(Entity&,std::uint32_t)=0;
    virtual void enemy_defeated(Entity&,const Entity& source)=0;
    virtual void projectile_collision(EntityManager&,Entity&,Entity* player)=0;
};
Vec2 heading(float angle,float speed); // positive y down, zero angle up
float turn_toward(float current,float target,float step); // 00402C40
float aim_angle(const Entity&,Vec2 target,const Entity* matrix_parent=nullptr); // 00402BF0
class ProjectileController {
public:
    static int initialize(Entity&); // 00405DC0
    static void kill(EntityManager&,Entity&); // 00405E20
    static void update(EntityManager&,Entity&,const Entity*,CombatFrame); // 00406110
    static TrailStrip build_trail(const Entity&,Vec2 camera_offset); // 00405E40
};
class EnemyController {
public:
    explicit EnemyController(CombatServices& s):services_(s){}
    int initialize_core(EntityManager&,Entity&,CoreSpawn*); // 00404B50
    static int initialize_object(Entity&); // 004051F0
    static void arrange(Entity&,bool snap); // 00404810
    static void fire_command(Entity&); // 00404940
    void update_core(EntityManager&,Entity&,const Entity*,CombatFrame); // 00404F40 / 00404D40
    void update_object(EntityManager&,Entity&,const Entity*,CombatFrame); // 00405870
    void finish_object(EntityManager&,Entity&); // 00405640 -> 004052B0
    bool attach(EntityManager&,Entity& core,Entity& child); // 00404C50
    void launch(EntityManager&,Entity&,float angle,float speed); // 00405780; call outside update traversal
    void defeat(EntityManager&,Entity&,const Entity& source); // 00405590 scoring delegated
    static void kill(EntityManager&,Entity&); // provisional general kill; original vtable body not available
    static void detach_count(Entity&); // original count maintenance
    void draw_object(const Entity&); // 00404490 / 00405430
    void draw_core(const Entity&); // 00404980 semantic descriptor
private:
    void update_formation(EntityManager&,Entity&,const Entity*,float);
    void fire(EntityManager&,Entity&); // 00405350
    static void move_bounce(Entity&,float dt,float arena_radius); // 00405660
    CombatServices& services_;
};
// Decorator under PlayerHooks: PlayerHooks(player_services, combat_hooks).
// Effects and other unreconstructed behavior remain delegated. Services must outlive manager.
class CombatHooks final : public EntityHooks {
public:
    CombatHooks(CombatServices& s,EntityHooks& rest):enemies(s),services_(s),rest_(rest){}
    EnemyController enemies;
    int initialize(EntityManager&,Entity&,std::uintptr_t) override;
    void update(EntityManager&,Entity&,const Entity*) override;
    void draw(EntityManager&,Entity&) override;
    void finish(EntityManager&,Entity&) override;
    void destroy(EntityManager&,Entity&) override;
    void kill(EntityManager&,Entity&) override;
    void collision_pass(EntityManager&,Entity*) override;
private:
    CombatServices& services_;EntityHooks& rest_;
};
}
