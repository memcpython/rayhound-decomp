#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace rh::layout32 {
// Research-only views of observed 32-bit offsets. Pointer words are not native pointers.
// This does not claim the entire original type layout or provide an executable ABI.
using Address=std::uint32_t;
struct Node {
    Address vtable, pool_next, pool_prev;
    std::uint32_t flags, category, unknown20;
    Address parent, first_child, last_child, prev_sibling, next_sibling;
    std::uint8_t byte44;
    std::array<std::uint8_t,15> unknown45;
};
struct MatrixNode {
    Node node;
    float local_x, local_y, world_x, world_y;
    float local_sx, local_sy, world_endpoint_x, world_endpoint_y;
    float local_angle, world_angle;
    float local_matrix[6], world_matrix[6];
};
struct Chara {
    MatrixNode transform;
    std::uint32_t chara_flags;
    std::uint16_t type_id, replacement_id;
};
struct Player {
    Chara base;
    float velocity_x,velocity_y,invulnerability,boost_speed,boost_cooldown;
    std::uint16_t boost_chain,unknown178;
    float flash;
    Address boost_parent; // +184, confirmed by 00403AF0 in original PE
    std::uint16_t boost_serial,capture_serial;
    float capture_cooldown;
    Address callback196; // later called in 00403E00
    Address callback_arg200;
};
struct EnemyCore {
    Chara base;
    std::uint8_t children,previous_children;
    std::uint16_t mode;
    float mode_timer,fire_timer,spawn_delay,flash,rotation_speed,rotation_sign,radius;
    float indicator_x,indicator_y,indicator_angle;
    std::uint32_t indicator_color;
    Address callback,callback_arg;
};
struct EnemyObject {
    Chara base;
    std::array<std::uint8_t,16> unknown156;
    std::uint32_t field172; // constructor zeroes; angle query compares/writes token
    std::uint32_t behavior_state;
    float animation;
    std::uint32_t color;
    float target_angle,target_x,target_y,fire_timer,speed,velocity_x,velocity_y;
};
struct Projectile {
    Chara base;
    float motion_speed,velocity_x,velocity_y;
    std::int16_t trail_alpha;
    std::uint8_t trail_count,trail_head;
    std::uint32_t field172;
    float trail[30][4];
};
struct Effect { Chara base; std::array<std::uint8_t,64> unknown156; };
struct EffectBurst { Chara base; float age,rgba[4]; std::uint8_t unknown176[44]; };
struct EffectText { Chara base; float offset_x,offset_y,screen_x,screen_y,lifetime; std::uint32_t clamp; char text[40]; };
struct EffectSpawn { Chara base; float phase; std::uint32_t color; float expansion,rotation; std::uint8_t unknown172[48]; };
struct EffectPulse { Chara base; float phase,expansion,rotation; std::uint8_t unknown168[52]; };
static_assert(sizeof(EffectBurst)==220 && offsetof(EffectBurst,rgba)==160);
static_assert(sizeof(EffectText)==220 && offsetof(EffectText,text)==180 && offsetof(EffectText,lifetime)==172);
static_assert(sizeof(EffectSpawn)==220 && offsetof(EffectSpawn,rotation)==168);
static_assert(sizeof(EffectPulse)==220 && offsetof(EffectPulse,expansion)==160);
static_assert(sizeof(float)==4);
static_assert(sizeof(Node)==60 && offsetof(Node,flags)==12 && offsetof(Node,category)==16);
static_assert(offsetof(Node,parent)==24 && offsetof(Node,first_child)==28 && offsetof(Node,last_child)==32);
static_assert(offsetof(Node,prev_sibling)==36 && offsetof(Node,next_sibling)==40 && offsetof(Node,byte44)==44);
static_assert(sizeof(MatrixNode)==148 && offsetof(MatrixNode,local_x)==60 && offsetof(MatrixNode,world_x)==68);
static_assert(offsetof(MatrixNode,local_sx)==76 && offsetof(MatrixNode,world_endpoint_x)==84);
static_assert(offsetof(MatrixNode,local_angle)==92 && offsetof(MatrixNode,world_angle)==96);
static_assert(offsetof(MatrixNode,local_matrix)==100 && offsetof(MatrixNode,world_matrix)==124);
static_assert(sizeof(Chara)==156 && offsetof(Chara,chara_flags)==148 && offsetof(Chara,type_id)==152 && offsetof(Chara,replacement_id)==154);
static_assert(sizeof(Player)==204 && offsetof(Player,callback196)==196 && offsetof(Player,callback_arg200)==200);
static_assert(offsetof(Player,velocity_x)==156 && offsetof(Player,invulnerability)==164);
static_assert(offsetof(Player,boost_speed)==168 && offsetof(Player,boost_cooldown)==172);
static_assert(offsetof(Player,boost_chain)==176 && offsetof(Player,flash)==180);
static_assert(offsetof(Player,boost_serial)==188 && offsetof(Player,capture_serial)==190 && offsetof(Player,capture_cooldown)==192);
static_assert(offsetof(EnemyObject,behavior_state)==176 && offsetof(Projectile,motion_speed)==156 && offsetof(Projectile,velocity_x)==160);
static_assert(sizeof(EnemyCore)==212 && sizeof(EnemyObject)==216 && offsetof(EnemyObject,field172)==172);
static_assert(sizeof(Projectile)==656 && offsetof(Projectile,field172)==172 && sizeof(Effect)==220);
static_assert(offsetof(Projectile,trail_alpha)==168 && offsetof(Projectile,trail_count)==170 && offsetof(Projectile,trail_head)==171 && offsetof(Projectile,trail)==176);
static_assert(offsetof(EnemyCore,children)==156 && offsetof(EnemyCore,mode)==158 && offsetof(EnemyCore,rotation_speed)==176 && offsetof(EnemyCore,radius)==184 && offsetof(EnemyCore,callback)==204);
static_assert(offsetof(EnemyObject,animation)==180 && offsetof(EnemyObject,color)==184 && offsetof(EnemyObject,target_angle)==188 && offsetof(EnemyObject,fire_timer)==200 && offsetof(EnemyObject,speed)==204 && offsetof(EnemyObject,velocity_x)==208);
static_assert(std::is_standard_layout_v<Chara>);
}
