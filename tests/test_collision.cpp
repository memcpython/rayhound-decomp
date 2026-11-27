#include "rh/collision.hpp"
#include "rh/entity_layout32.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
using namespace rh;
#define CHECK(x) do{if(!(x))throw std::runtime_error(std::string(__func__)+":"+std::to_string(__LINE__)+" " #x);}while(0)
static bool near(float a,float b,float eps=.001f){return std::abs(a-b)<eps;}
struct Other:EntityHooks{
    int initialize(EntityManager&,Entity&,std::uintptr_t)override{return 0;}
    void update(EntityManager&,Entity& e,const Entity* p)override{e.refresh_transform(p);}
    void draw(EntityManager&,Entity&)override{}
    void finish(EntityManager&,Entity&)override{}
    void destroy(EntityManager&,Entity&)override{}
    void kill(EntityManager& m,Entity& e)override{m.expire(e);}
    void collision_pass(EntityManager&,Entity*)override{}
};
struct Services:CombatServices,PlayerServices,EffectServices{
    CombatFrame cf{}; PlayerFrame pf{};unsigned seed=7, hits=0,defeats=0,old_collision=0,old_boost=0,empty=0,draw_count=0;
    std::vector<CombatSound> sounds;std::vector<PlayerSound> player_sounds;
    CombatFrame combat_frame()const override{return cf;}
    CombatFrame effect_frame()const override{return cf;}
    PlayerFrame frame()const override{return pf;}
    unsigned random15()override{seed=seed*214013u+2531011u;return (seed>>16)&32767;}
    unsigned effect_random15()override{return random15();}
    float pulse_texture_scale()const override{return 0.01f;}
    void effect_draw(const EffectDraw& d)override{CHECK(d.count<=13);++draw_count;}
    void combat_sound(CombatSound s)override{sounds.push_back(s);}
    void sound(PlayerSound s)override{player_sounds.push_back(s);}
    void trail(const TrailStrip&)override{}
    void enemy_sprite(const EnemySprite&)override{}
    void core_indicator(const CoreIndicator&)override{}
    void sprite(const PlayerSprite&)override{}
    void core_empty(Entity&,std::uint32_t)override{++empty;}
    void enemy_defeated(Entity&,const Entity&)override{++defeats;}
    void projectile_collision(EntityManager&,Entity&,Entity*)override{++old_collision;}
    bool boost_enemy_contact(Entity&,const HitEntry&)override{++old_boost;return true;}
    void on_hit(Entity&)override{++hits;}
};
struct World{
    Other base;Services s;EffectHooks effects{s,base};CombatHooks combat{s,effects};PlayerHooks player{s,combat};CollisionHooks collision{player,combat,s,s};EntityManager m{collision};
    World(){CHECK(m.initialize()==0);}
    Entity& spawn(unsigned id,Vec2 pos={},float angle=0,Entity* parent=nullptr,std::uintptr_t arg=0){auto* e=m.spawn(static_cast<std::uint16_t>(id),pos,angle,parent,arg);CHECK(e);e->refresh_transform(parent);return *e;}
    Entity& add_player(Vec2 pos={}){auto& p=spawn(0x1000,pos);CHECK(m.set_player(&p));player.player.enable(p);m.finish_frame();return p;}
    Entity& enemy(Vec2 pos={}){auto& e=spawn(0x2001,pos);e.chara_flags&=~0x100u;e.enemy_object.color=0xffffffffu;return e;}
    void update(float dt=1.f/60){s.cf.dt=s.pf.dt=dt;for(auto& list:m.hits)list.reset();m.update();}
    void step(float dt=1.f/60){update(dt);m.finish_frame();}
    void add_hit(unsigned list,Entity& e,float radius){CHECK(m.hits[list].append({e.world_position,radius,radius*radius,&e}));}
};
void test_rgba(){CHECK(pack_effect_rgba({1,.5f,-1,2})==0xffff7f00u);CHECK(pack_effect_rgba({0,0,1,.25f})==0x3f0000ffu);}
void test_burst(){World w;auto& e=w.spawn(0x4000,{10,20});w.m.finish_frame();w.step(.1f);auto d=EffectController::describe(e,{320,240},1);CHECK(d.count==2&&d.pass==7&&d.color==0xffffffffu&&near(d.vertices[0].position.x,330));CHECK(near(d.vertices[1].z,1.2566371f));w.step(.2f);CHECK(e.effect.rgba[2]==0&&near(e.effect.rgba[1],.5f));w.step(.2f);CHECK(e.effect.rgba[1]==0&&near(e.effect.rgba[0],.5f));w.step(.11f);CHECK(w.m.pool_count(4)==0);}
void test_text(){World w;ScorePopup p{300,4};auto& e=w.spawn(0x4001,{1000,0},0,nullptr,reinterpret_cast<std::uintptr_t>(&p));CHECK(std::string(e.effect.text.data())=="300\n*4"&&near(e.effect.text_offset.x,-15)&&near(e.effect.text_offset.y,-6));w.m.finish_frame();w.step(.1f);CHECK(near(e.effect.text_position.x,609)&&near(e.effect.text_position.y,234));auto d=EffectController::describe(e,{320,240},1);CHECK(d.color==0xff7077cbu&&d.pass==9&&d.text=="300\n*4");w.step(1.1f);d=EffectController::describe(e,{},1);CHECK((d.color>>24)>=151&&(d.color>>24)<=154);w.step(.31f);CHECK(w.m.pool_count(4)==0);CHECK(!w.m.spawn(0x4001,{},0));p={-100,1};auto& single=w.spawn(0x4001,{},0,nullptr,reinterpret_cast<std::uintptr_t>(&p));CHECK(std::string(single.effect.text.data())=="-100"&&single.effect.text_offset.x==-20&&single.effect.text_offset.y==-3);}
void test_spawn_effect(){World w;auto& e=w.spawn(0x4002);float a=e.effect.rotation;w.m.finish_frame();w.step(.25f);CHECK(near(e.effect.expansion,.5f)&&near(e.effect.rotation,a+1.5707964f));auto d=EffectController::describe(e,{},1);CHECK(d.count==8&&d.pass==5&&near(std::hypot(d.vertices[0].position.x,d.vertices[0].position.y),9));CHECK(near(std::hypot(d.vertices[4].position.x,d.vertices[4].position.y),12));w.step(.875f);CHECK((e.effect.color>>24)==144&&near(e.effect.expansion,1));w.step(.4f);CHECK(w.m.pool_count(4)==0);}
void test_pulse(){World w;auto& e=w.spawn(0x4003);w.m.finish_frame();w.step(.06f);CHECK(near(e.effect.expansion,1)&&near(e.effect.age,.1f));auto d=EffectController::describe(e,{},.01f);CHECK(d.count==13&&d.pass==7&&d.color==0x80ffffffu&&near(d.vertices[0].v,1.3f)&&near(d.vertices[0].u,1.2f));CHECK(near(std::hypot(d.vertices[1].position.x,d.vertices[1].position.y),128));w.step(.5f);CHECK(e.active()&&near(e.effect.expansion,1.05f));w.step(.14f);CHECK(w.m.pool_count(4)==0);}
void test_combo(){ComboTracker c;CHECK(c.next_exponent(0)==0&&c.next_exponent(0)==0);CHECK(c.next_exponent(0x20000001)==0);CHECK(c.next_exponent(0x30000001)==1);CHECK(c.next_exponent(0x10000001)==0);CHECK(c.next_exponent(0x10000001)==1);for(unsigned i=2;i<=5;++i)CHECK(c.next_exponent(0x20000000|i)==0);CHECK(c.next_exponent(0x30000001)==0);CHECK(c.next_exponent(0x10000001)==2);c.reset();CHECK(c.next_exponent(0x10000001)==0);}
void test_score(){ScoreLedger s;auto a=s.award(100,0x20000001);CHECK(a.base==200&&a.multiplier==1&&a.total==200);a=s.award(100,0x30000001);CHECK(a.base==300&&a.multiplier==2&&a.total==600);for(int i=0;i<20;++i)a=s.award(100,0x30000001);CHECK(a.multiplier==64&&a.total==19200&&s.defeated==22);a=s.award(100,0);CHECK(a.total==100);s.reset();CHECK(s.points==0&&s.defeated==0);}
void test_hostile_player(){World w;auto& p=w.add_player();auto& shot=w.spawn(0x3000);w.m.finish_frame();w.add_hit(0,p,8);w.collision.collision_pass(w.m,&p);CHECK(w.s.hits==1&&p.chara_flags&player_flag::invulnerable);CHECK(!(shot.chara_flags&2)&&w.m.pool_count(4)==1);auto& next=w.spawn(0x3000);w.m.finish_frame();w.collision.collision_pass(w.m,&p);CHECK(next.chara_flags&2&&w.s.hits==1);CHECK(w.s.old_collision==0);}
void test_reflect(){World w;auto& p=w.add_player();p.chara_flags|=player_flag::boost;p.world_angle=1.5707964f;w.player.player.state.boost_serial=7;auto& shot=w.spawn(0x3000);w.m.finish_frame();w.add_hit(0,p,40);w.collision.collision_pass(w.m,&p);CHECK(shot.chara_flags&0x100&&shot.interaction_token==0x10000007&&near(shot.motion_speed,700));CHECK(w.s.hits==0&&w.s.player_sounds.back()==PlayerSound::reflect);}
void test_enemy_impact(){World w;w.collision.settings.score_popups=true;w.collision.settings.clock_ticks=1;auto& e=w.enemy();auto& second=w.enemy();auto& shot=w.spawn(0x3000);shot.chara_flags|=0x100;shot.interaction_token=0x30000001;w.m.finish_frame();w.add_hit(1,e,16);w.add_hit(1,second,16);w.collision.collision_pass(w.m,nullptr);CHECK(e.flags&2&&!(second.flags&2)&&!(shot.chara_flags&2));CHECK(w.s.defeats==1&&w.collision.score.points==300&&w.m.pool_count(4)==2&&w.s.sounds.back()==CombatSound::enemy_defeat);auto& shot2=w.spawn(0x3000);shot2.chara_flags|=0x100;shot2.interaction_token=0x30000001;w.m.finish_frame(); // old list may contain recycled but not reused slots; reset it
    w.m.hits[1].reset();w.add_hit(1,second,16);w.collision.collision_pass(w.m,nullptr);CHECK(w.collision.score.points==900&&w.collision.score.defeated==2);w.m.finish_frame();CHECK(w.m.pool_count(2)==0);}
