#include "rh/combat.hpp"
#include <algorithm>
#include <cmath>
#include <limits>

namespace rh {
namespace {
constexpr float pi=3.1415927f,tau=6.2831855f;
float norm2(Vec2 p){return p.x*p.x+p.y*p.y;}
Vec2 sub(Vec2 a,Vec2 b){return {a.x-b.x,a.y-b.y};}
Vec2 add(Vec2 a,Vec2 b){return {a.x+b.x,a.y+b.y};}
Vec2 mul(Vec2 a,float s){return {a.x*s,a.y*s};}
float valid_dt(float dt){return std::isfinite(dt)&&dt>=0?dt:0;}
void angle(Entity& e,float a){e.local_angle=a;e.flags|=0x80;}
void position(Entity& e,Vec2 p){e.local_position=p;e.flags|=0x80;}
float unit_random(CombatServices& s){return (s.random15()&0x7FFFu)*0.000030518509f;}
std::uint32_t with_alpha(std::uint32_t c,unsigned alpha){return (c&0x00FFFFFFu)|(std::min(alpha,255u)<<24);}
// x87 details are not preserved by the text export. Native operations use float rounding.
}
Vec2 heading(float a,float s){return {std::sin(a)*s,-std::cos(a)*s};}
float turn_toward(float current,float target,float step){const float d=normalize_angle(target-current);return current+std::clamp(d,-std::max(0.f,step),std::max(0.f,step));}
float aim_angle(const Entity& e,Vec2 target,const Entity* p){const auto d=sub(target,e.world_position);return norm2(d)==0?e.local_angle:std::atan2(d.x,-d.y)-(p?p->world_angle:0.f);}
int ProjectileController::initialize(Entity& e){e.chara_flags|=2;e.motion_speed=450;e.motion_velocity=heading(e.local_angle,450);e.projectile={};return 0;}
void ProjectileController::kill(EntityManager& m,Entity& e){if(e.projectile.count==0)m.expire(e);e.chara_flags&=~2u;}
void ProjectileController::update(EntityManager& m,Entity& e,const Entity* p,CombatFrame f){
    const float dt=valid_dt(f.dt);auto& t=e.projectile;
    if(!(e.chara_flags&2)){
        t.alpha=static_cast<std::int16_t>(std::max(0,int(t.alpha)-8));
        if(t.alpha<=0)m.expire(e);
        e.refresh_transform(p);return;
    }
    if(e.chara_flags&0x200){
        if(const auto* player=m.player()){
            auto d=sub(player->world_position,e.world_position);const float q=norm2(d);
            if(q>0){e.motion_velocity=add(e.motion_velocity,mul(d,dt*3500/std::sqrt(q)));
                e.motion_speed=std::sqrt(norm2(e.motion_velocity));
                if(e.motion_speed!=0)angle(e,std::atan2(e.motion_velocity.x,-e.motion_velocity.y));
                if(e.motion_speed>700){e.motion_velocity=mul(e.motion_velocity,700/e.motion_speed);e.motion_speed=700;}}
        }
    }else if(e.chara_flags&0x400){
        e.motion_speed+=3500*dt;
        if(e.motion_speed>=700){e.motion_speed=700;e.chara_flags&=~0x400u;}
        e.motion_velocity=heading(e.local_angle,e.motion_speed);
    }
    position(e,add(e.local_position,mul(e.motion_velocity,dt)));e.refresh_transform(p);
    if(norm2(e.world_position)>=f.arena_radius*f.arena_radius)kill(m,e);
    // Original still appends this sample even if killed by the boundary test above.
    t.head=static_cast<std::uint8_t>((t.head+29)%30);if(t.count<30)++t.count;
    const Vec2 cross{std::cos(e.world_angle)*8,std::sin(e.world_angle)*8};
    t.trail[t.head]={sub(e.world_position,cross),add(e.world_position,cross)};
}
TrailStrip ProjectileController::build_trail(const Entity& e,Vec2 camera){
    TrailStrip out;const auto& t=e.projectile;if(t.alpha<=0)return out;
    const unsigned n=std::min<unsigned>(t.count,30);int alpha=t.alpha;float v=0;
    const float u=(e.chara_flags&0x100)?0.f:0.5f;
    for(unsigned i=0;i<n;++i){const auto& pair=t.trail[(t.head+i)%30];const auto c=with_alpha(0xFFFFFF,static_cast<unsigned>(alpha));
        out.vertices[out.count++]={add(pair.left,camera),u,v,c};out.vertices[out.count++]={add(pair.right,camera),u+0.5f,v,c};
        v=(n-i==2)?1.f:0.5f;if(alpha==0)break;alpha=std::max(0,alpha-8);
    }return out;
}
int EnemyController::initialize_object(Entity& e){e.behavior_state=0;e.enemy_object={};e.motion_speed=0;e.motion_velocity={};e.replacement_id=0x4000;e.chara_flags|=0x100;return 0;}
int EnemyController::initialize_core(EntityManager& m,Entity& core,CoreSpawn* init){
    auto& c=core.enemy_core;c={};const unsigned n=init?std::min(init->requested,255u):0;
    for(unsigned i=0;i<n;++i){auto* child=m.spawn(0x2001,{},0,&core);if(!child)break;child->enemy_object.counted_in_core=true;++c.children;}
    if(init){init->created=c.children;c.callback_arg=init->callback_arg;}
    arrange(core,true);c.mode=static_cast<std::uint16_t>((services_.random15()&0x7FFFu)%3);c.fire_timer=unit_random(services_);
    if(n)services_.combat_sound(CombatSound::core_spawn);
    return 0;
}
void EnemyController::arrange(Entity& core,bool snap){
    auto& c=core.enemy_core;const unsigned n=c.children;if(!n){c.previous_children=0;return;}
    const float step=tau/n;float a=0,r=0;if(n==1)c.radius=32;else if(n==2){a=pi/2;r=16;c.radius=48;}else{r=n*5.092958f;c.radius=r+32;}
    unsigned actual=0;
    for(auto* child=core.first_child();child;child=child->next_sibling())if(child->id==0x2001&&child->enemy_object.counted_in_core){
        auto& o=child->enemy_object;o.target_position=heading(a,r);o.target_angle=n>2?a:0;
        if(snap){position(*child,o.target_position);angle(*child,o.target_angle);child->chara_flags&=~0x200u;}else child->chara_flags|=0x200;
        ++actual;a+=step;
    }
    c.children=c.previous_children=static_cast<std::uint8_t>(actual);c.rotation_speed=actual?18.849556f/actual:0;
}
void EnemyController::fire_command(Entity& core){for(auto* child=core.first_child();child;child=child->next_sibling())if(child->id==0x2001)child->enemy_object.fire_timer=0;core.enemy_core.flash=1;}
void EnemyController::update_formation(EntityManager& m,Entity& core,const Entity* parent,float dt){
    auto& c=core.enemy_core;if(c.children!=c.previous_children){arrange(core,false);if(c.children<=2)c.mode_timer=0;c.fire_timer=1.5f;}
    if(!c.children)return;
    c.mode_timer-=dt;
    if(c.mode_timer<=0){
        const unsigned previous=c.children==2?0:c.mode;
        if(c.children==1)c.mode=2;
        else {
            // Source retries rand()%3 until a different mode. Cap retries for broken RNG adapters.
            unsigned next=previous;for(unsigned i=0;i<64&&next==previous;++i)next=(services_.random15()&0x7FFFu)%3;
            if(next==previous)next=(previous+1)%3;
            c.mode=static_cast<std::uint16_t>(next);
        }
        if(c.mode)c.mode_timer=unit_random(services_)*3+2;
        else {c.rotation_sign=(services_.random15()&1)?1.f:-1.f;c.mode_timer=1.5f;}
        for(auto* child=core.first_child();child;child=child->next_sibling())if(child->id==0x2001)child->behavior_state=c.mode;
    }
    if(c.mode==0)angle(core,core.local_angle+c.rotation_sign*c.rotation_speed*dt);
    if(c.mode==1&&m.player()&&!(core.flags&0x40))angle(core,turn_toward(core.local_angle,aim_angle(core,m.player()->world_position,parent),dt*c.rotation_speed));
    c.fire_timer-=dt;if(c.fire_timer<=0){fire_command(core);c.fire_timer=std::min(2.5f,c.children*0.1f+1.5f);}
}
void EnemyController::update_core(EntityManager& m,Entity& e,const Entity* p,CombatFrame f){
    auto& c=e.enemy_core;const float dt=valid_dt(f.dt);
    if(!e.first_child()||!c.children){services_.core_empty(e,c.callback_arg);e.refresh_transform(p);m.expire(e);return;}
    c.spawn_delay-=dt;if(c.spawn_delay<=0&&!(m.flags&8))update_formation(m,e,p,dt);
    e.refresh_transform(p);const Vec2 screen=add(e.world_position,f.camera_offset);Vec2 d=sub(screen,{320,240});
    if(std::abs(d.x)>296)d=mul(d,296/std::abs(d.x));
    if(std::abs(d.y)>216)d=mul(d,216/std::abs(d.y));
    c.indicator_position=add(d,{320,240});c.indicator_angle=(c.mode==2&&e.first_child())?e.first_child()->world_angle:e.world_angle;
    c.flash-=2*dt;
    if(norm2(sub(c.indicator_position,screen))>=c.radius*c.radius){
        // Original base color is known. Flash destination in off_44CB40+28 is missing.
        c.indicator_color=0xC0FF1A5Bu;
    }else c.indicator_color=0;
}
void EnemyController::move_bounce(Entity& e,float dt,float radius){
    position(e,add(e.local_position,mul(e.motion_velocity,dt)));const float limit=radius-16;const float q=norm2(e.local_position);
    if(limit>=0&&q>=limit*limit&&q>0){const auto n=mul(e.local_position,1/std::sqrt(q));position(e,mul(n,limit));const float dot=n.x*e.motion_velocity.x+n.y*e.motion_velocity.y;e.motion_velocity=sub(e.motion_velocity,mul(n,2*dot));}
}
void EnemyController::fire(EntityManager& m,Entity& e){
    if((e.flags&0x40)||!m.player()||norm2(sub(m.player()->world_position,e.world_position))<10000)return;
    m.spawn(0x3000,add(e.world_position,heading(e.world_angle,20)),e.world_angle);
    services_.combat_sound(CombatSound::enemy_fire);
}
void EnemyController::update_object(EntityManager& m,Entity& e,const Entity* p,CombatFrame f){
    auto& o=e.enemy_object;const float dt=valid_dt(f.dt);
    if(e.chara_flags&0x100){
        e.refresh_transform(p);if(o.animation==0)m.spawn(0x4002,e.world_position,0);
        o.animation+=2*dt;
        if(o.animation>3)e.chara_flags&=~0x100u;
        else if(o.animation>2)o.color=with_alpha(o.color,255);
        else if(o.animation>1)o.color=with_alpha(o.color,static_cast<unsigned>((o.animation-1)*255));
        return;
    }
    if(m.flags&8){e.refresh_transform(p);return;}
    bool homing=e.behavior_state==7;
    if(homing){
        if(const auto* player=m.player()){
            const auto d=sub(player->world_position,e.world_position);const float q=norm2(d);
            if(q>0){e.motion_velocity=add(e.motion_velocity,mul(d,dt*7000/std::sqrt(q)));e.motion_speed=std::sqrt(norm2(e.motion_velocity));
                angle(e,turn_toward(e.local_angle,std::atan2(d.x,-d.y),dt*4*pi));
                if(e.motion_speed>700){e.motion_velocity=mul(e.motion_velocity,700/e.motion_speed);e.motion_speed=700;}}
        }
        move_bounce(e,dt,f.arena_radius);
    }else{
        switch(e.behavior_state){
            case 0:angle(e,turn_toward(e.local_angle,o.target_angle,dt*pi));break;
            case 1:angle(e,turn_toward(e.local_angle,0,dt*pi));break;
            case 4:if(o.fire_timer<0){o.fire_timer=1.5f;e.chara_flags|=0x400;}[[fallthrough]];
            case 2:if(m.player()&&!(e.flags&0x40))angle(e,turn_toward(e.local_angle,aim_angle(e,m.player()->world_position,p),dt*pi));break;
            case 6:o.animation+=dt;if(o.animation>=1)e.chara_flags|=0x400;break;
            default:break;
        }
        if(e.motion_speed>0){const float old=e.motion_speed;e.motion_speed-=dt*1000;
            // FCOM zero / TEST AH,05h / JP confirms strict negative for finite values.
            if(e.motion_speed<0){e.motion_speed=0;if(e.behavior_state==8)e.chara_flags|=0x400;}
            else {e.motion_velocity=mul(e.motion_velocity,e.motion_speed/old);move_bounce(e,dt,f.arena_radius);}}
        if(e.chara_flags&0x200){const auto d=sub(o.target_position,e.local_position);if(norm2(d)>=1)position(e,add(e.local_position,mul(d,0.05f)));else{position(e,o.target_position);e.chara_flags&=~0x200u;}}
    }
    e.refresh_transform(p);
    if(o.fire_timer>=0){o.fire_timer-=dt;if(o.fire_timer<=0){fire(m,e);o.fire_timer=-1;}}
    if(e.chara_flags&2)m.hits[homing?0:1].append({e.world_position,16,256,&e});
}
void EnemyController::detach_count(Entity& e){
    auto* p=e.parent();if(e.enemy_object.counted_in_core&&p&&p->id==0x2000&&p->enemy_core.children)--p->enemy_core.children;
    e.enemy_object.counted_in_core=false;
}
bool EnemyController::attach(EntityManager& m,Entity& core,Entity& e){
    if(core.id!=0x2000||e.id!=0x2001||core.enemy_core.children==255||(&core==e.parent()&&e.enemy_object.counted_in_core))return false;
    auto* old=e.parent();const bool counted=e.enemy_object.counted_in_core;
    if(!m.reparent(e,core))return false;
    if(counted&&old&&old->id==0x2000&&old->enemy_core.children)--old->enemy_core.children;
    auto& c=core.enemy_core;++c.children;e.enemy_object.counted_in_core=true;
    const auto relative=sub(e.local_position,core.local_position);const float a=-core.local_angle,co=std::cos(a),si=std::sin(a);
    position(e,{co*relative.x-si*relative.y,si*relative.x+co*relative.y});angle(e,e.local_angle-core.local_angle);
    c.mode_timer=c.spawn_delay=0;c.previous_children=255;e.behavior_state=c.mode;return true;
}
void EnemyController::finish_object(EntityManager& m,Entity& e){
    if(!(e.chara_flags&0x400))return;
    // 00405230 selects the nearest eligible core, ties favor later pool entries.
    Entity* best=nullptr;float limit=std::numeric_limits<float>::max();
    m.for_each_pool(1,[&](Entity& core){const float d=norm2(sub(core.local_position,e.local_position));const float radius=core.enemy_core.radius+128;
        if(!(core.flags&2)&&d<=limit&&d<=radius*radius){limit=d;best=&core;}return true;});
    if(!best){CoreSpawn init;best=m.spawn(0x2000,e.world_position,0,nullptr,reinterpret_cast<std::uintptr_t>(&init));}
    if(best)attach(m,*best,e);else e.behavior_state=4;
    e.chara_flags&=~0x400u;
}
void EnemyController::launch(EntityManager& m,Entity& e,float a,float speed){
    if(e.parent()&&e.parent()->id==0x2000){detach_count(e);position(e,e.world_position);angle(e,e.world_angle);if(m.root())m.reparent(e,*m.root());}
    e.motion_speed=std::min(speed,700.f);e.motion_velocity=heading(a,e.motion_speed);e.behavior_state=6;e.enemy_object.animation=0;e.enemy_object.fire_timer=-1;e.chara_flags&=~0x200u;
    services_.combat_sound(CombatSound::enemy_launch);
}
void EnemyController::kill(EntityManager& m,Entity& e){if(e.flags&2)return;if(e.id==0x2001)detach_count(e);m.expire(e);}
void EnemyController::defeat(EntityManager& m,Entity& e,const Entity& source){if(e.flags&2)return;services_.enemy_defeated(e,source);kill(m,e);}
void EnemyController::draw_object(const Entity& e){const auto& o=e.enemy_object;if(!(o.color>>24))return;services_.enemy_sprite({14,o.color,0.5f,e.world_matrix});
    if(e.behavior_state==6){auto a=rotate({0.5f,0,0,0.5f,0,0},o.animation);a.x=e.world_position.x;a.y=e.world_position.y;services_.enemy_sprite({17,0xffff1a5bu,0.5f,a});}}
void EnemyController::draw_core(const Entity& e){const auto& c=e.enemy_core;if(c.indicator_color>>24)services_.core_indicator({c.indicator_position,c.indicator_angle,std::min(4.f,1.f+(std::max(1u,unsigned(c.children))-1)*0.1f),c.indicator_color});}
int CombatHooks::initialize(EntityManager& m,Entity& e,std::uintptr_t arg){switch(e.id){case 0x3000:return ProjectileController::initialize(e);case 0x2000:return enemies.initialize_core(m,e,reinterpret_cast<CoreSpawn*>(arg));case 0x2001:return enemies.initialize_object(e);default:return rest_.initialize(m,e,arg);}}
void CombatHooks::update(EntityManager& m,Entity& e,const Entity* p){switch(e.id){case 0x3000:ProjectileController::update(m,e,p,services_.combat_frame());break;case 0x2000:enemies.update_core(m,e,p,services_.combat_frame());break;case 0x2001:enemies.update_object(m,e,p,services_.combat_frame());break;default:rest_.update(m,e,p);}}
void CombatHooks::draw(EntityManager& m,Entity& e){switch(e.id){case 0x3000:{auto t=ProjectileController::build_trail(e,services_.combat_frame().camera_offset);if(t.count)services_.trail(t);break;}case 0x2000:enemies.draw_core(e);break;case 0x2001:enemies.draw_object(e);break;default:rest_.draw(m,e);}}
void CombatHooks::finish(EntityManager& m,Entity& e){if(e.id==0x2001)enemies.finish_object(m,e);else if(e.id!=0x2000&&e.id!=0x3000)rest_.finish(m,e);}
void CombatHooks::destroy(EntityManager& m,Entity& e){if(e.id==0x2001)EnemyController::detach_count(e);else if(e.id!=0x2000&&e.id!=0x3000)rest_.destroy(m,e);}
void CombatHooks::kill(EntityManager& m,Entity& e){if(e.id==0x3000)ProjectileController::kill(m,e);else if(e.id==0x2000||e.id==0x2001)EnemyController::kill(m,e);else rest_.kill(m,e);}
void CombatHooks::collision_pass(EntityManager& m,Entity* player){m.for_each_pool(3,[&](Entity& shot){services_.projectile_collision(m,shot,player);return true;});rest_.collision_pass(m,player);}
}
