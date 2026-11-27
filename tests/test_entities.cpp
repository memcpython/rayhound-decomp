#include "rh/entities.hpp"
#include "rh/entity_layout32.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
using namespace rh;
#define CHECK(x) do { if(!(x))throw std::runtime_error(std::string("check failed: ")+#x+" line "+std::to_string(__LINE__)); } while(false)
struct Hooks : EntityHooks {
    std::vector<std::uint16_t> inits,updates,draws,finishes,destroys,kills;
    std::vector<std::uintptr_t> args;
    std::vector<const Entity*> parents;
    int collision_count=0;
    bool fail=false,spawn_child=false;
    int initialize(EntityManager& m,Entity& e,std::uintptr_t a) override {
        inits.push_back(e.id);args.push_back(a);CHECK(e.parent()!=nullptr);CHECK(e.flags==0xC1);
        if(spawn_child&&e.id==0x2000) {CHECK(m.spawn(0x2001,{2,0},0,&e));return -1;}
        return fail?-1:0;
    }
    void update(EntityManager&,Entity& e,const Entity* p) override {updates.push_back(e.id);parents.push_back(p);if(e.id)e.refresh_transform(p);}
    void draw(EntityManager&,Entity& e) override {draws.push_back(e.id);}
    void finish(EntityManager&,Entity& e) override {finishes.push_back(e.id);}
    void destroy(EntityManager&,Entity& e) override {destroys.push_back(e.id);}
    void kill(EntityManager&,Entity& e) override {kills.push_back(e.id);e.flags|=2;}
    void collision_pass(EntityManager&,Entity*) override {++collision_count;}
};
void test_pool(){
    EntityPool p;CHECK(!p.configure({12,0}));CHECK(p.configure({204,3}));CHECK(!p.configure({204,3}));
    auto* a=p.acquire();auto* b=p.acquire();auto* c=p.acquire();CHECK(a&&b&&c&&!p.acquire());
    CHECK(p.first()==a&&p.next(*a)==b&&p.next(*b)==c&&!p.next(*c));
    auto g=b->generation();CHECK(!p.discard());CHECK(p.release(*b));CHECK(!p.release(*b));CHECK(p.release(*a));
    auto* bb=p.acquire();auto* aa=p.acquire();CHECK(bb==b&&aa==a&&bb->generation()==g+1);
    CHECK(p.first()==c&&p.next(*c)==b&&p.next(*b)==a);
    CHECK(p.release(*a)&&p.release(*b)&&p.release(*c)&&p.count()==0&&p.discard());
}
void test_dispatch(){
    Hooks h;EntityManager m(h);CHECK(m.initialize()==0);CHECK(m.initialize()<0&&m.root());CHECK(m.hits[0].capacity()==17&&m.hits[1].capacity()==128);
    CHECK(!m.spawn(0x2002,{},0)&&!m.spawn(0xFFFF,{},0));
    for(auto& t:entity_types){auto* e=m.spawn(t.id,{3,4},0.25f,nullptr,123);CHECK(e&&e->id==t.id&&e->category==t.category&&e->chara_flags==t.initial_chara_flags);CHECK(e->local_position.x==3&&e->local_position.y==4&&e->local_angle==0.25f&&h.args.back()==123);}
    CHECK(m.pool_count(4)==4&&m.pool_count(0)==1&&!m.spawn(0x1000,{},0));
    for(unsigned i=4;i<512;++i)CHECK(m.spawn(static_cast<std::uint16_t>(0x4000+i%4),{},0));
    CHECK(!m.spawn(0x4003,{},0)&&m.pool_count(4)==512);
    CHECK(m.clear_mask(0)==0&&m.clear_mask(0x200000)==512&&m.pool_count(4)==0);
    CHECK(m.clear_mask(0x10000)==4&&m.root()->first_child()==nullptr);
    h.fail=true;CHECK(!m.spawn(0x1000,{},0)&&m.pool_count(0)==0&&h.destroys.back()==0x1000);h.fail=false;
    h.spawn_child=true;CHECK(!m.spawn(0x2000,{},0));CHECK(m.pool_count(1)==0&&m.pool_count(2)==0);
    CHECK(h.destroys[h.destroys.size()-2]==0x2001&&h.destroys.back()==0x2000);
}
void test_tree(){
    Hooks h;EntityManager m(h);CHECK(m.initialize()==0);auto* p=m.spawn(0x1000,{},0);auto* c=m.spawn(0x2000,{},0);auto* a=m.spawn(0x2001,{},0,c);auto* b=m.spawn(0x2001,{},0,c);CHECK(p&&c&&a&&b);CHECK(m.set_player(p)&&!m.set_player(c));
    CHECK(m.root()->first_child()==p&&p->next_sibling()==c&&c->prev_sibling()==p);CHECK(c->first_child()==a&&c->last_child()==b&&a->next_sibling()==b&&b->prev_sibling()==a);
    CHECK(!m.reparent(*c,*a)&&!m.reparent(*m.root(),*c));CHECK(m.reparent(*a,*p)&&c->first_child()==b&&c->last_child()==b&&p->first_child()==a);
    CHECK(m.reparent(*a,*c)&&c->first_child()==b&&c->last_child()==a);
    CHECK(m.clear_mask(0x80000)==3&&m.pool_count(1)==0&&m.pool_count(2)==0&&m.root()->last_child()==p);
    CHECK(m.destroy(*p)&&m.player()==nullptr&&m.root()->first_child()==nullptr);
}
void test_frame(){
    Hooks h;EntityManager m(h);CHECK(m.initialize()==0);auto* p=m.spawn(0x1000,{10,20},0);auto* c=m.spawn(0x2000,{2,3},0);auto* a=m.spawn(0x2001,{4,5},0,c);CHECK(m.set_player(p));
    m.update();m.draw();CHECK(h.updates.empty()&&h.draws.empty()&&m.tick==1&&h.collision_count==1);
    m.finish_frame();CHECK(h.finishes==std::vector<std::uint16_t>({0,0x1000,0x2000,0x2001}));CHECK(p->flags==0x40);
    m.update();CHECK(h.updates==std::vector<std::uint16_t>({0x1000,0,0x2000,0x2001}));CHECK(h.parents.back()==c&&a->world_position.x==6&&a->world_position.y==8);
    m.update();CHECK(h.updates.size()==4);m.draw();CHECK(h.draws==std::vector<std::uint16_t>({0,0x1000,0x2000,0x2001}));
    m.kill_mask(0x80000);CHECK(h.kills==std::vector<std::uint16_t>({0x2000,0x2001})&&m.pool_count(2)==1);
    m.finish_frame();CHECK(m.pool_count(1)==0&&m.pool_count(2)==0&&m.pool_count(0)==1);
    m.flags=0;auto tick=m.tick;auto updates=h.updates.size();auto collisions=h.collision_count;auto draws=h.draws.size();m.update();m.draw();CHECK(m.tick==tick&&h.updates.size()==updates&&h.collision_count==collisions&&h.draws.size()==draws);
}
void test_expire(){
    Hooks h;EntityManager m(h);CHECK(m.initialize()==0);auto* e=m.spawn(0x3000,{},0);e->world_position={7,8};e->world_angle=0.5f;e->replacement_id=0x4000;e->chara_flags=2;
    m.expire(*e);CHECK((e->flags&2)&&!(e->chara_flags&2)&&m.pool_count(4)==1);auto* fx=m.pool(4).first();CHECK(fx->local_position.x==7&&fx->local_position.y==8&&fx->local_angle==0.5f&&fx->parent()==m.root());m.finish_frame();CHECK(m.pool_count(3)==0&&m.pool_count(4)==1);
    auto* x=m.spawn(0x3000,{3,5},0.25f);x->replacement_id=0x4001;x->chara_flags=3;m.expire(*x);CHECK(x->first_child()&&x->first_child()->local_angle==0.25f&&x->first_child()->local_position.y==5);
    // Attached replacement lifetime cannot be verified from missing destructor; only creation is asserted.
}
void test_transform(){
    Entity p,q;constexpr float pi=3.14159265358979323846f;p.flags=q.flags=0x80;p.local_position={10,20};p.local_angle=pi/2;p.local_scale={2,3};CHECK(p.refresh_transform(nullptr));
    CHECK(std::abs(p.world_matrix.b-2)<1e-5f&&std::abs(p.world_matrix.c+3)<1e-5f&&p.world_endpoint.x==2&&p.world_endpoint.y==3);
    q.local_position={4,5};q.local_angle=pi/2;CHECK(q.refresh_transform(&p));CHECK(std::abs(q.world_position.x+5)<1e-5f&&std::abs(q.world_position.y-28)<1e-5f&&std::abs(q.world_angle-pi)<1e-5f);
    q.flags=0;p.flags=0;CHECK(!q.refresh_transform(&p));p.flags=0x80;p.world_matrix.x=11;CHECK(q.refresh_transform(&p)&&std::abs(q.world_position.x+4)<1e-5f);
    Affine2 a{1,2,3,4,5,6};scale(a,2,3);CHECK(a.a==2&&a.b==6&&a.c==6&&a.d==12&&a.x==10&&a.y==18);
}
void test_hit_list(){
    HitList l;CHECK(l.configure(2)&&!l.configure(2));CHECK(l.append({{0,0},5,25,nullptr}));CHECK(l.append({{3,4},1,1,nullptr}));CHECK(!l.append({}));int n=0;
    CHECK(l.query_point({3,4},[&](Vec2 p,Vec2 d,const HitEntry& e){++n;CHECK(p.x==3);CHECK(d.x==p.x-e.position.x);return true;}));CHECK(n==2);
    n=0;CHECK(l.query_radius({0,0},5,[&](Vec2,Vec2,const HitEntry&){++n;return false;}));CHECK(n==1);n=0;
    CHECK(l.query_radius({0,0},5,[&](Vec2,Vec2,const HitEntry&){++n;return true;}));CHECK(n==2);CHECK(!l.query_point({100,100},[](Vec2,Vec2,const HitEntry&){return true;}));
    l.reset();CHECK(l.count()==0&&l.capacity()==2);l.release();CHECK(l.capacity()==0);
}
struct Bridge : EntityMainServices {
    explicit Bridge(EntityManager& m):EntityMainServices(m){}
    int linked=0,scene=0,overlay=0;
    void link_hit_lists() override {++linked;}
    void update_scene_transform() override {++scene;}
    void draw_scene_overlay(unsigned p) override {CHECK(p==10);++overlay;}
};
void test_bridge(){
    Hooks h;EntityManager m(h);Bridge bridge(m);CHECK(initialize_entity_manager(bridge)==0&&bridge.linked==1);
    CHECK(m.root()&&m.pool(3).capacity()==256);CHECK(m.spawn(0x3000,{},0));bridge.finish_entities();bridge.update_entities();bridge.draw_entities();CHECK(h.updates.size()==2&&h.draws.size()==2);
    CHECK(m.hits[0].append({}));bridge.reset_hit_counts();CHECK(m.hits[0].count()==0);bridge.destroy_entity_root_if_present();CHECK(m.pool_count(3)==0&&!m.root());
    bridge.destroy_hit_list(0);bridge.destroy_hit_list(1);for(unsigned i=0;i<5;++i)bridge.destroy_pool(i);CHECK(m.pool(3).capacity()==0&&m.hits[0].capacity()==0);
}
void test_iteration(){
    Hooks h;EntityManager m(h);CHECK(m.initialize()==0);auto* a=m.spawn(0x4002,{},0);auto* b=m.spawn(0x4000,{},0);auto* c=m.spawn(0x4001,{},0);std::vector<Entity*> v;
    CHECK(!m.for_each_pool(4,[&](Entity& e){v.push_back(&e);return &e!=b;}));CHECK(v==std::vector<Entity*>({a,b}));v.clear();CHECK(m.for_each_pool(4,[&](Entity& e){v.push_back(&e);return true;}));CHECK(v==std::vector<Entity*>({a,b,c}));
}
void test_full_capacity(){
    Hooks h;EntityManager m(h);CHECK(m.initialize()==0);
    const std::array<std::uint16_t,5> ids{0x1000,0x2000,0x2001,0x3000,0x4000};
    unsigned total=0;
    for(unsigned i=0;i<ids.size();++i){
        for(unsigned j=0;j<entity_pools[i].count;++j){CHECK(m.spawn(ids[i],{},0));++total;}
        CHECK(m.pool_count(i)==entity_pools[i].count&&!m.spawn(ids[i],{},0));
    }
    CHECK(total==913);m.finish_frame();m.update();m.draw();
    CHECK(h.updates.size()==914&&h.draws.size()==914);
    CHECK(m.clear_mask(0x10000)==913&&m.root()->first_child()==nullptr);
    CHECK(h.destroys.size()==913&&h.destroys.front()==0x1000&&h.destroys[1]==0x3000);
    CHECK(h.destroys[257]==0x4000&&h.destroys[769]==0x2000&&h.destroys[785]==0x2001);
    for(unsigned i=0;i<ids.size();++i)CHECK(m.pool_count(i)==0&&m.spawn(ids[i],{},0));
    m.shutdown();CHECK(!m.root());CHECK(m.initialize()==0);m.shutdown();
}
int main(){try{test_pool();test_dispatch();test_tree();test_frame();test_expire();test_transform();test_hit_list();test_bridge();test_iteration();test_full_capacity();std::cout<<"Entities: 10 test groups passed\n";return 0;}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
