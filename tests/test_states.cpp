#include "rh/app_states.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
using namespace rh;
#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("check failed: ")+ #x + " line " + std::to_string(__LINE__)); } while(false)
struct FakeLifecycle : LifecycleServices {
    std::vector<std::string> log;
    Options options;
    bool busy=true, pending=true;
    int status=0, font_fail=-1, group_fail=-1, sound_fail=-1;
    unsigned next_texture=0, next_sound=0;
    std::vector<std::pair<unsigned,float>> volumes;
    AppliedOptions applied;
    std::uintptr_t queue_texture(std::string_view f) override { log.emplace_back(f); return ++next_texture; }
    bool loader_busy() const override { return busy; }
    int loader_status() const override { return status; }
    int initialize_patterns() override { log.emplace_back("patterns"); return 0; }
    int initialize_save_data() override { log.emplace_back("save.init"); return 0; }
    void load_save_data() override { log.emplace_back("save.load"); }
    void release_texture(std::uintptr_t h) override { log.push_back("texture.release."+std::to_string(h)); }
    void release_patterns() override { log.emplace_back("patterns.release"); }
    void release_save_data() override { log.emplace_back("save.release"); }
    int initialize_group(unsigned i,unsigned a,unsigned b) override {
        CHECK(i<3); CHECK((i==1 && a==8 && b==8)||(i!=1 && a==2 && b==0));
        log.push_back("group."+std::to_string(i)); return int(i)==group_fail?-2:0;
    }
    std::uintptr_t queue_sound(std::string_view f) override {
        log.emplace_back(f); auto i=next_sound++; return int(i)==sound_fail?0:i+101;
    }
    bool sound_loader_busy() const override { return busy; }
    int sound_loader_status() const override { return status; }
    void release_group(unsigned i) override { log.push_back("group.release."+std::to_string(i)); }
    void release_sound(std::uintptr_t i) override { log.push_back("sound.release."+std::to_string(i)); }
    void set_group_volume(unsigned i,float v) override { volumes.emplace_back(i,v); log.push_back("volume."+std::to_string(i)); }
    int initialize_font(unsigned i,const FontSpec& f,std::uintptr_t texture) override {
        CHECK(texture==f.texture_index+1); CHECK(f.first<=f.last); CHECK(i<5);
        log.push_back("font."+std::to_string(i)); return int(i)==font_fail?-3:0;
    }
    void select_error_font(bool on) override { log.push_back(on?"errorfont.on":"errorfont.off"); }
    void clear_font_texture(unsigned i) override { log.push_back("font.release."+std::to_string(i)); }
    void configure_menu(const MenuSpec& m) override { CHECK(m.font_index==2); log.push_back("menu."+std::to_string(m.id)); }
    void cancel_loader() override { log.emplace_back("cancel"); }
    bool resources_pending() const override { return pending; }
    Options& loaded_options() override { return options; }
    void apply_option_fields(const AppliedOptions& a) override { applied=a; log.emplace_back("options"); }
    void draw_error_screen() override { log.emplace_back("error.draw"); }
};
void test_options() {
    FakeLifecycle s; Options o; std::uint32_t flags=0x80004u;
    o.volume0=-19; o.volume1=109; o.radius_setting=32767; o.flag0=0; o.flag1=3; o.byte10=7; o.byte11=8;
    auto a=apply_options(o,flags,s);
    CHECK(o.volume0==0 && o.volume1==100 && o.radius_setting==320);
    CHECK(flags==0x80006u); CHECK(a.radius_setting==320 && a.byte10==7 && a.byte11==8);
    CHECK(s.volumes.size()==3 && s.volumes[0].first==2 && s.volumes[0].second==0);
    CHECK(s.volumes[1].first==0 && s.volumes[2].first==1 && std::abs(s.volumes[1].second-1)<1e-6f);
    o.volume0=97; o.volume1=9; o.radius_setting=-1; o.flag0=1; o.flag1=0;
    a=apply_options(o,flags,s); CHECK(o.volume0==90 && o.volume1==0 && a.radius_setting==10 && flags==0x80005u);
}
void test_sound() {
    FakeLifecycle s; SoundBank bank;
    CHECK(bank.poll(s)==1 && bank.state()==1 && s.log.size()==13);
    for (unsigned i=0;i<sound_files.size();++i) CHECK(s.log[i+3]==sound_files[i]);
    CHECK(bank.poll(s)==1 && s.log.size()==13);
    s.busy=false; s.status=-12; CHECK(bank.poll(s)==-12 && bank.state()==-1); CHECK(bank.poll(s)==0);
    bank.release(s); CHECK(bank.state()==0 && s.log.size()==26);
    CHECK(s.log[13]=="group.release.0" && s.log[16]=="sound.release.101");
    for(auto h:bank.handles()) CHECK(h==0);
    FakeLifecycle fail; fail.sound_fail=4; CHECK(bank.poll(fail)<0 && bank.state()==0 && fail.log.size()==8);
    bank.release(fail); CHECK(fail.log.size()==15);
    FakeLifecycle group; group.group_fail=1; CHECK(bank.poll(group)==-2 && group.log.size()==2);
}
void test_init_final() {
    FakeLifecycle s; AppInfo info; SoundBank bank; std::uint32_t flags=0x100u;
    PassiveProcess nullp, main; CProcInit init(s,info,bank,flags); CProcFinal final(s,info,bank); CProcError error(s);
    ProcessController c(nullp); c.configure({&init,&main,&final,&error}); c.request(0);
    CHECK(c.update()==0 && c.phase==1 && s.log.size()==10);
    c.update(); CHECK(c.phase==1 && s.log.size()==10);
    s.busy=false; c.update(); CHECK(c.phase==3 && bank.state()==1);
    CHECK(s.log[10]=="patterns" && s.log[13]=="font.0" && s.log[14]=="errorfont.on" && s.log[18]=="font.4");
    CHECK(s.log[19]=="group.0" && s.log.back()=="gm_strike.ogg");
    s.busy=true; const auto before=s.log.size(); c.update(); CHECK(c.phase==3 && s.log.size()==before);
    s.busy=false; c.update(); CHECK(c.phase==5 && c.requested()==1 && c.current()==0 && (flags&3)==3);
    CHECK(s.log[before]=="menu.4" && s.log[before+3]=="menu.7" && s.log.back()=="options");
    c.update(); CHECK(c.current()==1 && c.phase==0);
    c.request(2); s.busy=true; c.update(); CHECK(c.phase==1 && s.log.back()=="cancel");
    const auto release_start=s.log.size(); c.update(); CHECK(s.log.size()==release_start);
    s.busy=false; c.update(); CHECK(c.phase==3 && info.state()==0 && bank.state()==0);
    CHECK(s.log[release_start]=="group.release.0" && s.log[release_start+13]=="errorfont.off");
    CHECK(s.log[release_start+14]=="font.release.0" && s.log.back()=="save.release");
    auto released=s.log.size(); c.update(); CHECK(c.phase==3 && s.log.size()==released);
    s.pending=false; c.update(); CHECK(c.phase==4 && !(c.flags()&ProcessController::pending));
    c.update(); CHECK(c.current()==2 && c.requested()==ProcessController::invalid && (c.flags()&ProcessController::pending));
    c.update(); CHECK(!c.running());
}
void test_init_failures() {
    for(int failure=0;failure<3;++failure) {
        FakeLifecycle s; AppInfo info; SoundBank bank; std::uint32_t flags=0;
        PassiveProcess nullp, main; CProcInit init(s,info,bank,flags); CProcFinal final(s,info,bank); CProcError error(s);
        ProcessController c(nullp); c.configure({&init,&main,&final,&error}); c.request(0); c.update();
        c.phase_aux=99; s.busy=false;
        if(failure==0) s.status=-4;
        if(failure==1) s.font_fail=2;
        if(failure==2) s.sound_fail=2;
        c.update(); CHECK(c.phase==6 && c.phase_aux==0 && !(c.flags()&ProcessController::pending));
        auto n=s.log.size(); c.update(); CHECK(s.log.size()==n);
        c.request(3); c.update(); c.draw(); CHECK(s.log.back()=="error.draw");
    }
    FakeLifecycle s; AppInfo info; SoundBank bank; std::uint32_t flags=0;
    PassiveProcess nullp; CProcInit init(s,info,bank,flags);
    ProcessController c(nullp); c.configure({&init}); c.request(0); c.update(); s.busy=false; c.update();
    CHECK(c.phase==3); s.status=-7; c.update(); CHECK(c.phase==6);
}
struct FakeMain : MainServices {
    std::vector<std::string> log; int fail=-1;
    int create_pool(unsigned i, PoolSpec p) override { CHECK(p.object_bytes==entity_pools[i].object_bytes && p.count==entity_pools[i].count); log.push_back("pool."+std::to_string(i)); return int(i)==fail?-7:0; }
    int create_hit_list(unsigned i,unsigned n) override { CHECK(n==(i==0?17u:128u)); log.push_back("hit."+std::to_string(i)); return 0; }
    void link_hit_lists() override { log.emplace_back("link"); }
    int create_entity_root(unsigned bytes) override { CHECK(bytes==60); log.emplace_back("root"); return 0; }
    void reset_entity_manager() override { log.emplace_back("reset"); }
    void destroy_entity_root_if_present() override { log.emplace_back("root.destroy"); }
    void destroy_hit_list(unsigned i) override { log.push_back("hit.destroy."+std::to_string(i)); }
    void destroy_pool(unsigned i) override { log.push_back("pool.destroy."+std::to_string(i)); }
    void update_scene_transform() override { log.emplace_back("transform"); }
    void update_entities() override { log.emplace_back("entities.update"); }
    void draw_entities() override { log.emplace_back("entities.draw"); }
    void draw_scene_overlay(unsigned i) override { CHECK(i==10); log.emplace_back("overlay"); }
    void finish_entities() override { log.emplace_back("entities.finish"); }
    void reset_hit_counts() override { log.emplace_back("hit.reset"); }
};
struct Trace : PassiveProcess {
    explicit Trace(std::vector<std::string>& log):log(log){}
    std::vector<std::string>& log;
    int enter(ProcessController&) override { log.emplace_back("nested.enter"); return 0; }
    void update() override { log.emplace_back("nested.update"); }
    void draw() override { log.emplace_back("nested.draw"); }
    void finish_frame() override { log.emplace_back("nested.finish"); }
    void leave() override { log.emplace_back("nested.leave"); }
};
void test_main() {
    FakeMain s; PassiveProcess nullp, init, final, error; Trace title(s.log); std::uint32_t flags=0;
    CProcMain main(s,nullp,{&title,nullptr,nullptr,nullptr,nullptr,nullptr},flags);
    ProcessController parent(nullp); parent.configure({&init,&main,&final,&error}); parent.request(1); parent.update();
    CHECK((s.log==std::vector<std::string>{"pool.0","pool.1","pool.2","pool.3","pool.4","hit.0","hit.1","link","root","reset","nested.enter","nested.update","transform","entities.update"}));
    s.log.clear(); parent.draw(); parent.finish_frame();
    CHECK((s.log==std::vector<std::string>{"nested.draw","entities.draw","overlay","nested.finish","entities.finish","hit.reset"}));
    s.log.clear(); flags=0x80000; parent.update(); CHECK((s.log==std::vector<std::string>{"nested.update"}));
    s.log.clear(); main.nested().request(0xffff); parent.update(); CHECK(parent.requested()==2 && parent.current()==1);
    parent.update(); CHECK(parent.current()==2 && s.log.back()=="pool.destroy.4");
    CHECK((s.log==std::vector<std::string>{"nested.leave","root.destroy","hit.destroy.0","hit.destroy.1","pool.destroy.0","pool.destroy.1","pool.destroy.2","pool.destroy.3","pool.destroy.4"}));
    FakeMain bad; bad.fail=2; CProcMain failed(bad,nullp,{&title,nullptr,nullptr,nullptr,nullptr,nullptr},flags);
    CHECK(failed.enter(parent)==-7 && bad.log.size()==3);
    failed.leave(); CHECK(bad.log.back()=="pool.destroy.4");
}
int main() {
    try {
        test_options(); std::cout<<"PASS options\n";
        test_sound(); std::cout<<"PASS sound bank\n";
        test_init_final(); std::cout<<"PASS init/final state machine\n";
        test_init_failures(); std::cout<<"PASS init failure paths\n";
        test_main(); std::cout<<"PASS nested game controller\n";
    } catch (const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
}
