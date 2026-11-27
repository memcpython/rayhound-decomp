#include "rh/collision.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
namespace rh {
unsigned ComboTracker::next_exponent(std::uint32_t token){
    if(!token)return 0;
    const unsigned bank=(token&0xf0000000u)==0x10000000u?1:0;
    const auto key=(token&0x0fffffffu)|0x80000000u;
    for(auto& e:entries_[bank])if(e.key==key){if(e.count!=std::numeric_limits<unsigned>::max())++e.count;return e.count;}
    auto& cursor=cursor_[bank];entries_[bank][cursor]={key,0};cursor=(cursor+1)%4;return 0;
}
ScoreAward ScoreLedger::award(int base,std::uint32_t token){
    const auto kind=token&0xf0000000u;const auto k=kind==0x20000000u?2:kind==0x30000000u?3:1;
    const auto limit=[](std::int64_t x){return static_cast<int>(std::clamp(x,std::int64_t(std::numeric_limits<int>::min()),std::int64_t(std::numeric_limits<int>::max())));};
    ScoreAward a{limit(std::int64_t(base)*k),1<<std::min(6u,combos.next_exponent(token)),0};
    a.total=limit(std::int64_t(a.base)*a.multiplier);points+=a.total;++defeated;return a;
}
namespace {
bool alive(const Entity* e){return e&&e->active()&&!(e->flags&2)&&(e->chara_flags&2);}
}
void CollisionHooks::defeat(EntityManager& m,Entity& enemy,const Entity& source){
    if(!alive(&enemy))return;
    const auto a=score.award(settings.enemy_base_score,source.interaction_token);
    if(settings.score_popups){ScorePopup popup{a.base,a.multiplier};m.spawn(0x4001,enemy.world_position,0,nullptr,reinterpret_cast<std::uintptr_t>(&popup));}
    combat_services_.combat_sound((settings.clock_ticks&7)?CombatSound::enemy_defeat:CombatSound::enemy_defeat_alt);
    combat_.enemies.defeat(m,enemy,source); // includes delegated notification, count maintenance and expiry
}
bool CollisionHooks::enemy_impact(EntityManager& m,Entity& shot,const HitEntry& h){
    if(!alive(h.owner)||h.owner->id!=0x2001)return true;
    defeat(m,*h.owner,shot);ProjectileController::kill(m,shot);return false;
}
bool CollisionHooks::friendly_list_impact(EntityManager& m,Entity& shot,const HitEntry& h){
    auto* e=h.owner;if(!e||!e->active())return true;
    // The original player-category branch continues even after its virtual contact callback.
    if(e->category&0x20000){player_.player.projectile_contact(m,*e,shot,player_services_.frame().remaining_time,player_services_,combat_);return true;}
    return enemy_impact(m,shot,h);
}
void CollisionHooks::boost_pass(EntityManager& m,Entity& player){
    if((player.chara_flags&0x700)!=0x300)return;
    m.hits[1].query_radius(player.world_position,32,[&](Vec2,Vec2,const HitEntry& h){
        auto* e=h.owner;if(!e||!e->active()||e->id!=0x2001||e->behavior_state>=5)return true;
        // 00403AF0: accept the first parent, then only members of that same parent.
        auto& state=player_.player.state;
        if(state.boost_parent&&state.boost_parent!=e->parent())return true;
        state.boost_parent=e->parent();
        combat_.enemies.launch(m,*e,player.world_angle,state.boost_speed);return true;
    });
}
void CollisionHooks::collision_pass(EntityManager& m,Entity* p){
    if(alive(p))boost_pass(m,*p);
    // 004035F0: flags & 5 skip, chara_flags & 2 required, & 0x100 selects enemy list.
    m.for_each_pool(3,[&](Entity& shot){
        if(!alive(&shot)||(shot.flags&5))return true;
        if(shot.chara_flags&0x100)m.hits[1].query_point(shot.world_position,[&](Vec2,Vec2,const HitEntry& h){return enemy_impact(m,shot,h);});
        else m.hits[0].query_point(shot.world_position,[&](Vec2,Vec2,const HitEntry& h){return friendly_list_impact(m,shot,h);});
        return true;
    });
}
int CollisionHooks::initialize(EntityManager& m,Entity& e,std::uintptr_t a){return player_.initialize(m,e,a);}
void CollisionHooks::update(EntityManager& m,Entity& e,const Entity* p){player_.update(m,e,p);}
void CollisionHooks::draw(EntityManager& m,Entity& e){player_.draw(m,e);}
void CollisionHooks::finish(EntityManager& m,Entity& e){player_.finish(m,e);}
void CollisionHooks::destroy(EntityManager& m,Entity& e){player_.destroy(m,e);}
void CollisionHooks::kill(EntityManager& m,Entity& e){player_.kill(m,e);}
}
