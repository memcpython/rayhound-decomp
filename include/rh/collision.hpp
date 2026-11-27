#pragma once
#include "rh/effects.hpp"
namespace rh {
// 0040A1A0 / 0040A1C0 / 0040A2B0. Two separate FIFO tables of four entries.
class ComboTracker {
public:
    void reset(){*this={};}
    unsigned next_exponent(std::uint32_t token);
private:
    struct Entry { std::uint32_t key=0; unsigned count=0; };
    std::array<std::array<Entry,4>,2> entries_{};
    std::array<unsigned,2> cursor_{};
};
struct ScoreAward { int base=0,multiplier=1,total=0; };
class ScoreLedger {
public:
    ComboTracker combos;
    std::int64_t points=0; unsigned defeated=0;
    void reset(){*this={};}
    ScoreAward award(int base,std::uint32_t token);
};
struct CollisionSettings {
    bool score_popups=false; // caller supplies original byte_45DC12 >= 50 condition
    int enemy_base_score=100; // binary-confirmed vtable +44 -> 00404450
    std::uint32_t clock_ticks=0; // original dword_45E0B0, NOT entity manager tick
};
// Opt-in wrapper around PlayerHooks, replacing their old delegated collision pass.
// 004035F0 and 00403AF0 verified in original PE disassembly.
class CollisionHooks final: public EntityHooks {
public:
    CollisionHooks(PlayerHooks& p,CombatHooks& c,PlayerServices& ps,CombatServices& cs)
      :player_(p),combat_(c),player_services_(ps),combat_services_(cs){}
    ScoreLedger score;
    CollisionSettings settings;
    int initialize(EntityManager&,Entity&,std::uintptr_t) override;
    void update(EntityManager&,Entity&,const Entity*) override;
    void draw(EntityManager&,Entity&) override;
    void finish(EntityManager&,Entity&) override;
    void destroy(EntityManager&,Entity&) override;
    void kill(EntityManager&,Entity&) override;
    void collision_pass(EntityManager&,Entity*) override;
    // Explicit entry points for recovered impact callbacks, independent of inferred routing.
    bool enemy_impact(EntityManager&,Entity& shot,const HitEntry&); // 004032D0
    bool friendly_list_impact(EntityManager&,Entity& shot,const HitEntry&); // 00403550
private:
    void defeat(EntityManager&,Entity&,const Entity&);
    void boost_pass(EntityManager&,Entity&);
    PlayerHooks& player_; CombatHooks& combat_;
    PlayerServices& player_services_; CombatServices& combat_services_;
};
}
