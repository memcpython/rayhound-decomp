#include "rh/entities.hpp"
#include <cmath>
#include <new>
#include <stdexcept>

namespace rh {
namespace { constexpr int allocation_error=-2147483646; }
Affine2 compose(Affine2 p,Affine2 q) {
    return {q.a*p.a+p.c*q.b,p.b*q.a+p.d*q.b,q.c*p.a+q.d*p.c,q.d*p.d+q.c*p.b,
            q.x*p.a+q.y*p.c+p.x,q.y*p.d+q.x*p.b+p.y};
}
Affine2 rotate(Affine2 m,float a) { const float s=std::sin(a),c=std::cos(a); return compose({c,s,-s,c,0,0},m); }
void scale(Affine2& m,float x,float y) { m.a*=x;m.c*=x;m.x*=x;m.b*=y;m.d*=y;m.y*=y; }
const EntityType* find_entity_type(std::uint16_t id) { for(const auto& t:entity_types) if(t.id==id)return &t;return nullptr; }
bool Entity::refresh_transform(const Entity* p) {
    bool changed=(flags&0xC0)!=0;
    if(changed) {
        local_matrix=rotate({local_scale.x,0,0,local_scale.y,0,0},local_angle);
        local_matrix.x+=local_position.x;local_matrix.y+=local_position.y;flags&=~0x40u;
    }
    if(p) {
        if(!changed && !(p->flags&0x80))return false;
        world_matrix=compose(p->world_matrix,local_matrix);
        world_position={world_matrix.x,world_matrix.y};
        world_endpoint={world_matrix.c+world_matrix.a+world_matrix.x,world_matrix.d+world_matrix.b+world_matrix.y};
        world_angle=p->world_angle+local_angle;
    } else {
        if(!changed)return false;
        world_matrix=local_matrix;world_position=local_position;world_endpoint=local_scale;world_angle=local_angle;
    }
    flags|=0x80;return true;
}
bool EntityPool::configure(PoolSpec s) {
    if(slots_ || !s.count || s.count>65535 || s.object_bytes<12)return false;
    auto slots=std::unique_ptr<Entity[]>(new(std::nothrow) Entity[s.count]); if(!slots)return false;
    spec_=s; slots_=std::move(slots);
    for(unsigned i=0;i+1<s.count;++i)slots_[i].pool_next_=&slots_[i+1];
    free_head_=&slots_[0];free_tail_=&slots_[s.count-1];return true;
}
bool EntityPool::owns(const Entity* e) const { if(!e)return false;for(unsigned i=0;i<spec_.count;++i)if(e==&slots_[i])return true;return false; }
Entity* EntityPool::acquire() {
    Entity* e=free_head_;if(!e)return nullptr;
    free_head_=e->pool_next_;if(!free_head_)free_tail_=nullptr;
    auto generation=e->generation_+1u;*e=Entity{};e->generation_=generation;e->live_=true;
    e->pool_prev_=active_tail_;if(active_tail_)active_tail_->pool_next_=e;else active_head_=e;
    active_tail_=e;++count_;return e;
}
bool EntityPool::release(Entity& e) {
    if(!owns(&e)||!e.live_||e.parent_||e.first_)return false;
    if(e.pool_prev_)e.pool_prev_->pool_next_=e.pool_next_;else active_head_=e.pool_next_;
    if(e.pool_next_)e.pool_next_->pool_prev_=e.pool_prev_;else active_tail_=e.pool_prev_;
    e.live_=false;e.pool_prev_=nullptr;e.pool_next_=nullptr;
    if(free_tail_)free_tail_->pool_next_=&e;else free_head_=&e;free_tail_=&e;--count_;return true;
}
bool EntityPool::discard() { if(count_)return false;slots_.reset();spec_={};free_head_=free_tail_=active_head_=active_tail_=nullptr;return true; }
bool HitList::configure(unsigned n) { if(!n||n>65535||!entries_.empty())return false;try{entries_.resize(n);}catch(const std::bad_alloc&){return false;}count_=0;return true; }
void HitList::release(){std::vector<HitEntry>{}.swap(entries_);count_=0;}
bool HitList::append(HitEntry e){if(count_>=entries_.size())return false;entries_[count_++]=e;return true;}
const HitEntry& HitList::at(unsigned i) const{if(i>=count_)throw std::out_of_range("hit entry");return entries_[i];}
bool HitList::query(Vec2 p,const Visitor& cb,bool use_radius,float r2) const {
    bool hit=false;const unsigned n=count_;
    for(unsigned i=0;i<n;++i){const auto& e=entries_[i];Vec2 d{p.x-e.position.x,p.y-e.position.y};
        if(d.x*d.x+d.y*d.y<=(use_radius?r2:e.radius_squared)){hit=true;if(!cb(p,d,e))break;}}
    return hit;
}
bool HitList::query_point(Vec2 p,const Visitor& cb) const{return query(p,cb,false,0);}
bool HitList::query_radius(Vec2 p,float r,const Visitor& cb) const{return query(p,cb,true,r*r);}
EntityManager::~EntityManager(){shutdown();}
int EntityManager::create_pool(unsigned i,PoolSpec s){if(i>=pools_.size()||s.object_bytes!=entity_pools[i].object_bytes||!pools_[i].configure(s))return allocation_error;return 0;}
int EntityManager::create_root(unsigned bytes){if(root_||bytes!=60)return allocation_error;root_.reset(new(std::nothrow) Entity);if(!root_)return allocation_error;root_->live_=true;return 0;}
int EntityManager::initialize(){
    if(root_ || hits[0].capacity() || hits[1].capacity())return allocation_error;
    for(const auto& pool:pools_)if(pool.capacity())return allocation_error;
    for(unsigned i=0;i<pools_.size();++i)if(create_pool(i,entity_pools[i])<0){shutdown();return allocation_error;}
    if(!hits[0].configure(17)||!hits[1].configure(128)||create_root(60)<0){shutdown();return allocation_error;}
    reset();return 0;
}
bool EntityManager::contains(const Entity* e)const{if(!e)return false;if(e==root_.get())return true;for(const auto& p:pools_)if(p.owns(e))return e->live_;return false;}
bool EntityManager::set_player(Entity* e){if(e&&(!contains(e)||e->id!=0x1000))return false;player_=e;return true;}
void EntityManager::detach(Entity& e){if(!e.parent_)return;auto& p=*e.parent_;if(e.prev_)e.prev_->next_=e.next_;else p.first_=e.next_;if(e.next_)e.next_->prev_=e.prev_;else p.last_=e.prev_;e.parent_=e.prev_=e.next_=nullptr;}
bool EntityManager::reparent(Entity& e,Entity& p){
    if(!contains(&e)||!contains(&p)||&e==root_.get())return false;
    for(auto* a=&p;a;a=a->parent_)if(a==&e)return false; // portable safety guard
    detach(e);e.parent_=&p;e.prev_=p.last_;if(p.last_)p.last_->next_=&e;else p.first_=&e;p.last_=&e;return true;
}
Entity* EntityManager::spawn(std::uint16_t id,Vec2 pos,float angle,Entity* parent,std::uintptr_t arg){
    const auto* t=find_entity_type(id);if(!t||!root_)return nullptr;if(!parent)parent=root_.get();if(!contains(parent))return nullptr;
    auto* e=pools_[t->pool].acquire();if(!e)return nullptr;
    e->id=id;e->category=t->category;e->chara_flags=t->initial_chara_flags;e->local_position=pos;e->local_angle=angle;e->flags=0xC1;
    if(!reparent(*e,*parent)){pools_[t->pool].release(*e);return nullptr;}
    if(hooks_.initialize(*this,*e,arg)<0){destroy(*e);return nullptr;}return e;
}
bool EntityManager::destroy(Entity& e){
    if(!contains(&e)||&e==root_.get())return false;
    EntityPool* owner=nullptr;for(auto& pool:pools_)if(pool.owns(&e)){owner=&pool;break;}if(!owner)return false;
    // Exact original base destructor was not exported. Children-first cleanup is a safe port choice.
    while(e.first_)destroy(*e.first_);
    hooks_.destroy(*this,e);if(player_==&e)player_=nullptr;detach(e);return owner->release(e);
}
void EntityManager::destroy_root(){if(!root_)return;while(root_->first_)destroy(*root_->first_);root_.reset();player_=nullptr;}
void EntityManager::destroy_pool(unsigned i){auto& p=pools_.at(i);while(p.first())destroy(*p.first());p.discard();}
void EntityManager::shutdown(){destroy_root();for(auto& h:hits)h.release();for(unsigned i=0;i<pools_.size();++i)destroy_pool(i);}
unsigned EntityManager::clear_mask(std::uint32_t mask){
    auto m=(mask&0x10000)?0x3F0000u:mask&0x3F0000u;unsigned before=0;
    for(const auto& pool:pools_)before+=pool.count();
    const auto clear=[&](unsigned i){while(auto* e=pools_[i].first())destroy(*e);};
    if(m&0x20000)clear(0);
    if(m&0x40000)clear(3);
    if(m&0x200000)clear(4);
    if(m&0x180000){clear(1);clear(2);}
    unsigned after=0;for(const auto& pool:pools_)after+=pool.count();return before-after;
}
void EntityManager::reset(){flags=7;clear_mask(0x10000);}
bool EntityManager::visit_mask(Entity& e,std::uint32_t mask){if(e.category&mask)hooks_.kill(*this,e);for(auto* child=e.first_;child;){auto* next=child->next_;visit_mask(*child,mask);child=next;}return true;}
void EntityManager::kill_mask(std::uint32_t mask){if(mask&0x180000)mask|=0x180000;if(root_)visit_mask(*root_,mask&0x3F0000);}
void EntityManager::expire(Entity& e){if(!contains(&e)||!e.id)return;if(e.replacement_id){if(e.chara_flags&1)spawn(e.replacement_id,e.local_position,e.local_angle,&e);else spawn(e.replacement_id,e.world_position,e.world_angle);}e.chara_flags&=~2u;e.flags|=2;}
bool EntityManager::for_each_pool(unsigned i,const std::function<bool(Entity&)>& cb){auto& p=pools_.at(i);for(auto* e=p.first();e;e=p.next(*e))if(!cb(*e))return false;return true;}
void EntityManager::update_node(Entity& e,const Entity* matrix_parent){
    if(!(e.flags&0x10)){hooks_.update(*this,e,matrix_parent);e.flags|=0x10;}
    auto* p=(e.category&3)?&e:matrix_parent;
    for(auto* child=e.first_;child;){auto* next=child->next_;if(!(child->flags&0x25))update_node(*child,p);child=next;}
    e.flags|=0x20;
}
void EntityManager::update(){if(flags&1){++tick;if(player_&&!(player_->flags&0x25))update_node(*player_,nullptr);if(root_&&!(root_->flags&0x25))update_node(*root_,nullptr);}if(flags&4)hooks_.collision_pass(*this,player_);}
void EntityManager::draw_node(Entity& e){hooks_.draw(*this,e);for(auto* child=e.first_;child;){auto* next=child->next_;if(!(child->flags&0x49))draw_node(*child);child=next;}}
void EntityManager::draw(){if((flags&2)&&root_&&!(root_->flags&0x49))draw_node(*root_);}
void EntityManager::finish_node(Entity& e){if(e.flags&2){if(&e==root_.get())destroy_root();else destroy(e);return;}hooks_.finish(*this,e);e.flags&=0xFFFFFF4Eu;for(auto* child=e.first_;child;){auto* next=child->next_;finish_node(*child);child=next;}}
void EntityManager::finish_frame(){if(root_)finish_node(*root_);}
int EntityMainServices::create_hit_list(unsigned i,unsigned n){if(i>=manager.hits.size()||!manager.hits[i].configure(n))return allocation_error;return 0;}
}
