#pragma once
#include "rh/collision.hpp"
#include "rh/persistence.hpp"
#include "rh/scene.hpp"
#include <string_view>
namespace rh {
// 0044C25C table and title dispatch 00407930; slot 5 is the null/exit state.
enum class GameSlot:unsigned {title=0,demo=1,replay=2,options=3,game=4,exit=5};
inline constexpr std::array<std::string_view,4> title_labels{{"START","REPLAY","OPTION","EXIT"}};
inline constexpr std::array<std::string_view,2> pause_labels{{"CONTINUE","EXIT"}};
inline constexpr std::string_view name_characters="ABCDEFGHIJKLMNOPQRSTUVWXYZ@%&+-/!?.0123456789_";
class TitleMenu {
public:
    void configure(std::uint16_t furthest_stage,unsigned selected=0); // 004076E0
    std::optional<GameSlot> choose(unsigned button); // 00407930
    unsigned start_stage()const{return selected_?selected_:1;}
    unsigned selected()const{return selected_;}
    unsigned maximum()const{return max_;}
    std::optional<GameSlot> idle(float dt,bool interaction); // 16-second demo timeout
private:unsigned selected_=0,max_=0;float idle_=0;
};
struct StagePlan {
    unsigned stage=1,total=10,slots=2;
    static StagePlan for_stage(unsigned); // 004084C0
    unsigned formation_size(unsigned remaining)const; // 00408310
};
int stage_bonus(unsigned enemies,int initial_ticks,int current_ticks); // 0040A260
// 004084C0 / 00408450 / 00408310. Slot identities use native pool generations
// to avoid dangling references when a core expires and its memory is reused.
class WaveController {
public:
    void begin(EntityManager&,unsigned stage,MsvcRandom&,float arena=600);
    void update(EntityManager&,float dt,MsvcRandom&);
    bool complete(const EntityManager& m)const{return remaining_==0&&m.pool_count(2)==0;}
    unsigned remaining()const{return remaining_;}
    StagePlan plan()const{return plan_;}
private:
    struct Slot {Entity* core=nullptr;std::uint32_t generation=0;float angle=0;};
    void spawn(EntityManager&,unsigned,MsvcRandom&);
    StagePlan plan_{};unsigned remaining_=0;float elapsed_=0,arena_=600;std::array<Slot,6> slots_{};
};
enum class SessionPhase {idle,ready,active,clear,game_over,name_entry,finished};
struct SessionStatus {
    SessionPhase phase=SessionPhase::idle;
    unsigned stage=1,start_stage=1,total_enemies=0,remaining_enemies=0,defeated=0,hits=0;
    int remaining_ticks=7200,pending_ticks=0,stage_start_ticks=7200,bonus=0;
    std::uint32_t elapsed_ticks=0,points=0;
    bool paused=false,replay=false;
    std::string_view message{};
    float message_height=0,message_scroll=0; // HUD presentation state
    HudMotion hud_motion{};
};
// Optional rendering/audio sink; null is explicitly a headless simulation, not an SDL backend.
struct SessionOutput {
    virtual ~SessionOutput()=default;
    virtual void player_sprite(const PlayerSprite&){}
    virtual void enemy_sprite(const EnemySprite&){}
    virtual void trail(const TrailStrip&){}
    virtual void core_indicator(const CoreIndicator&){}
    virtual void effect(const EffectDraw&){}
    virtual void sound(PlayerSound){}
    virtual void sound(CombatSound){}
    virtual void hud(const SessionStatus&){}
};
// Semantic coordinator for game process 0040B1C0, with actual entity callbacks.
// A single shared MSVC RNG is used for wave, enemy and effect generation.
class GameSession final:private PlayerServices,private CombatServices,private EffectServices,private EntityHooks {
public:
    explicit GameSession(SessionOutput* output=nullptr);
    bool start_live(unsigned stage,const Options&,std::uint32_t seed=1);
    bool start_replay(const ReplayFile&);
    void step(const MouseFrame& input={},float dt=1.f/60,std::uint16_t ticks=1);
    void draw();
    void pause(bool p){status_.paused=p;}
    void apply_live_options(Options); // 0040BB00: changed gesture threshold or disabled replay invalidates current recording
    bool recording_active()const{return recording_.has_value()&&router_.mode()==1;}
    void finish(); // exit, without fabricating game over or recording an unfinished stage
    bool submit_name(std::string_view); // 00409B10 semantic name submission
    const SessionStatus& status()const{return status_;}
    const SaveData& save_data()const{return save_;}
    SaveData& save_data(){return save_;}
    const std::vector<ReplayFile>& completed_replays()const{return completed_;}
    EntityManager& entities(){return manager_;}
    const EntityManager& entities()const{return manager_;}
    const PlayerController& player_controller()const{return player_.player;}
    const WaveController& wave()const{return wave_;}
    std::size_t replay_samples_consumed()const{return router_.consumed();}
    std::uint32_t random_state()const{return rng_.state();}
    const BackgroundMotion& background()const{return background_;}
private:
    bool start(unsigned,const Options&,std::uint32_t,const ReplayFile*);
    void begin_stage();void complete_stage_recording();void stop_combat();void sync_stats();void enter_over();
    void update_overlay(float);void adjust_time();void end_run();
    PlayerFrame frame()const override{return frame_;}
    void on_hit(Entity&)override;
    void sound(PlayerSound v)override{if(output_)output_->sound(v);}
    void sprite(const PlayerSprite& v)override{if(output_)output_->player_sprite(v);}
    bool boost_enemy_contact(Entity&,const HitEntry&)override{return true;} // unused with verified CollisionHooks
    CombatFrame combat_frame()const override{return {frame_.dt,frame_.arena_radius,player_.player.camera.offset};}
    unsigned random15()override{return rng_.next();}
    void combat_sound(CombatSound v)override{if(output_)output_->sound(v);}
    void trail(const TrailStrip& v)override{if(output_)output_->trail(v);}
    void enemy_sprite(const EnemySprite& v)override{if(output_)output_->enemy_sprite(v);}
    void core_indicator(const CoreIndicator& v)override{if(output_)output_->core_indicator(v);}
    void core_empty(Entity&,std::uint32_t)override{} // wave polls slot generation instead of using original raw callback pointer
    void enemy_defeated(Entity&,const Entity&)override{} // ledger owns score/count
    void projectile_collision(EntityManager&,Entity&,Entity*)override{} // unused with CollisionHooks
    CombatFrame effect_frame()const override{return combat_frame();}
    unsigned effect_random15()override{return rng_.next();}
    float pulse_texture_scale()const override{return 1.f/128;} // original char00.png width verified from supplied asset
    void effect_draw(const EffectDraw& v)override{if(output_)output_->effect(v);}
    int initialize(EntityManager&,Entity&,std::uintptr_t)override{return 0;}
    void update(EntityManager&,Entity& e,const Entity* p)override{e.refresh_transform(p);}
    void draw(EntityManager&,Entity&)override{}
    void finish(EntityManager&,Entity&)override{}
    void destroy(EntityManager&,Entity&)override{}
    void kill(EntityManager& m,Entity& e)override{m.expire(e);}
    void collision_pass(EntityManager&,Entity*)override{}
    SessionOutput* output_;SaveData save_;Options options_;SessionStatus status_{};MsvcRandom rng_;PlayerFrame frame_{};BackgroundMotion background_{};
    GameInputRouter router_;WaveController wave_;std::optional<ReplayFile> incoming_;std::optional<ReplayHeader> recording_;
    std::vector<ReplayFile> completed_;unsigned defeated_baseline_=0;std::uint32_t clock_=0;
    float overlay_time_=0,overlay_height_=0,overlay_scroll_=0;unsigned overlay_phase_=0;bool registered_=false;
    EffectHooks effects_;CombatHooks combat_;PlayerHooks player_;CollisionHooks collision_;EntityManager manager_;
};
}
