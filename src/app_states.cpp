#include "rh/app_states.hpp"
#include <algorithm>
namespace rh {
namespace {
constexpr int allocation_error=-2147483646;
std::int16_t normalize(std::int16_t v, int lo, int hi) {
    return static_cast<std::int16_t>(std::clamp(int(v)-int(v)%10,lo,hi));
}
}
void normalize_options(Options& o){
    o.volume0=normalize(o.volume0,0,100);
    o.volume1=normalize(o.volume1,0,100);
    o.radius_setting=normalize(o.radius_setting,10,320);
}
AppliedOptions apply_options(Options& o, std::uint32_t& flags, OptionServices& s) {
    normalize_options(o);
    s.set_group_volume(2,static_cast<float>(double(o.volume0)*0.0099999998));
    const auto v=static_cast<float>(double(o.volume1)*0.0099999998);
    s.set_group_volume(0,v); s.set_group_volume(1,v);
    flags=o.flag0 ? flags|1u : flags&~1u;
    flags=o.flag1 ? flags|2u : flags&~2u;
    return {float(o.radius_setting),o.byte10,o.byte11};
}
int SoundBank::poll(SoundServices& s) {
    if (state_==1) {
        if (s.sound_loader_busy()) return 1;
        state_=-1;
        return s.sound_loader_status();
    }
    if (state_!=0) return 0;
    constexpr std::array<std::array<unsigned,2>,3> args{{{2,0},{8,8},{2,0}}};
    for (unsigned i=0;i<args.size();++i) {
        int result=s.initialize_group(i,args[i][0],args[i][1]);
        if (result<0) return result;
    }
    for (unsigned i=0;i<sound_files.size();++i) {
        handles_[i]=s.queue_sound(sound_files[i]);
        if (!handles_[i]) return allocation_error;
    }
    state_=1;
    return 1;
}
void SoundBank::release(SoundServices& s) {
    for (unsigned i=0;i<3;++i) s.release_group(i);
    for (auto& h:handles_) if (h) { s.release_sound(h); h=0; }
    state_=0;
}
int CProcInit::enter(ProcessController& p) { parent_=&p; return 0; }
void CProcInit::fail() { parent_->phase=6; parent_->phase_aux=0; }
void CProcInit::update() { // 00402760: fallthroughs are intentional, not one stage per frame.
    if (!parent_) return;
    switch (parent_->phase) {
    case 0: ++parent_->phase; [[fallthrough]];
    case 1: {
        const int r=info_.poll(s_);
        if (r==1) return;
        if (r<0) { fail(); return; }
        ++parent_->phase;
    } [[fallthrough]];
    case 2:
        for (unsigned i=0;i<startup_fonts.size();++i) {
            const auto& f=startup_fonts[i];
            if (s_.initialize_font(i,f,info_.textures()[f.texture_index])<0) { fail(); return; }
            if (i==0) s_.select_error_font(true);
        }
        ++parent_->phase;
        [[fallthrough]];
    case 3: {
        const int r=sounds_.poll(s_);
        if (r==1) return;
        if (r<0) { fail(); return; }
        ++parent_->phase;
    } [[fallthrough]];
    case 4:
        for (const auto& m:startup_menus) s_.configure_menu(m);
        ++parent_->phase;
        [[fallthrough]];
    case 5:
        s_.apply_option_fields(apply_options(s_.loaded_options(),flags_,s_));
        parent_->request(1);
        break;
    default: break;
    }
}
int CProcFinal::enter(ProcessController& p) { parent_=&p; return 0; }
void CProcFinal::update() { // 00402680
    if (!parent_) return;
    switch (parent_->phase) {
    case 0: s_.cancel_loader(); ++parent_->phase; [[fallthrough]];
    case 1:
        if (s_.loader_busy()) return;
        ++parent_->phase;
        [[fallthrough]];
    case 2:
        sounds_.release(s_);
        s_.select_error_font(false);
        for (unsigned i=0;i<startup_fonts.size();++i) s_.clear_font_texture(i);
        info_.release(s_);
        ++parent_->phase;
        [[fallthrough]];
    case 3:
        if (!s_.resources_pending()) ++parent_->phase;
        break; // Original does not request termination on this frame.
    case 4: parent_->request(ProcessController::invalid); break;
    default: break;
    }
}
int initialize_entity_manager(MainServices& s) {
    for (unsigned i=0;i<entity_pools.size();++i) {
        const int r=s.create_pool(i,entity_pools[i]); if (r<0) return r;
    }
    int r=s.create_hit_list(0,17); if (r<0) return r;
    r=s.create_hit_list(1,128); if (r<0) return r;
    s.link_hit_lists();
    r=s.create_entity_root(60); if (r<0) return r;
    s.reset_entity_manager();
    return 0;
}
int CProcMain::enter(ProcessController& p) {
    parent_=&p;
    const int r=initialize_entity_manager(s_);
    if (r<0) return r;
    nested_.configure(std::vector<Process*>(slots_.begin(),slots_.end()));
    nested_.request(0);
    return 0;
}
void CProcMain::leave() {
    nested_.shutdown();
    // 00403080(0) has no selected mask bits, hence no pool clear operation.
    s_.destroy_entity_root_if_present();
    s_.destroy_hit_list(0); s_.destroy_hit_list(1);
    for (unsigned i=0;i<entity_pools.size();++i) s_.destroy_pool(i);
}
void CProcMain::update() {
    nested_.update(); // original ignores return value
    if (!(flags_&0x80000u)) { s_.update_scene_transform(); s_.update_entities(); }
    if (!nested_.running() && parent_) parent_->request(2);
}
void CProcMain::draw() {
    nested_.draw(); s_.draw_entities(); s_.draw_scene_overlay(10);
}
void CProcMain::finish_frame() {
    nested_.finish_frame(); s_.finish_entities(); s_.reset_hit_counts();
}
}
