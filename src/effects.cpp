#include "rh/effects.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>
namespace rh {
namespace {
constexpr float tau=6.2831855f;
bool effect_id(unsigned id){return id>=0x4000&&id<=0x4003;}
float random_angle(EffectServices& s){return (s.effect_random15()&0x7fffu)*0.000030518509f*tau;}
unsigned byte(float f){return std::isfinite(f)?static_cast<unsigned>(std::clamp(f,0.f,1.f)*255):0;}
Vec2 add(Vec2 a,Vec2 b){return {a.x+b.x,a.y+b.y};}
void vertex(EffectDraw& d,Vec2 p,float z=0.5f,float u=0,float v=0){d.vertices[d.count++]={p,z,u,v};}
}
std::uint32_t pack_effect_rgba(const std::array<float,4>& c){return byte(c[3])<<24|byte(c[0])<<16|byte(c[1])<<8|byte(c[2]);}
int EffectController::initialize(Entity& e,const ScorePopup* p,EffectServices& s){
    auto& x=e.effect;x={};
    switch(e.id){
    case 0x4000:return 0;
    case 0x4001:{ // 00406CF0
        if(!p)return -2147483647;
        int digits=0;
        if(p->multiplier<2){
            // Avoid signed overflow for out-of-game-range inputs; valid game points fit int32.
            std::snprintf(x.text.data(),x.text.size(),"%lld",static_cast<long long>(p->base)*p->multiplier);
            digits=static_cast<int>(std::strlen(x.text.data()));x.text_offset.y=-3;
        }else{
            std::snprintf(x.text.data(),x.text.size(),"%d\n*%d",p->base,p->multiplier);
            char number[24];std::snprintf(number,sizeof number,"%d",p->base);digits=static_cast<int>(std::strlen(number));x.text_offset.y=-6;
        }
        x.text_offset.x=-5.f*digits;x.lifetime=1.5f;x.clamp_text=true;return 0;}
    case 0x4002:x.color=0xffff1a5b;x.rotation=random_angle(s);return 0;
    case 0x4003:x.age=0.1f;return 0;
    default:return -2147483647;
    }
}
void EffectController::update(EntityManager& m,Entity& e,const Entity* p,EffectServices& s){
    auto& x=e.effect;const auto frame=s.effect_frame();const float dt=std::isfinite(frame.dt)&&frame.dt>=0?frame.dt:0;
    switch(e.id){
    case 0x4000: // 004066D0: retain impossible inner branch literally (no blue fade before .2).
        x.age+=dt;
        if(x.age>0.6f)m.expire(e);
        else if(x.age>0.4f){x.rgba[1]=x.rgba[2]=0;x.rgba[0]=(0.6f-x.age)*5;}
        else if(x.age>0.2f){x.rgba[2]=0;x.rgba[1]=(0.4f-x.age)*5;}
        break;
    case 0x4001:{ // 00406EF0
        x.lifetime-=dt;if(x.lifetime<=0){x.lifetime=0;m.expire(e);}e.refresh_transform(p);
        Vec2 d=add(e.world_position,frame.camera_offset);d.x-=320;d.y-=240;
        if(x.clamp_text){x.clamp_text=false;
            if(std::abs(d.x)>304){const float k=304/std::abs(d.x);d.x*=k;d.y*=k;x.clamp_text=true;}
            if(std::abs(d.y)>224){const float k=224/std::abs(d.y);d.x*=k;d.y*=k;x.clamp_text=true;}}
        x.text_position={std::trunc(d.x+x.text_offset.x+320),std::trunc(d.y+x.text_offset.y+240)};return;}
    case 0x4002: // 004069D0: expiry >3 confirmed by binary FCOM 3.0 / TEST AH,41h.
        x.age+=2*dt;if(x.age>3){m.expire(e);return;}
        if(x.age>2)x.color=(x.color&0xffffffu)|(static_cast<unsigned>(std::clamp((3-x.age)*192,0.f,255.f))<<24);
        x.expansion=std::min(x.age,1.f);x.rotation+=dt*tau;break;
    case 0x4003: // 00406C40
        if(x.expansion>=1){x.expansion+=0.1f*dt;x.age+=dt*1.4285715f;if(x.age>=1)m.expire(e);}
        else x.expansion=std::min(1.f,x.expansion+dt*16.666668f);
        x.rotation=random_angle(s);break;
    default:return;
    }
    e.refresh_transform(p);
}
EffectDraw EffectController::describe(const Entity& e,Vec2 camera,float texture_scale){
    EffectDraw d;d.id=e.id;const auto& x=e.effect;const Vec2 center=add(e.world_position,camera);
    switch(e.id){
    case 0x4000:d.pass=7;d.color=pack_effect_rgba(x.rgba);vertex(d,center);vertex(d,{48,48},x.age*12.566371f);break;
    case 0x4001:d.pass=9;d.color=0x7077cbu|(static_cast<unsigned>(std::clamp(x.lifetime*510,0.f,255.f))<<24);d.text_position=x.text_position;d.text=x.text.data();break;
    case 0x4002:{d.pass=5;d.color=x.color;float a=x.rotation;for(int i=0;i<4;++i,a+=2.0943952f)vertex(d,add(center,heading(a,18*x.expansion)));a=-x.rotation;for(int i=0;i<4;++i,a-=2.0943952f)vertex(d,add(center,heading(a,24*x.expansion)));break;}
    case 0x4003:{d.pass=7;d.color=0x80ffffffu;const float u=texture_scale*120;vertex(d,center,0.5f,u,x.age+1.2f);float a=x.rotation;for(int i=0;i<12;++i,a+=0.5711987f)vertex(d,add(center,heading(a,128*x.expansion)),0.5f,u,x.age);break;}
    default:break;
    }return d;
}
int EffectHooks::initialize(EntityManager& m,Entity& e,std::uintptr_t arg){return effect_id(e.id)?EffectController::initialize(e,reinterpret_cast<const ScorePopup*>(arg),s_):rest_.initialize(m,e,arg);}
void EffectHooks::update(EntityManager& m,Entity& e,const Entity* p){if(effect_id(e.id))EffectController::update(m,e,p,s_);else rest_.update(m,e,p);}
void EffectHooks::draw(EntityManager& m,Entity& e){if(effect_id(e.id))s_.effect_draw(EffectController::describe(e,s_.effect_frame().camera_offset,s_.pulse_texture_scale()));else rest_.draw(m,e);}
void EffectHooks::finish(EntityManager& m,Entity& e){if(!effect_id(e.id))rest_.finish(m,e);}
void EffectHooks::destroy(EntityManager& m,Entity& e){if(!effect_id(e.id))rest_.destroy(m,e);}
void EffectHooks::kill(EntityManager& m,Entity& e){if(effect_id(e.id))m.expire(e);else rest_.kill(m,e);}
void EffectHooks::collision_pass(EntityManager& m,Entity* p){rest_.collision_pass(m,p);}
}