void test_boost_launch(){World w;auto& p=w.add_player();p.chara_flags|=player_flag::gesture|player_flag::boost;p.world_angle=1.5707964f;w.player.player.state.boost_speed=1800;auto& e=w.enemy({32,0});auto& far=w.enemy({32.1f,0});w.m.finish_frame();w.add_hit(1,e,16);w.add_hit(1,far,16);w.collision.collision_pass(w.m,&p);CHECK(e.behavior_state==6&&near(e.motion_velocity.x,700)&&far.behavior_state==0&&w.s.old_boost==0);}
void test_verified_boost_parent(){World w;auto& p=w.add_player();p.chara_flags|=player_flag::gesture|player_flag::boost;p.world_angle=1.5707964f;w.player.player.state.boost_speed=350;
    CoreSpawn a{2,0,0},b{1,0,0};auto& c=w.spawn(0x2000,{},0,nullptr,reinterpret_cast<std::uintptr_t>(&a));auto& d=w.spawn(0x2000,{},0,nullptr,reinterpret_cast<std::uintptr_t>(&b));auto* x=c.first_child();auto* y=c.last_child();auto* z=d.first_child();w.m.finish_frame();for(auto* e:{x,y,z}){e->world_position={0,0};w.add_hit(1,*e,16);}w.collision.collision_pass(w.m,&p);CHECK(w.player.player.state.boost_parent==&c&&x->behavior_state==6&&y->behavior_state==6&&z->behavior_state<5&&near(x->motion_speed,350)&&near(y->motion_speed,350));}
