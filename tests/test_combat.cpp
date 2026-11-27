#include "rh/combat.hpp"
#include "rh/entity_layout32.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
using namespace rh;
#define CHECK(x) do { if(!(x))throw std::runtime_error(std::string("check failed: ")+#x+" line "+std::to_string(__LINE__)); } while(false)
constexpr float pi=3.14159265358979323846f;
bool near(float a,float b,float e=0.002f){return std::abs(a-b)<e;}
struct Other : EntityHooks {
    unsigned effects=0,collisions=0;
    int initialize(EntityManager&,Entity& e,std::uintptr_t)override{if(e.id>=0x4000)++effects;return 0;}
    void update(EntityManager&,Entity& e,const Entity* p)override{if(e.id)e.refresh_transform(p);}
    void draw(EntityManager&,Entity&)override{}
    void finish(EntityManager&,Entity&)override{}
    void destroy(EntityManager&,Entity&)override{}
    void kill(EntityManager&,Entity& e)override{e.flags|=2;}
    void collision_pass(EntityManager&,Entity*)override{++collisions;}
};
struct Services : CombatServices, PlayerServices {
    PlayerFrame next{};Vec2 camera{320,240};unsigned rng=1,empties=0,defeats=0,collision_count=0,player_hits=0;
    std::uint32_t last_arg=0;
    std::vector<CombatSound> sounds;
    std::vector<TrailStrip> trails;
    std::vector<EnemySprite> sprites;
    std::vector<CoreIndicator> indicators;
    CombatFrame combat_frame()const override{return {next.dt,next.arena_radius,camera};}
    unsigned random15()override{rng=rng*214013u+2531011u;return (rng>>16)&0x7FFFu;}
    void combat_sound(CombatSound s)override{sounds.push_back(s);}
    void trail(const TrailStrip& t)override{trails.push_back(t);}
    void enemy_sprite(const EnemySprite& s)override{sprites.push_back(s);}
    void core_indicator(const CoreIndicator& i)override{indicators.push_back(i);}
    void core_empty(Entity&,std::uint32_t a)override{++empties;last_arg=a;}
    void enemy_defeated(Entity&,const Entity&)override{++defeats;}
    void projectile_collision(EntityManager&,Entity&,Entity*)override{++collision_count;}
    PlayerFrame frame()const override{return next;}
    void on_hit(Entity&)override{++player_hits;}
    void sound(PlayerSound)override{}
    void sprite(const PlayerSprite&)override{}
    bool boost_enemy_contact(Entity&,const HitEntry&)override{return true;}
};
struct World {
    Other other;Services s;CombatHooks combat{s,other};PlayerHooks player{s,combat};EntityManager m{player};Entity* p=nullptr;
    World(){CHECK(m.initialize()==0);}
    Entity& spawn(unsigned id,Vec2 pos={},float angle=0,Entity* parent=nullptr,std::uintptr_t arg=0){auto* e=m.spawn(static_cast<std::uint16_t>(id),pos,angle,parent,arg);CHECK(e);e->refresh_transform(parent);return *e;}
    Entity& add_player(Vec2 pos={}){p=&spawn(0x1000,pos);CHECK(m.set_player(p));player.player.enable(*p);m.finish_frame();return *p;}
    Entity& core(unsigned n,Vec2 pos={},std::uint32_t callback=0){CoreSpawn args{n,0,callback};auto& c=spawn(0x2000,pos,0,nullptr,reinterpret_cast<std::uintptr_t>(&args));CHECK(args.created==c.enemy_core.children);return c;}
    void step(float dt=1.f/60){s.next.dt=dt;for(auto& h:m.hits)h.reset();m.update();m.finish_frame();}
};
void test_shot_motion(){World w;auto& e=w.spawn(0x3000,{10,20},pi/2);CHECK(e.chara_flags&2);CHECK(near(e.motion_speed,450)&&near(e.motion_velocity.x,450)&&near(e.motion_velocity.y,0));CHECK(e.projectile.head==29&&e.projectile.count==0&&e.projectile.alpha==255);w.m.finish_frame();w.step(0.1f);CHECK(near(e.local_position.x,55)&&near(e.local_position.y,20));CHECK(e.projectile.head==28&&e.projectile.count==1);CHECK(near(e.projectile.trail[28].left.y,12)&&near(e.projectile.trail[28].right.y,28));}
void test_capture_release(){World w;auto& p=w.add_player();auto& shot=w.spawn(0x3000,{0,100},pi);w.m.finish_frame();w.s.next.input={0,1,1,{}};w.step(0.1f);CHECK((shot.chara_flags&0x300)==0x300&&shot.interaction_token==0x20000001);CHECK(near(shot.motion_velocity.y,100)&&near(shot.local_position.y,110));w.s.next.input={0,0,0,{}};w.step(0.1f);CHECK((shot.chara_flags&0x400)&&!(shot.chara_flags&0x200)&&shot.interaction_token==0x30000001);CHECK(near(shot.motion_speed,450));w.step(0.1f);CHECK(near(shot.motion_speed,700)&&!(shot.chara_flags&0x400));CHECK(p.chara_flags&2);}
void test_attract_cap(){World w;w.add_player();auto& shot=w.spawn(0x3000,{0,400},0);shot.chara_flags|=0x300;w.m.finish_frame();w.step(0.1f);CHECK(near(shot.motion_speed,700)&&near(shot.local_position.y,330)&&near(shot.motion_velocity.y,-700));}
void test_trail_and_fade(){World w;auto& e=w.spawn(0x3000,{0,0});w.m.finish_frame();for(int i=0;i<35;++i)w.step(0.01f);CHECK(e.projectile.count==30&&e.projectile.head==24);auto t=ProjectileController::build_trail(e,{320,240});CHECK(t.count==60&&near(t.vertices[0].position.x,312)&&near(t.vertices[1].position.x,328));CHECK(t.vertices[0].u==0.5f&&t.vertices[1].u==1&&t.vertices[0].v==0&&t.vertices[2].v==0.5f&&t.vertices[58].v==1);CHECK(t.vertices[0].color==0xffffffffu&&t.vertices[2].color==0xf7ffffffu);e.chara_flags|=0x100;t=ProjectileController::build_trail(e,{});CHECK(t.vertices[0].u==0&&t.vertices[1].u==0.5f);w.combat.kill(w.m,e);CHECK(e.active()&&!(e.chara_flags&2)&&!(e.flags&2));auto last=e.local_position;for(int i=0;i<31;++i)w.step();CHECK(e.active()&&e.projectile.alpha==7&&near(e.local_position.y,last.y));w.step();CHECK(w.m.pool_count(3)==0);}
void test_boundary_and_immediate_kill(){World w;auto& e=w.spawn(0x3000,{0,-590});w.m.finish_frame();w.step(0.01f);CHECK(e.active()&&e.projectile.count==1);w.step(0.1f);CHECK(e.active()&&!(e.chara_flags&2)&&e.projectile.count==2);auto& no_trail=w.spawn(0x3000);w.combat.kill(w.m,no_trail);CHECK(no_trail.flags&2);w.m.finish_frame();CHECK(w.m.pool_count(3)==1);}
void test_formations(){World w;auto& a=w.core(1);CHECK(a.enemy_core.radius==32&&near(a.first_child()->local_position.y,0)&&near(a.enemy_core.rotation_speed,6*pi));auto& b=w.core(2);CHECK(b.enemy_core.radius==48&&near(b.first_child()->local_position.x,16)&&near(b.last_child()->local_position.x,-16));auto& c=w.core(4);CHECK(near(c.enemy_core.radius,32+4*5.092958f)&&near(c.first_child()->local_position.y,-4*5.092958f));CHECK(near(c.first_child()->next_sibling()->local_angle,pi/2));CHECK(w.m.pool_count(2)==7);w.m.finish_frame();w.step(0.1f);CHECK(w.other.effects==7);}
void test_spawn_capacity(){World w;auto& c=w.core(255);CHECK(c.enemy_core.children==128&&w.m.pool_count(2)==128);auto& d=w.core(10);CHECK(d.enemy_core.children==0&&d.first_child()==nullptr);w.m.finish_frame();w.step();CHECK(w.m.pool_count(1)==1&&w.s.empties==1&&c.enemy_core.children==128);}
void test_spawn_animation_and_fire(){World w;w.add_player({0,300});auto& e=w.spawn(0x2001);w.m.finish_frame();w.step(0.6f);CHECK(w.other.effects==1&&(e.chara_flags&0x100)&&((e.enemy_object.color>>24)==51));w.step(0.5f);CHECK((e.enemy_object.color>>24)==255);w.step(0.5f);CHECK(!(e.chara_flags&0x100));e.enemy_object.fire_timer=0;w.step(0.01f);CHECK(w.m.pool_count(3)==1&&w.s.sounds.back()==CombatSound::enemy_fire);CHECK(w.m.hits[1].count()==1&&w.m.hits[1].at(0).radius==16);auto* shot=w.m.pool(3).first();CHECK(near(shot->local_position.y,-20));w.p->local_position={0,50};w.p->flags|=0x80;e.enemy_object.fire_timer=0;w.step(0.01f);CHECK(w.m.pool_count(3)==1);w.m.draw();CHECK(!w.s.sprites.empty()&&w.s.sprites.back().index==14);}
void test_core_timing(){World w;w.add_player({0,350});auto& c=w.core(1,{0,-100},123);auto& e=*c.first_child();e.chara_flags&=~0x100u;c.enemy_core.spawn_delay=0;c.enemy_core.mode_timer=0;c.enemy_core.fire_timer=0;w.m.finish_frame();w.step(0.01f);CHECK(c.enemy_core.mode==2&&near(c.enemy_core.fire_timer,1.6f)&&e.behavior_state==2&&w.m.pool_count(3)==1);c.local_position={550,0};c.flags|=0x80;w.step();CHECK(near(c.enemy_core.indicator_position.x,616)&&c.enemy_core.indicator_color==0xC0FF1A5Bu);w.m.draw();CHECK(!w.s.indicators.empty());w.combat.enemies.defeat(w.m,e,*w.p);CHECK(w.s.defeats==1&&c.enemy_core.children==0);w.m.finish_frame();w.step();CHECK(w.s.empties==1&&w.s.last_arg==123&&w.m.pool_count(1)==0);}
void test_launch_bounce_homing(){World w;w.add_player();auto& c=w.core(1,{580,0});auto& e=*c.first_child();e.chara_flags&=~0x100u;w.m.finish_frame();w.step(0.01f);w.combat.enemies.launch(w.m,e,pi/2,1000);CHECK(e.parent()==w.m.root()&&c.enemy_core.children==0&&e.behavior_state==6&&near(e.motion_speed,700));w.step(0.1f);CHECK(near(e.local_position.x,584)&&e.motion_velocity.x<0&&near(e.motion_speed,600));e.behavior_state=7;w.step(0.1f);CHECK(near(e.motion_speed,700)&&e.local_position.x<584&&w.m.hits[0].count()==2&&w.m.hits[0].at(1).owner==&e);}
void test_reattach(){World w;auto& a=w.core(1,{-40,0});auto& b=w.core(1,{40,0});auto& e=w.spawn(0x2001,{35,0});e.chara_flags&=~0x100u;e.chara_flags|=0x400;w.m.finish_frame();CHECK(e.parent()==&b&&b.enemy_core.children==2&&a.enemy_core.children==1&&near(e.local_position.x,-5)&&!(e.chara_flags&0x400));auto& distant=w.spawn(0x2001,{500,500});distant.chara_flags|=0x400;w.m.finish_frame();CHECK(w.m.pool_count(1)==3&&distant.parent()->id==0x2000&&distant.parent()->enemy_core.children==1);w.m.destroy(e);CHECK(b.enemy_core.children==1);}
void test_motion_rejoin_and_collision_delegate(){World w;w.add_player();auto& e=w.spawn(0x2001,{100,100});e.chara_flags&=~0x100u;e.behavior_state=8;e.motion_speed=1;e.motion_velocity={1,0};auto& shot=w.spawn(0x3000,{50,50});w.m.finish_frame();w.step(0.01f);CHECK(e.parent()->id==0x2000&&e.motion_speed==0&&w.s.collision_count==1&&w.other.collisions==1);w.m.draw();CHECK(!w.s.trails.empty());w.combat.kill(w.m,shot);CHECK(!(shot.chara_flags&2));}
void test_verified_braking_zero(){World w;w.add_player();auto& e=w.spawn(0x2001,{100,100});e.chara_flags&=~0x100u;e.behavior_state=8;e.motion_speed=10;e.motion_velocity={10,0};w.m.finish_frame();w.step(.01f);CHECK(e.motion_speed==0&&e.parent()==w.m.root()&&!(e.chara_flags&0x400));}
void test_core_pool_exhaustion(){World w;for(unsigned i=0;i<16;++i)w.core(1,{300.f+float(i),0});auto& e=w.spawn(0x2001,{-400,0});e.chara_flags|=0x400;w.m.finish_frame();CHECK(w.m.pool_count(1)==16&&e.parent()==w.m.root()&&e.behavior_state==4&&!(e.chara_flags&0x400));}
void test_simulated_combat(){World w;w.add_player();for(unsigned i=0;i<16;++i)w.core(8,heading(i*2*pi/16,350));w.m.finish_frame();unsigned peak=0;
    for(unsigned frame=0;frame<600;++frame){w.s.next.input={0,frame%60<10?1u:0u,frame%60==0?1u:0u,{}};w.step();peak=std::max(peak,w.m.pool_count(3));CHECK(w.m.pool_count(1)==16&&w.m.pool_count(2)==128&&w.m.pool_count(3)<=256);
        w.m.for_each_pool(3,[](Entity& e){CHECK(std::isfinite(e.world_position.x)&&std::isfinite(e.world_position.y)&&e.projectile.count<=30&&e.projectile.head<30);return true;});}
    CHECK(peak>0&&w.s.collision_count>0&&w.s.sounds.size()>16);w.m.shutdown();CHECK(w.m.pool_count(1)==0&&w.m.pool_count(2)==0&&w.m.pool_count(3)==0);}
int main(){try{test_shot_motion();test_capture_release();test_attract_cap();test_trail_and_fade();test_boundary_and_immediate_kill();test_formations();test_spawn_capacity();test_spawn_animation_and_fire();test_core_timing();test_launch_bounce_homing();test_reattach();test_motion_rejoin_and_collision_delegate();test_verified_braking_zero();test_core_pool_exhaustion();test_simulated_combat();std::cout<<"Combat: 15 test groups passed\n";return 0;}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
