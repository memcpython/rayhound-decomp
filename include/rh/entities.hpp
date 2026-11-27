#pragma once
#include "rh/app_states.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string_view>
#include <vector>

namespace rh {
struct Vec2 { float x=0, y=0; };
struct Affine2 { float a=1,b=0,c=0,d=1,x=0,y=0; };
Affine2 compose(Affine2 parent, Affine2 local); // 004045B0
Affine2 rotate(Affine2 value, float radians); // 00404660
void scale(Affine2&, float x, float y); // 004046D0
// Original x86 storage sizes, not sizeof(native C++ objects).
struct EntityType {
    std::uint16_t id;
    unsigned pool, bytes;
    std::uint32_t category, constructor, vtable, initial_chara_flags;
    std::string_view name;
};
inline constexpr std::array<EntityType,8> entity_types{{
    {0x1000,0,204,0x30001,0x403790,0x441634,0,"CChPlayer"},
    {0x2000,1,212,0x90001,0x4047B0,0x4416C0,0,"CEmCore"},
    {0x2001,2,216,0x110001,0x404460,0x441680,2,"CEmObj"},
    {0x3000,3,656,0x50001,0x405D50,0x441798,0,"CChShot"},
    {0x4000,4,220,0x210001,0x406550,0x44180C,0,"CEffBase/4000"},
    {0x4001,4,220,0x210001,0x406DC0,0x4418E4,0,"CEffBase/4001"},
    {0x4002,4,220,0x210001,0x4067A0,0x441848,0,"CEffBase/4002"},
    {0x4003,4,220,0x210001,0x406A90,0x441890,0,"CEffBase/4003"}
}};
const EntityType* find_entity_type(std::uint16_t id);
// Native gameplay storage. These are semantic fields, not the original x86 ABI.
struct TrailPair { Vec2 left{},right{}; };
struct ProjectileState {
    std::int16_t alpha=255;
    std::uint8_t count=0,head=29;
    std::array<TrailPair,30> trail{};
};
struct EnemyCoreState {
    std::uint8_t children=0,previous_children=0;
    std::uint16_t mode=0;
    float mode_timer=0,fire_timer=0,spawn_delay=1.5f,flash=0,rotation_speed=0,rotation_sign=0,radius=0;
    Vec2 indicator_position{};
    float indicator_angle=0;
    std::uint32_t indicator_color=0;
    std::uint32_t callback_arg=0; // original +208; callback itself delegated
};
struct EnemyObjectState {
    float animation=0;
    std::uint32_t color=0x00FFFFFF;
    float target_angle=0;
    Vec2 target_position{};
    float fire_timer=-1;
    bool counted_in_core=false;
};
// semantic effect storage, independent of original x86 layout.
struct EffectState {
    float age=0, expansion=0, rotation=0, lifetime=0;
    std::array<float,4> rgba{{1,1,1,1}};
    std::uint32_t color=0;
    Vec2 text_offset{},text_position{};
    bool clamp_text=true;
    std::array<char,40> text{};
};
struct Entity {
    std::uint16_t id=0, replacement_id=0; // original +152,+154
    std::uint32_t flags=1, category=0, chara_flags=0; // +12,+16,+148
    Vec2 local_position{}, world_position{}, local_scale{1,1}, world_endpoint{1,1};
    float local_angle=0, world_angle=0;
    Affine2 local_matrix{}, world_matrix{};
    // shared interaction fields for enemies/projectiles, not original ABI.
    // token +172 for both; enemy state +176; projectile speed +156, velocity +160/+164.
    std::uint32_t interaction_token=0, behavior_state=0;
    float motion_speed=0;
    Vec2 motion_velocity{};
    ProjectileState projectile{};
    EnemyCoreState enemy_core{};
    EnemyObjectState enemy_object{};
    EffectState effect{};
    // Native pointer accessors; original parent/first/last/prev/next offsets 24..40.
    Entity* parent() const { return parent_; }
    Entity* first_child() const { return first_; }
    Entity* last_child() const { return last_; }
    Entity* next_sibling() const { return next_; }
    Entity* prev_sibling() const { return prev_; }
    bool active() const { return live_; }
    std::uint32_t generation() const { return generation_; }
    // Corresponds to 004126D0. Call from the derived update when appropriate.
    bool refresh_transform(const Entity* matrix_parent);
private:
    friend class EntityPool;
    friend class EntityManager;
    Entity* parent_=nullptr; Entity* first_=nullptr; Entity* last_=nullptr;
    Entity* prev_=nullptr; Entity* next_=nullptr;
    Entity* pool_prev_=nullptr; Entity* pool_next_=nullptr;
    bool live_=false; std::uint32_t generation_=0;
};
// Storage is preallocated; native objects are NOT original x86 byte layouts.
// Original fixed-pool free list is FIFO, active list is allocation ordered.
class EntityPool {
public:
    EntityPool()=default;
    EntityPool(const EntityPool&)=delete;
    EntityPool& operator=(const EntityPool&)=delete;
    bool configure(PoolSpec);
    Entity* acquire();
    bool release(Entity&);
    bool owns(const Entity*) const;
    Entity* first() const { return active_head_; }
    Entity* next(const Entity& e) const { return e.pool_next_; }
    unsigned count() const { return count_; }
    unsigned capacity() const { return spec_.count; }
    PoolSpec spec() const { return spec_; }
    bool discard(); // only empty pools
private:
    PoolSpec spec_{};
    std::unique_ptr<Entity[]> slots_;
    Entity *free_head_=nullptr,*free_tail_=nullptr,*active_head_=nullptr,*active_tail_=nullptr;
    unsigned count_=0;
};
struct HitEntry { Vec2 position; float radius; float radius_squared; Entity* owner; };
class HitList {
public:
    bool configure(unsigned capacity);
    void release();
    void reset() { count_=0; }
    bool append(HitEntry);
    unsigned count() const { return count_; }
    unsigned capacity() const { return static_cast<unsigned>(entries_.size()); }
    const HitEntry& at(unsigned i) const;
    using Visitor=std::function<bool(Vec2 query,Vec2 difference,const HitEntry&)>;
    bool query_point(Vec2, const Visitor&) const; // 0040D550
    bool query_radius(Vec2, float, const Visitor&) const; // 0040D5F0; query radius only
private:
    bool query(Vec2, const Visitor&, bool use_query_radius,float squared) const;
    std::vector<HitEntry> entries_;
    unsigned count_=0;
};
class EntityManager;
// Real gameplay callbacks are intentionally not supplied yet. Implementations must not throw,
// destroy/reparent entities during traversal, or mutate structural links. Spawning and marking
// entities for deferred deletion are allowed during update/initialize. No mutations in destroy.
struct EntityHooks {
    virtual ~EntityHooks()=default;
    virtual int initialize(EntityManager&,Entity&,std::uintptr_t init_argument)=0; // vtable +28
    virtual void update(EntityManager&,Entity&,const Entity* matrix_parent)=0; // +8
    virtual void draw(EntityManager&,Entity&)=0; // +12
    virtual void finish(EntityManager&,Entity&)=0; // +16
    virtual void destroy(EntityManager&,Entity&)=0; // +4, before recycle
    virtual void kill(EntityManager&,Entity&)=0; // +36, type-specific
    virtual void collision_pass(EntityManager&,Entity* player)=0; // 00403640 unresolved callbacks
};
class EntityManager {
public:
    explicit EntityManager(EntityHooks& h):hooks_(h) {}
    EntityManager(const EntityManager&)=delete;
    EntityManager& operator=(const EntityManager&)=delete;
    ~EntityManager();
    int create_pool(unsigned,PoolSpec);
    int create_root(unsigned original_bytes);
    int initialize(); // standalone setup matching 00403410
    void destroy_root();
    void destroy_pool(unsigned);
    void shutdown();
    void reset(); // 00403240
    Entity* root() { return root_.get(); }
    Entity* player() const { return player_; }
    bool set_player(Entity*); // original player global is explicitly set by game code
    Entity* spawn(std::uint16_t,Vec2 position,float angle,Entity* parent=nullptr,std::uintptr_t arg=0);
    bool reparent(Entity&,Entity&);
    bool destroy(Entity&);
    unsigned clear_mask(std::uint32_t); // 00403080; returns total for this semantic API
    void kill_mask(std::uint32_t); // 00403280
    void expire(Entity&); // 00402C90: optional effect/replacement and deferred delete
    unsigned pool_count(unsigned i) const { return pools_.at(i).count(); }
    const EntityPool& pool(unsigned i) const { return pools_.at(i); }
    bool for_each_pool(unsigned, const std::function<bool(Entity&)>&);
    void update(); // 00403640
    void draw(); // 00403530
    void finish_frame(); // 004125C0 (root traversal)
    std::uint32_t flags=7, tick=0;
    std::array<HitList,2> hits;
private:
    bool contains(const Entity*) const;
    void detach(Entity&);
    void update_node(Entity&,const Entity*);
    void draw_node(Entity&);
    void finish_node(Entity&);
    bool visit_mask(Entity&,std::uint32_t);
    EntityHooks& hooks_;
    std::array<EntityPool,5> pools_;
    std::unique_ptr<Entity> root_;
    Entity* player_=nullptr;
};
// Main-services bridge. Actual scene transform, hit-list link semantics and overlay
// remain required overrides (MainServices). No fabricated game backend.
class EntityMainServices : public MainServices {
public:
    explicit EntityMainServices(EntityManager& m):manager(m) {}
    int create_pool(unsigned i,PoolSpec s) override { return manager.create_pool(i,s); }
    int create_hit_list(unsigned i,unsigned n) override;
    int create_entity_root(unsigned n) override { return manager.create_root(n); }
    void reset_entity_manager() override { manager.reset(); }
    void destroy_entity_root_if_present() override { manager.destroy_root(); }
    void destroy_hit_list(unsigned i) override { manager.hits.at(i).release(); }
    void destroy_pool(unsigned i) override { manager.destroy_pool(i); }
    void update_entities() override { manager.update(); }
    void draw_entities() override { manager.draw(); }
    void finish_entities() override { manager.finish_frame(); }
    void reset_hit_counts() override { for(auto& h:manager.hits) h.reset(); }
protected:
    EntityManager& manager;
};
}