void test_dead_and_new(){World w;auto& enemy=w.enemy();w.m.finish_frame();w.add_hit(1,enemy,16);auto& shot=w.spawn(0x3000);shot.chara_flags|=0x100;w.collision.collision_pass(w.m,nullptr);CHECK(!(enemy.flags&2));w.m.finish_frame();enemy.chara_flags&=~2u;w.collision.collision_pass(w.m,nullptr);CHECK(shot.chara_flags&2&&w.s.defeats==0);}
void test_full_effect_pool(){World w;for(unsigned i=0;i<512;++i)w.spawn(0x4000);CHECK(!w.m.spawn(0x4003,{},0));w.m.finish_frame();w.step(.61f);CHECK(w.m.pool_count(4)==0);w.spawn(0x4003);CHECK(w.m.pool_count(4)==1);}
void test_live_frame(){World w;auto& p=w.add_player();auto& enemy=w.enemy({0,-20});auto& shot=w.spawn(0x3000,{0,-12},0);shot.chara_flags|=0x100;shot.interaction_token=0x10000001;w.m.finish_frame();w.update(.01f);CHECK(enemy.flags&2&&w.s.defeats==1&&w.collision.score.points==100&&p.active());w.m.draw();w.m.finish_frame();CHECK(w.m.pool_count(2)==0&&w.m.pool_count(4)==1);w.step(.1f);w.m.draw();CHECK(w.s.draw_count>0);}
void test_hostile_homing_enemy(){World w;auto& p=w.add_player({100,100});auto& e=w.enemy();e.behavior_state=7;auto& second=w.enemy();second.behavior_state=7;auto& shot=w.spawn(0x3000);w.m.finish_frame();w.add_hit(0,p,8);w.add_hit(0,e,16);w.add_hit(0,second,16);w.collision.collision_pass(w.m,&p);CHECK(e.flags&2&&!(second.flags&2)&&!(shot.chara_flags&2)&&w.s.hits==0);CHECK(w.collision.score.points==100&&w.s.sounds.back()==CombatSound::enemy_defeat_alt);}
void test_popup_pool_full(){World w;w.collision.settings.score_popups=true;for(unsigned i=0;i<512;++i)w.spawn(0x4000);auto& e=w.enemy();auto& shot=w.spawn(0x3000);shot.chara_flags|=0x100;w.m.finish_frame();w.add_hit(1,e,16);w.collision.collision_pass(w.m,nullptr);CHECK(e.flags&2&&w.collision.score.points==100&&w.s.defeats==1&&w.m.pool_count(4)==512);}
void test_collision_stress(){World w;w.collision.settings.score_popups=true;auto& p=w.add_player();for(unsigned i=0;i<16;++i){CoreSpawn args{8,0,i};auto& c=w.spawn(0x2000,heading(i*6.2831855f/16,350),0,nullptr,reinterpret_cast<std::uintptr_t>(&args));CHECK(args.created==8);for(auto* child=c.first_child();child;child=child->next_sibling()){child->chara_flags&=~0x100u;child->enemy_object.color=0xffffffffu;}}
    auto& e=*w.m.pool(2).first();e.refresh_transform(e.parent());auto& shot=w.spawn(0x3000,e.world_position,0);shot.chara_flags|=0x100;shot.interaction_token=0x30000001;w.m.finish_frame();
    for(unsigned frame=0;frame<600;++frame){w.collision.settings.clock_ticks=frame;w.s.pf.input={0,frame%60<10?1u:0u,frame%60==0?1u:0u,{}};w.step();CHECK(w.m.pool_count(2)<=128&&w.m.pool_count(3)<=256&&w.m.pool_count(4)<=512);CHECK(p.active());w.m.for_each_pool(4,[](Entity& fx){CHECK(std::isfinite(fx.effect.age)&&std::isfinite(fx.world_position.x));return true;});}
    CHECK(w.s.defeats>0&&w.collision.score.defeated==w.s.defeats&&w.collision.score.points>0);CHECK(w.s.old_collision==0&&w.s.old_boost==0);w.m.shutdown();CHECK(w.m.pool_count(2)==0&&w.m.pool_count(3)==0&&w.m.pool_count(4)==0);}
int main(){try{test_rgba();test_burst();test_text();test_spawn_effect();test_pulse();test_combo();test_score();test_hostile_player();test_reflect();test_enemy_impact();test_boost_launch();test_verified_boost_parent();test_dead_and_new();test_full_effect_pool();test_live_frame();test_hostile_homing_enemy();test_popup_pool_full();test_collision_stress();std::cout<<"Collision: 18 test groups passed\n";return 0;}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
