#include "rh/player.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace rh {
namespace {
constexpr float pi=3.1415927f,tau=6.2831855f;
float squared(Vec2 p){return p.x*p.x+p.y*p.y;}
Vec2 difference(Vec2 a,Vec2 b){return {a.x-b.x,a.y-b.y};}
int signed_byte(std::uint8_t x){return x<128?x:static_cast<int>(x)-256;}
std::uint16_t word_from_float(float x){
    // Convert by truncation, then retain low 16 bits. Avoid undefined out-of-range C++ cast.
    if(!std::isfinite(x))return 0;
    double n=std::fmod(std::trunc(static_cast<double>(x)),65536.0);
    if(n<0)n+=65536.0;
    return static_cast<std::uint16_t>(n);
}
float signed_word(std::uint16_t x){return static_cast<float>(x<32768?static_cast<int>(x):static_cast<int>(x)-65536);}
std::uint16_t read_word(const ReplaySample& s,unsigned i){return static_cast<std::uint16_t>(s[i]|(unsigned(s[i+1])<<8));}
void move(Entity& e,Vec2 d){e.local_position.x+=d.x;e.local_position.y+=d.y;e.flags|=0x80;}
void set_angle(Entity& e,float a){e.local_angle=a;e.flags|=0x80;}
std::uint32_t capture_token(std::uint16_t serial,std::uint32_t prefix){return prefix|serial;}
}
Vec2 logical_cursor(Vec2 client,ViewportMapping v){
    auto axis=[](float x,float offset,float scale){
        if(scale==0 || !std::isfinite(scale))return 0.0f;
        const double n=std::trunc((static_cast<double>(x)-offset)/scale);
        // Valid screen inputs fit a signed 32-bit coordinate. Clamp exceptional inputs.
        if(!std::isfinite(n))return 0.0f;
        return static_cast<float>(std::clamp(n,-2147483648.0,2147483647.0));
    };return {axis(client.x,v.offset.x,v.scale.x),axis(client.y,v.offset.y,v.scale.y)};
}
void MouseInput::reset(){*this=MouseInput{};}
void MouseInput::capture(Vec2 center){captured_=true;center_=center;}
void MouseInput::release(){captured_=false;}
MouseFrame MouseInput::poll(const MouseSample& s,std::uint16_t ticks,ViewportMapping viewport){
    MouseFrame f;
    f.held=(s.swapped?s.right:s.left)!=0?1u:0u;
    if((s.swapped?s.left:s.right)!=0)f.held|=2;
    if(s.middle!=0)f.held|=4;
    f.pressed=f.repeat=f.held&~held_;f.released=held_&~f.held;
    if(f.held && f.held==held_){
        if(hold_ticks_<20)hold_ticks_=static_cast<std::uint8_t>(hold_ticks_+ticks);
        else{
            repeat_ticks_=static_cast<std::uint8_t>(repeat_ticks_-ticks);
            if(signed_byte(repeat_ticks_)<0){f.repeat=f.held;repeat_ticks_=4;}
        }
    }else{hold_ticks_=repeat_ticks_=0;}
    held_=f.held;
    if(captured_){f.relative=difference(s.screen_position,center_);f.recenter=center_;}
    else f.absolute=logical_cursor(s.client_position,viewport);
    return f;
}
ReplaySample encode_replay_sample(GameInput in){
    const auto x=word_from_float(in.delta.x),y=word_from_float(in.delta.y);
    return {static_cast<std::uint8_t>(x),static_cast<std::uint8_t>(x>>8),static_cast<std::uint8_t>(y),static_cast<std::uint8_t>(y>>8),static_cast<std::uint8_t>(in.held),static_cast<std::uint8_t>(in.pressed)};
}
GameInput decode_replay_sample(ReplaySample s,unsigned mode){return {mode,s[4],s[5],{signed_word(read_word(s,0)),signed_word(read_word(s,2))}};}
void GameInputRouter::live(){mode_=0;cursor_=capacity_=0;samples_.clear();}
void GameInputRouter::record(std::size_t cap){samples_.clear();samples_.reserve(cap);capacity_=cap;cursor_=0;mode_=1;}
void GameInputRouter::playback(std::vector<ReplaySample> data){samples_=std::move(data);cursor_=0;mode_=2;}
void GameInputRouter::disable(){mode_=3;}
GameInput GameInputRouter::poll(const MouseFrame& f){
    GameInput input{mode_,f.held,f.pressed,f.relative};
    switch(mode_){
        case 0:return input;
        case 1:if(samples_.size()<capacity_){samples_.push_back(encode_replay_sample(input));return decode_replay_sample(samples_.back(),1);}mode_=0;input.mode=0;return input;
        case 2:if(cursor_<samples_.size())return decode_replay_sample(samples_[cursor_++],2);return {2,0,0,{}};
        default:return {mode_,0,0,{}};
    }
}
void Camera::center_on(Vec2 p,float factor){offset.x+=(320.0f-p.x-offset.x)*factor;offset.y+=(240.0f-p.y-offset.y)*factor;}
void Camera::follow(Vec2 p,float radius){
    // Source uses arena +32 minus half-screen size. Guard invalid small arenas.
    const float x=std::max(0.0f,radius+32-320),y=std::max(0.0f,radius+32-240);
    center_on({std::clamp(p.x,-x,x),std::clamp(p.y,-y,y)},0.05f);
}
float normalize_angle(float x){
    if(!std::isfinite(x))return 0;
    double a=x;
    // Source loops with float constants promoted to double. Fmod only for extreme arguments.
    if(std::abs(a)>1000)a=std::fmod(a,double(tau));
    while(a>pi)a-=tau;
    while(a<-pi)a+=tau;
    return static_cast<float>(a);
}
float first_target_angle(EntityManager& m,Vec2 origin,float direction,float cone,std::uint32_t token){
    float found=0;
    m.for_each_pool(2,[&](Entity& enemy){
        if(!(enemy.chara_flags&2)||enemy.interaction_token==token)return true;
        const Vec2 d=difference(enemy.world_position,origin);
        const float delta=normalize_angle(static_cast<float>(std::atan2(d.x,-d.y)-direction));
        if(std::abs(delta)>=cone)return true;
        enemy.interaction_token=token;found=delta;return false;
    });return found;
}
int PlayerController::initialize(Entity& e,const PlayerSpawn* init){
    // Preserve constructor-provided category and position in the null case.
    state=PlayerState{};
    if(init){e.local_position=init->position;e.flags|=0x80;state.velocity=init->velocity;}
    e.chara_flags|=player_flag::active;
    // +164 is not explicitly zeroed by the original initializer; zero on new native object.
    return 0;
}
PlayerSpawn PlayerController::snapshot(const Entity& e)const{return {e.local_position,state.velocity};}
void PlayerController::enable(Entity& e){e.chara_flags|=player_flag::enabled;}
void PlayerController::disable(EntityManager& m,Entity& e){e.chara_flags&=~player_flag::enabled;release_capture(m,e,true);}
bool PlayerController::clamp_to_arena(Entity& e,float radius,float margin){
    const float bound=radius-margin,dist2=squared(e.local_position);
    if(bound<0 || !std::isfinite(bound))return false;
    if(dist2<bound*bound)return false;
    if(dist2==0)return false; // original divides by zero for invalid zero-radius origin
    const double ratio=bound/std::sqrt(static_cast<double>(dist2));
    e.local_position={static_cast<float>(ratio*e.local_position.x),static_cast<float>(ratio*e.local_position.y)};e.flags|=0x80;return true;
}
void PlayerController::release_capture(EntityManager& m,Entity& e,bool cancel){
    if(!(e.chara_flags&player_flag::capture))return;
    const auto token=cancel?0u:capture_token(state.capture_serial,0x30000000);
    m.for_each_pool(3,[&](Entity& shot){
        if(shot.chara_flags&0x200){ // 00403AD0 -> 004060B0 (only release transition)
            shot.chara_flags&=~0x200u;shot.interaction_token=token;
            set_angle(shot,shot.local_angle+first_target_angle(m,shot.local_position,shot.local_angle,0.2617994f,token));
            shot.chara_flags|=0x400u;
        }return true;
    });
    m.for_each_pool(2,[](Entity& enemy){if(enemy.behavior_state==7)enemy.behavior_state=8;return true;});
    e.chara_flags&=~player_flag::capture;
}
void PlayerController::start_capture(EntityManager& m,Entity& e,PlayerServices& s){
    release_capture(m,e,false);++state.capture_serial;state.capture_cooldown=0.5f;
    m.spawn(0x4003,e.world_position,0);
    const auto token=capture_token(state.capture_serial,0x20000000);
    m.for_each_pool(3,[&](Entity& shot){ // 004039D0
        if(!(shot.chara_flags&0x100)&&(shot.chara_flags&2)&&squared(difference(shot.world_position,e.world_position))<30976.0f){shot.interaction_token=token;shot.chara_flags|=0x300;}
        return true;
    });
    m.for_each_pool(2,[&](Entity& enemy){ // 00403A60
        if(enemy.behavior_state==6&&squared(difference(enemy.world_position,e.world_position))<30976.0f)enemy.behavior_state=7;
        return true;
    });
    e.chara_flags|=player_flag::capture;s.sound(PlayerSound::capture);
}
void PlayerController::kill(EntityManager& m,Entity& e,int remaining,PlayerServices& s){
    if(e.chara_flags&player_flag::hidden)return;
    if(remaining>0){if(e.chara_flags&player_flag::invulnerable)return;s.on_hit(e);state.invulnerability=4.0f;}
    else e.chara_flags|=player_flag::hidden;
    e.chara_flags|=player_flag::invulnerable;
    m.spawn(0x4000,e.world_position,0);s.sound(PlayerSound::hit);
    release_capture(m,e,true);e.chara_flags&=~player_flag::boost;
}
void PlayerController::projectile_contact(EntityManager& m,Entity& e,Entity& shot,int remaining,PlayerServices& s,EntityHooks& rest){
    if(e.chara_flags&player_flag::boost){
        const auto token=capture_token(state.boost_serial,0x10000000);
        const float a=e.world_angle+first_target_angle(m,shot.world_position,e.world_angle,0.34906587f,token);
        shot.chara_flags|=0x100;shot.motion_speed=700;shot.interaction_token=token;set_angle(shot,a);
        shot.motion_velocity={std::sin(a)*700,-std::cos(a)*700};s.sound(PlayerSound::reflect);
    }else if(!(e.chara_flags&player_flag::invulnerable)){kill(m,e,remaining,s);rest.kill(m,shot);}
}
void PlayerController::update(EntityManager& m,Entity& e,const Entity* parent,const PlayerFrame& f,PlayerServices& s){
    using namespace player_flag;
    // Valid game frame times are nonnegative finite; do not propagate invalid port inputs.
    const float dt=std::isfinite(f.dt)&&f.dt>=0?f.dt:0;
    if(f.remaining_time<=0)kill(m,e,f.remaining_time,s);
    if(f.input.mode==3 || (e.chara_flags&hidden))e.refresh_transform(parent);
    else{
        if(state.invulnerability>0){state.invulnerability-=dt;if(state.invulnerability<=0)e.chara_flags&=~invulnerable;}
        const Vec2 delta=f.input.delta;
        if(state.boost_cooldown>0)state.boost_cooldown-=dt;
        if(f.gesture_threshold*f.gesture_threshold>=squared(delta))e.chara_flags&=~gesture;
        else if((e.chara_flags&enabled)&&!(e.chara_flags&gesture)&&state.boost_cooldown<=0&&state.boost_chain<2){
            ++state.boost_serial;e.chara_flags|=gesture|boost;set_angle(e,std::atan2(delta.x,-delta.y));
            ++state.boost_chain;state.boost_speed=1800;state.flash=1;state.unknown184=0;state.boost_parent=nullptr;
        }
        float hit_radius=8;
        if(e.chara_flags&boost){
            state.boost_speed-=dt*12000;hit_radius=40;
            // FCOM zero / FNSTSW / TEST AH,41h confirms <=0 for finite values.
            if(state.boost_speed<=0){state.boost_speed=0;state.velocity={};e.chara_flags&=~boost;state.boost_chain=0;state.boost_cooldown=0.2f;}
            else{const float distance=state.boost_speed*dt;move(e,{std::sin(e.local_angle)*distance,-std::cos(e.local_angle)*distance});}
        }else{
            state.velocity.x+=delta.x*6;state.velocity.y+=delta.y*6;
            const float length=std::sqrt(squared(state.velocity));
            if(length>0){
                float speed=std::min(length,600.0f);
                if(std::abs(delta.x)<2 && std::abs(delta.y)<2)speed=std::max(0.0f,speed-dt*6000);
                const float factor=speed/length;state.velocity.x*=factor;state.velocity.y*=factor;
                if(speed!=0){set_angle(e,std::atan2(state.velocity.x,-state.velocity.y));move(e,{dt*state.velocity.x,dt*state.velocity.y});}
            }
            if(state.flash>0)state.flash-=dt*6.6666665f;
        }
        clamp_to_arena(e,f.arena_radius,16);e.refresh_transform(parent);
        if(state.capture_cooldown<=0){if((e.chara_flags&enabled)&&(f.input.pressed&1))start_capture(m,e,s);}
        else state.capture_cooldown-=dt;
        if((e.chara_flags&capture)&&!(f.input.held&1))release_capture(m,e,false);
        if(e.chara_flags&active)m.hits[0].append({e.world_position,hit_radius,hit_radius*hit_radius,&e});
    }
    camera.follow({e.world_matrix.x,e.world_matrix.y},f.arena_radius);
}
void PlayerController::collision_pass(EntityManager& m,Entity& e,PlayerServices& s){
    if((e.chara_flags&0x700)==0x300)m.hits[1].query_radius(e.world_position,32.0f,[&](Vec2,Vec2,const HitEntry& h){return s.boost_enemy_contact(e,h);});
}
void PlayerController::draw(const Entity& e,std::uint32_t tick,PlayerServices& s)const{
    if(e.chara_flags&player_flag::hidden)return;
    if(!(e.chara_flags&player_flag::invulnerable)||(tick&2))s.sprite({12,0,0.5f,e.world_matrix});
    if(state.flash>0){
        const auto alpha=static_cast<std::uint32_t>(std::clamp(state.flash,0.0f,1.0f)*255);
        s.sprite({13,(alpha<<24)|0xFFFFFF,0.5f,e.world_matrix});
    }
}
int PlayerHooks::initialize(EntityManager& m,Entity& e,std::uintptr_t arg){
    if(e.id==0x1000)return player.initialize(e,reinterpret_cast<const PlayerSpawn*>(arg));
    return rest_.initialize(m,e,arg);
}
void PlayerHooks::update(EntityManager& m,Entity& e,const Entity* p){if(e.id==0x1000)player.update(m,e,p,services_.frame(),services_);else rest_.update(m,e,p);}
void PlayerHooks::draw(EntityManager& m,Entity& e){if(e.id==0x1000)player.draw(e,m.tick,services_);else rest_.draw(m,e);}
void PlayerHooks::finish(EntityManager& m,Entity& e){if(e.id!=0x1000)rest_.finish(m,e);}
void PlayerHooks::destroy(EntityManager& m,Entity& e){if(e.id!=0x1000)rest_.destroy(m,e);else player.state={};}
void PlayerHooks::kill(EntityManager& m,Entity& e){if(e.id==0x1000)player.kill(m,e,services_.frame().remaining_time,services_);else rest_.kill(m,e);}
void PlayerHooks::collision_pass(EntityManager& m,Entity* e){if(e)player.collision_pass(m,*e,services_);rest_.collision_pass(m,e);}
}
