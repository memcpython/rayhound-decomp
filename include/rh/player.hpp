#pragma once
#include "rh/entities.hpp"
#include <array>
#include <cstdint>
#include <optional>
#include <vector>

namespace rh {
// 004070A0: native polling and cursor warping stay in the platform adapter.
// A nonzero Win32 SHORT means pressed, including the low transition bit.
struct MouseSample {
    std::int16_t left=0,right=0,middle=0;
    bool swapped=false;
    Vec2 screen_position{},client_position{};
};
struct ViewportMapping { Vec2 offset{},scale{1,1}; };
struct MouseFrame {
    std::uint32_t held=0,pressed=0,released=0,repeat=0;
    Vec2 absolute{},relative{};
    std::optional<Vec2> recenter;
};
class MouseInput {
public:
    void reset(); // 00407040, hardware polling flush is adapter responsibility
    void capture(Vec2 screen_center); // 00407280, state only
    void release(); // 00407220, state only
    bool captured() const { return captured_; }
    MouseFrame poll(const MouseSample&,std::uint16_t ticks,ViewportMapping={});
private:
    bool captured_=false;
    Vec2 center_{};
    std::uint32_t held_=0;
    std::uint8_t hold_ticks_=0,repeat_ticks_=0;
};
Vec2 logical_cursor(Vec2 client,ViewportMapping); // 0040ECA0: truncates coordinates
// 004089A0: game input/replay multiplexing, six bytes per recorded sample.
// File headers, version validation, timestamps and disk operations remain later work.
struct GameInput { unsigned mode=0;std::uint32_t held=0,pressed=0;Vec2 delta{}; };
using ReplaySample=std::array<std::uint8_t,6>;
ReplaySample encode_replay_sample(GameInput);
GameInput decode_replay_sample(ReplaySample,unsigned mode=2);
class GameInputRouter {
public:
    void live();
    void record(std::size_t capacity);
    void playback(std::vector<ReplaySample>);
    void disable();
    GameInput poll(const MouseFrame&);
    unsigned mode() const { return mode_; }
    std::size_t consumed() const { return cursor_; }
    const std::vector<ReplaySample>& samples() const { return samples_; }
private:
    unsigned mode_=0;std::size_t cursor_=0,capacity_=0;
    std::vector<ReplaySample> samples_;
};
struct Camera {
    Vec2 offset{};
    void center_on(Vec2 world,float factor); // 004011B0
    void follow(Vec2 world,float radius); // 004038F0
};
namespace player_flag {
inline constexpr std::uint32_t active=2,gesture=0x100,boost=0x200,capture=0x400,
    invulnerable=0x800,hidden=0x1000,enabled=0x2000;
}
struct PlayerSpawn { Vec2 position{},velocity{}; };
struct PlayerState {
    Vec2 velocity{}; // +156,160
    float invulnerability=0,boost_speed=0,boost_cooldown=0; // +164,168,172
    std::uint16_t boost_chain=0,unknown178=0;
    float flash=0,unknown184=0;
    std::uint16_t boost_serial=0,capture_serial=0;
    float capture_cooldown=0;
    Entity* boost_parent=nullptr; // original +184; parent identity locked for this boost
};
struct PlayerFrame {
    GameInput input{};
    float dt=1.0f/60,arena_radius=600,gesture_threshold=70;
    int remaining_time=1; // original signed game timer at game +48
};
struct PlayerSprite { unsigned index; std::uint32_t color; float scale; Affine2 transform; };
// Original sound object offsets are exposed as cue identifiers; asset resolution is delegated.
enum class PlayerSound { hit=88, reflect=132, capture=176 };
struct PlayerServices {
    virtual ~PlayerServices()=default;
    virtual PlayerFrame frame() const=0;
    virtual void on_hit(Entity&)=0; // original callback +196, callback argument +200
    virtual void sound(PlayerSound)=0;
    virtual void sprite(const PlayerSprite&)=0; // draw packet construction/submit not yet ported
    // Missing 00403AF0 body: caller supplies provisional collision callback, not fabricated behavior.
    virtual bool boost_enemy_contact(Entity&,const HitEntry&)=0;
};
class PlayerController {
public:
    PlayerState state{};
    Camera camera{};
    int initialize(Entity&,const PlayerSpawn* =nullptr); // 00403CE0
    PlayerSpawn snapshot(const Entity&) const; // 00403810
    void enable(Entity&); // 00403840
    void disable(EntityManager&,Entity&); // 00403F00
    bool clamp_to_arena(Entity&,float radius,float margin=16); // 00403C60
    void update(EntityManager&,Entity&,const Entity*,const PlayerFrame&,PlayerServices&); // 00404050
    void kill(EntityManager&,Entity&,int remaining_time,PlayerServices&); // 00403E00
    void start_capture(EntityManager&,Entity&,PlayerServices&); // 00403F70
    void release_capture(EntityManager&,Entity&,bool cancel); // 00403D60
    void projectile_contact(EntityManager&,Entity&,Entity&,int remaining_time,PlayerServices&,EntityHooks&); // 00403850
    void collision_pass(EntityManager&,Entity&,PlayerServices&); // 00403DD0, callback unresolved
    void draw(const Entity&,std::uint32_t tick,PlayerServices&) const; // 00403B30 semantic draw descriptors
};
// 00403300 / 00403590: first eligible enemy inside a strict angular cone.
float normalize_angle(float); // 00402B20
float first_target_angle(EntityManager&,Vec2 origin,float direction,float cone,std::uint32_t token);
// Decorator implements actual player callbacks; forwards non-player behavior.
// Non-player hooks still own enemy/projectile/effect gameplay, and must use the
// documented interaction fields when they are reconstructed. All hooks nonthrowing.
class PlayerHooks final : public EntityHooks {
public:
    PlayerHooks(PlayerServices& s,EntityHooks& rest):services_(s),rest_(rest){}
    PlayerController player;
    int initialize(EntityManager&,Entity&,std::uintptr_t) override;
    void update(EntityManager&,Entity&,const Entity*) override;
    void draw(EntityManager&,Entity&) override;
    void finish(EntityManager&,Entity&) override;
    void destroy(EntityManager&,Entity&) override;
    void kill(EntityManager&,Entity&) override;
    void collision_pass(EntityManager&,Entity*) override;
private:
    PlayerServices& services_;EntityHooks& rest_;
};
}
