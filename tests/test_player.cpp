#include "rh/player.hpp"
#include "rh/entity_layout32.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
using namespace rh;
#define CHECK(x) do { if(!(x))throw std::runtime_error(std::string("check failed: ")+#x+" line "+std::to_string(__LINE__)); } while(false)
bool near(float a,float b,float e=0.001f){return std::abs(a-b)<e;}
struct Other : EntityHooks {
    unsigned kills=0,collisions=0,updates=0;
    int initialize(EntityManager&,Entity& e,std::uintptr_t)override{if(e.id==0x3000)e.chara_flags|=2;return 0;}
    void update(EntityManager&,Entity& e,const Entity* p)override{++updates;if(e.id)e.refresh_transform(p);}
    void draw(EntityManager&,Entity&)override{}
    void finish(EntityManager&,Entity&)override{}
    void destroy(EntityManager&,Entity&)override{}
    void kill(EntityManager&,Entity& e)override{++kills;e.flags|=2;}
    void collision_pass(EntityManager&,Entity*)override{++collisions;}
};
struct Services : PlayerServices {
    PlayerFrame next{};unsigned hits=0,contacts=0;
    std::vector<PlayerSound> sounds;
    std::vector<PlayerSprite> sprites;
    PlayerFrame frame()const override{return next;}
    void on_hit(Entity&)override{++hits;}
    void sound(PlayerSound s)override{sounds.push_back(s);}
    void sprite(const PlayerSprite& s)override{sprites.push_back(s);}
    bool boost_enemy_contact(Entity&,const HitEntry&)override{++contacts;return true;}
};
struct World {
    Other other;Services services;PlayerHooks hooks{services,other};EntityManager manager{hooks};Entity* p=nullptr;
    World(){CHECK(manager.initialize()==0);}
    void spawn_player(const PlayerSpawn* arg=nullptr){p=manager.spawn(0x1000,{0,0},0,nullptr,reinterpret_cast<std::uintptr_t>(arg));CHECK(p&&manager.set_player(p));manager.finish_frame();}
    Entity* spawn(std::uint16_t id,Vec2 pos){auto* e=manager.spawn(id,pos,0);CHECK(e);e->refresh_transform(nullptr);return e;}
    void step(){manager.hits[0].reset();manager.update();manager.finish_frame();}
};
void test_mouse(){
    MouseInput input;MouseSample s;s.left=1;s.right=0;s.client_position={15,9};s.screen_position={108,94};
    auto f=input.poll(s,1,{{5,10},{2,2}});CHECK(f.held==1&&f.pressed==1&&f.repeat==1&&f.released==0&&f.absolute.x==5&&f.absolute.y==0&&!f.recenter);
    input.capture({100,100});f=input.poll(s,1);CHECK(f.relative.x==8&&f.relative.y==-6&&f.absolute.x==0&&f.recenter&&f.recenter->x==100&&f.pressed==0);
    s.swapped=true;s.middle=-32768;f=input.poll(s,1);CHECK(f.held==6&&f.pressed==6&&f.released==1);
    input.release();s.left=s.middle=0;f=input.poll(s,1);CHECK(f.released==6&&f.held==0&&!f.recenter&&f.relative.x==0);input.reset();CHECK(!input.captured());
    auto p=logical_cursor({-13,17},{{1,0},{4,3}});CHECK(p.x==-3&&p.y==5);
}
void test_repeat(){
    MouseInput m;MouseSample s;s.left=1;CHECK(m.poll(s,1).repeat==1);
    for(int i=0;i<20;++i)CHECK(m.poll(s,1).repeat==0);
    CHECK(m.poll(s,1).repeat==1);
    for(int i=0;i<4;++i)CHECK(m.poll(s,1).repeat==0);
    CHECK(m.poll(s,1).repeat==1);s.right=1;CHECK(m.poll(s,1).repeat==2);s.left=0;CHECK(m.poll(s,1).repeat==0);
}
void test_replay(){
    auto data=encode_replay_sample({0,5,4,{-123.9f,321.8f}});CHECK(data==ReplaySample({133,255,65,1,5,4}));auto d=decode_replay_sample(data);CHECK(d.mode==2&&d.delta.x==-123&&d.delta.y==321&&d.held==5);
    GameInputRouter r;MouseFrame m;m.relative={10.9f,-5.9f};m.held=1;m.pressed=1;
    CHECK(near(r.poll(m).delta.x,10.9f));r.record(2);auto a=r.poll(m);CHECK(a.mode==1&&a.delta.x==10&&a.delta.y==-5);m.relative={65535,32768};m.pressed=0;auto b=r.poll(m);CHECK(b.delta.x==-1&&b.delta.y==-32768);
    auto saved=r.samples();CHECK(r.poll(m).mode==0&&r.samples().size()==2);r.playback(saved);CHECK(r.poll(m).delta.x==10&&r.poll(m).delta.y==-32768);d=r.poll(m);CHECK(d.mode==2&&d.held==0&&d.delta.x==0);r.disable();CHECK(r.poll(m).mode==3&&r.poll(m).held==0);r.live();CHECK(r.poll(m).mode==0);
}
void test_init_camera(){
    World w;PlayerSpawn initial{{30,40},{100,-20}};w.spawn_player(&initial);auto& p=*w.p;auto& c=w.hooks.player;auto snap=c.snapshot(p);CHECK(snap.position.x==30&&snap.velocity.y==-20&&p.chara_flags==2&&c.state.flash==0);
    c.camera.center_on({0,0},1);CHECK(c.camera.offset.x==320&&c.camera.offset.y==240);c.camera.follow({500,-500},600);CHECK(near(c.camera.offset.x,304.4f)&&near(c.camera.offset.y,259.6f));
    p.local_position={600,0};CHECK(c.clamp_to_arena(p,600)&&near(p.local_position.x,584));CHECK(c.clamp_to_arena(p,600));p.local_position={0,0};CHECK(!c.clamp_to_arena(p,600));
    CHECK(w.manager.destroy(p));w.spawn_player();CHECK(c.state.velocity.x==0&&c.state.velocity.y==0&&w.p->chara_flags==2);
}
void test_movement(){
    World w;w.spawn_player();auto& c=w.hooks.player;w.services.next.input.delta={50,0};w.step();CHECK(near(c.state.velocity.x,300)&&near(w.p->local_position.x,5));CHECK(w.manager.hits[0].at(0).radius==8&&w.manager.hits[0].at(0).owner==w.p);
    w.step();CHECK(near(c.state.velocity.x,600)&&near(w.p->local_position.x,15));w.step();CHECK(near(c.state.velocity.x,600)&&near(w.p->local_position.x,25));w.services.next.input.delta={0,0};w.step();CHECK(near(c.state.velocity.x,500)&&near(w.p->local_position.x,25+500.0f/60));
    w.services.next.input.mode=3;auto pos=w.p->local_position;w.step();CHECK(w.p->local_position.x==pos.x&&w.manager.hits[0].count()==0);CHECK(w.other.collisions==5);
}
void test_boost(){
    World w;w.spawn_player();auto& c=w.hooks.player;auto& p=*w.p;c.enable(p);w.services.next.input.delta={70,0};w.step();CHECK(!(p.chara_flags&player_flag::boost));w.services.next.input.delta={71,0};w.step();CHECK((p.chara_flags&0x300)==0x300&&c.state.boost_chain==1&&c.state.boost_serial==1&&near(c.state.boost_speed,1600)&&w.manager.hits[0].at(0).radius==40);
    w.step();CHECK(c.state.boost_chain==1&&near(c.state.boost_speed,1400));w.services.next.input.delta={0,0};w.step();CHECK(!(p.chara_flags&0x100));w.services.next.input.delta={0,-71};w.step();CHECK(c.state.boost_chain==2&&near(c.state.boost_speed,1600)&&near(p.local_angle,0));
    w.services.next.input.delta={0,0};for(int i=0;i<10&&(p.chara_flags&0x200);++i)w.step();CHECK(!(p.chara_flags&0x200)&&c.state.boost_speed==0&&c.state.boost_chain==0&&near(c.state.boost_cooldown,0.2f));
}
void test_capture(){
    World w;w.spawn_player();auto& c=w.hooks.player;auto& p=*w.p;c.enable(p);
    auto* a=w.spawn(0x3000,{0,-175});auto* b=w.spawn(0x3000,{176,0});auto* q=w.spawn(0x3000,{1,0});q->chara_flags|=0x100;
    auto* enemy=w.spawn(0x2001,{0,-20});enemy->behavior_state=6;auto* far=w.spawn(0x2001,{176,0});far->behavior_state=6;
    w.services.next.input={0,1,1,{}};w.step();CHECK((p.chara_flags&0x400)&&c.state.capture_serial==1&&near(c.state.capture_cooldown,0.5f));CHECK((a->chara_flags&0x300)==0x300&&a->interaction_token==0x20000001);CHECK(!(b->chara_flags&0x200)&&!(q->chara_flags&0x200)&&enemy->behavior_state==7&&far->behavior_state==6&&w.services.sounds.back()==PlayerSound::capture&&w.manager.pool_count(4)==1);
    a->local_position={0,0};w.services.next.input={0,0,0,{}};w.step();CHECK(!(p.chara_flags&0x400)&&!(a->chara_flags&0x200)&&(a->chara_flags&0x400)&&a->interaction_token==0x30000001&&enemy->behavior_state==8);
    c.start_capture(w.manager,p,w.services);CHECK(c.state.capture_serial==2);c.disable(w.manager,p);CHECK(!(p.chara_flags&(0x400|0x2000)));
}
void test_target_reflection(){
    World w;w.spawn_player();auto& c=w.hooks.player;auto& p=*w.p;
    auto* far=w.spawn(0x2001,{10,-100});auto* near_enemy=w.spawn(0x2001,{1,-20});auto* side=w.spawn(0x2001,{100,0});
    CHECK(near(first_target_angle(w.manager,{},0,0.35f,11),std::atan2(10.0f,100.0f)));CHECK(far->interaction_token==11&&near_enemy->interaction_token==0);CHECK(near(first_target_angle(w.manager,{},0,0.35f,11),std::atan2(1.0f,20.0f)));CHECK(first_target_angle(w.manager,{},0,0.35f,11)==0&&side->interaction_token==0);
    CHECK(near(normalize_angle(7),7-6.2831855f));auto* shot=w.spawn(0x3000,{});p.chara_flags|=0x200;p.world_angle=0;c.state.boost_serial=12;c.projectile_contact(w.manager,p,*shot,1,w.services,w.other);CHECK(shot->motion_speed==700&&shot->interaction_token==0x1000000c&&(shot->chara_flags&0x100)&&near(shot->motion_velocity.x,std::sin(shot->local_angle)*700)&&w.services.sounds.back()==PlayerSound::reflect);
}
void test_death_draw(){
    World w;w.spawn_player();auto& c=w.hooks.player;auto& p=*w.p;auto* shot=w.spawn(0x3000,{});
    c.projectile_contact(w.manager,p,*shot,1,w.services,w.other);CHECK(w.services.hits==1&&w.other.kills==1&&p.chara_flags&0x800&&near(c.state.invulnerability,4)&&w.manager.pool_count(4)==1);c.kill(w.manager,p,1,w.services);CHECK(w.services.hits==1&&w.manager.pool_count(4)==1);
    c.state.flash=0.5f;c.draw(p,0,w.services);CHECK(w.services.sprites.size()==1&&w.services.sprites[0].index==13&&w.services.sprites[0].color==0x7fffffff);w.services.sprites.clear();c.draw(p,2,w.services);CHECK(w.services.sprites.size()==2&&w.services.sprites[0].index==12);
    c.state.invulnerability=0.01f;w.step();CHECK(!(p.chara_flags&0x800));w.services.next.remaining_time=0;w.step();CHECK((p.chara_flags&0x1800)==0x1800&&w.services.hits==1&&w.manager.hits[0].count()==0);w.services.sprites.clear();c.draw(p,2,w.services);CHECK(w.services.sprites.empty());
}
void test_collision_gate(){
    World w;w.spawn_player();auto& p=*w.p;auto& c=w.hooks.player;auto* enemy=w.spawn(0x2001,{32,0});w.manager.hits[1].append({{32,0},16,256,enemy});w.manager.hits[1].append({{32.1f,0},16,256,enemy});
    p.chara_flags=2|0x300;c.collision_pass(w.manager,p,w.services);CHECK(w.services.contacts==1);p.chara_flags|=0x400;c.collision_pass(w.manager,p,w.services);CHECK(w.services.contacts==1);
}
int main(){try{test_mouse();test_repeat();test_replay();test_init_camera();test_movement();test_boost();test_capture();test_target_reflection();test_death_draw();test_collision_gate();std::cout<<"Player: 10 test groups passed\n";return 0;}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
