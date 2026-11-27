#pragma once
#include "rh/app_info.hpp"
#include "rh/process.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>
namespace rh {
// Semantic field names, not an original x86 ABI.
struct FontSpec {
    unsigned texture_index, x, y, width, height, columns;
    std::uint16_t first, last;
    unsigned option;
};
inline constexpr std::array<FontSpec,5> startup_fonts{{
    {1,0,192,6,12,21,32,126,0}, {1,128,192,10,6,8,32,95,0},
    {0,0,0,16,10,16,32,126,0}, {0,0,64,32,24,8,32,95,0},
    {1,0,0,64,48,4,48,57,0}
}};
struct MenuSpec { unsigned id, font_index; float x, y; bool shared_table; };
inline constexpr std::array<MenuSpec,4> startup_menus{{
    {4,2,0,11,true}, {5,2,0,11,true}, {6,2,0,11,true}, {7,2,-120,11,false}
}};
struct Options {
    std::int16_t volume0=90, volume1=90, radius_setting=70;
    std::uint16_t unknown6=0;
    std::uint8_t flag0=1, flag1=1, byte10=255, byte11=255;
};
struct OptionServices {
    virtual ~OptionServices() = default;
    virtual void set_group_volume(unsigned group, float volume) = 0;
};
struct AppliedOptions { float radius_setting=70; std::uint8_t byte10=255, byte11=255; };
// 0040B910; group0/1/2 names are deliberately neutral.
void normalize_options(Options&);
AppliedOptions apply_options(Options&, std::uint32_t& app_flags, OptionServices&);
inline constexpr std::array<std::string_view,10> sound_files{{
    "sy_push.ogg", "sy_sel.ogg", "gm_bomb_em1.ogg", "gm_bomb_em2.ogg", "gm_bomb_pl.ogg",
    "gm_boost.ogg", "gm_capture.ogg", "gm_fire_em.ogg", "gm_generate.ogg", "gm_strike.ogg"
}};
struct SoundServices {
    virtual ~SoundServices() = default;
    virtual int initialize_group(unsigned group, unsigned a, unsigned b) = 0;
    virtual std::uintptr_t queue_sound(std::string_view) = 0;
    virtual bool sound_loader_busy() const = 0;
    virtual int sound_loader_status() const = 0;
    virtual void release_group(unsigned group) = 0;
    virtual void release_sound(std::uintptr_t) = 0;
};
class SoundBank {
public:
    int poll(SoundServices&); // 0040B770
    void release(SoundServices&); // 0040B630
    int state() const { return state_; }
    const auto& handles() const { return handles_; }
private:
    int state_=0;
    std::array<std::uintptr_t,10> handles_{};
};
struct LifecycleServices : AssetServices, SoundServices, OptionServices {
    virtual int initialize_font(unsigned index, const FontSpec&, std::uintptr_t texture) = 0;
    virtual void select_error_font(bool available) = 0;
    virtual void clear_font_texture(unsigned index) = 0;
    virtual void configure_menu(const MenuSpec&) = 0;
    virtual void cancel_loader() = 0;
    virtual bool resources_pending() const = 0; // original dword_45E0EC
    virtual Options& loaded_options() = 0;
    virtual void apply_option_fields(const AppliedOptions&) = 0;
    // Draw packet creation/submit and text formatting remain rendering backend work.
    virtual void draw_error_screen() = 0;
};
struct PassiveProcess : Process {
    int enter(ProcessController&) override { return 0; }
    void leave() override {}
    void update() override {}
    void draw() override {}
    void finish_frame() override {}
};
class CProcInit final : public PassiveProcess {
public:
    CProcInit(LifecycleServices& s, AppInfo& info, SoundBank& sounds, std::uint32_t& flags)
        : s_(s), info_(info), sounds_(sounds), flags_(flags) {}
    int enter(ProcessController&) override;
    void update() override;
private:
    void fail();
    LifecycleServices& s_; AppInfo& info_; SoundBank& sounds_; std::uint32_t& flags_;
    ProcessController* parent_=nullptr;
};
class CProcFinal final : public PassiveProcess {
public:
    CProcFinal(LifecycleServices& s, AppInfo& info, SoundBank& sounds) : s_(s), info_(info), sounds_(sounds) {}
    int enter(ProcessController&) override;
    void update() override;
private:
    LifecycleServices& s_; AppInfo& info_; SoundBank& sounds_; ProcessController* parent_=nullptr;
};
class CProcError final : public PassiveProcess {
public:
    explicit CProcError(LifecycleServices& s) : s_(s) {}
    void draw() override { s_.draw_error_screen(); } // 00402520, delegated
private: LifecycleServices& s_;
};
// 00403410: exact observed allocation specifications; semantic labels.
struct PoolSpec { unsigned object_bytes, count; };
inline constexpr std::array<PoolSpec,5> entity_pools{{{204,1},{212,16},{216,128},{656,256},{220,512}}};
struct MainServices {
    virtual ~MainServices() = default;
    virtual int create_pool(unsigned index, PoolSpec) = 0;
    virtual int create_hit_list(unsigned index, unsigned capacity) = 0;
    virtual void link_hit_lists() = 0;
    virtual int create_entity_root(unsigned bytes) = 0;
    virtual void reset_entity_manager() = 0;
    virtual void destroy_entity_root_if_present() = 0;
    virtual void destroy_hit_list(unsigned index) = 0;
    virtual void destroy_pool(unsigned index) = 0;
    virtual void update_scene_transform() = 0; // 00412310 with original global delta
    virtual void update_entities() = 0;
    virtual void draw_entities() = 0;
    virtual void draw_scene_overlay(unsigned packet_id) = 0;
    virtual void finish_entities() = 0;
    virtual void reset_hit_counts() = 0;
};
int initialize_entity_manager(MainServices&); // 00403410
class CProcMain final : public Process {
public:
    // PE table 0044C25C and title dispatch verify slots: title, demo, replay, option, game, null.
    CProcMain(MainServices& s, Process& null_process, std::array<Process*,6> slots, std::uint32_t& flags)
        : s_(s), nested_(null_process), slots_(slots), flags_(flags) {}
    int enter(ProcessController&) override;
    void leave() override;
    void update() override;
    void draw() override;
    void finish_frame() override;
    ProcessController& nested() { return nested_; }
private:
    MainServices& s_; ProcessController nested_; std::array<Process*,6> slots_; std::uint32_t& flags_;
    ProcessController* parent_=nullptr;
};
}
