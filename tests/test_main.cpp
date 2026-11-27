#include "rh/app_main.hpp"
#include "rh/app_info.hpp"
#include "rh/frame_clock.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
using namespace rh;
#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("check failed: ") + #x + " at line " + std::to_string(__LINE__)); } while (false)
struct TraceProcess : Process {
    TraceProcess(std::vector<std::string>& t, std::string n) : trace(t), name(std::move(n)) {}
    std::vector<std::string>& trace; std::string name; int enter_result = 0;
    int enter(ProcessController&) override { trace.push_back(name+".enter"); return enter_result; }
    void leave() override { trace.push_back(name+".leave"); }
    void update() override { trace.push_back(name+".update"); }
    void draw() override { trace.push_back(name+".draw"); }
    void finish_frame() override { trace.push_back(name+".finish"); }
};
void test_process() {
    std::vector<std::string> log;
    TraceProcess null(log,"null"), p0(log,"p0"), p1(log,"p1");
    ProcessController c(null);
    c.configure({&p0,&p1,nullptr});
    CHECK(!c.running()); CHECK(c.request(0)==0); CHECK(c.flags()==2);
    CHECK(c.update()==0); CHECK(c.current()==0); c.draw(); c.finish_frame();
    CHECK((log==std::vector<std::string>{"null.leave","p0.enter","p0.update","p0.draw","p0.finish"}));
    log.clear(); c.phase=5; c.phase_aux=12; c.request(1); c.update();
    CHECK(c.phase==0 && c.phase_aux==0);
    CHECK((log==std::vector<std::string>{"p0.leave","p1.enter","p1.update"}));
    log.clear(); c.set_flags(ProcessController::entered|ProcessController::flag4|ProcessController::flag8);
    CHECK(c.update()==0); CHECK(log.empty()); CHECK(c.flags()==5); c.update();
    CHECK((log==std::vector<std::string>{"p1.update"}));
    log.clear(); c.request(2); c.update(); CHECK(!c.running()); CHECK(c.current()==0xffff);
    CHECK((log==std::vector<std::string>{"p1.leave","null.enter","null.update"}));
    CHECK(c.request(999)==-1); CHECK(c.requested()==0xffff);
    p0.enter_result=-4; log.clear(); c.request(0); CHECK(c.update()==-4);
    CHECK((log==std::vector<std::string>{"null.leave","p0.enter"}));
    c.shutdown(); CHECK(!c.running());
}
void test_config() {
    auto s=read_screen_settings();
    CHECK(s.width==640 && s.height==480 && s.bpp==32 && s.depth_bpp==16 && s.refresh_rate==60 && !s.fullscreen);
    auto wide=read_screen_settings([](auto section,auto key,auto fallback) -> std::uint32_t {
        CHECK(section=="Screen"); if(key=="Width") return 1280; if(key=="FullScreen") return 1; return fallback;
    });
    CHECK(wide.width==1280 && wide.height==960 && wide.window_flags()==65665);
    auto custom=read_screen_settings([](auto,auto key,auto fallback) -> std::uint32_t {
        if(key=="Height") return 720; if(key=="Bpp") return 16; if(key=="RefreshRate") return 75; return fallback;
    });
    CHECK(custom.height==720 && custom.bpp==16 && custom.refresh_rate==75 && custom.window_flags()==129);
}
struct FakeAssets : AssetServices {
    std::vector<std::string> trace; bool busy=true; int status=0, pattern_result=0, save_result=0; unsigned fail_at=0, count=0;
    std::uintptr_t queue_texture(std::string_view f) override { trace.emplace_back(f); return ++count==fail_at ? 0 : count; }
    bool loader_busy() const override { return busy; }
    int loader_status() const override { return status; }
    int initialize_patterns() override { trace.push_back("patterns"); return pattern_result; }
    int initialize_save_data() override { trace.push_back("save.init"); return save_result; }
    void load_save_data() override { trace.push_back("save.load"); }
    void release_texture(std::uintptr_t) override { trace.push_back("texture.release"); }
    void release_patterns() override { trace.push_back("patterns.release"); }
    void release_save_data() override { trace.push_back("save.release"); }
};
void test_assets() {
    FakeAssets f; AppInfo i;
    CHECK(i.poll(f)==1 && i.state()==1 && f.trace.size()==10);
    for (unsigned j=0;j<10;++j) CHECK(f.trace[j]==initial_textures[j]);
    CHECK(i.poll(f)==1 && f.trace.size()==10);
    f.busy=false; f.status=-9; CHECK(i.poll(f)==-9 && i.state()==1);
    f.status=0; f.pattern_result=-7; CHECK(i.poll(f)==-7 && i.state()==1);
    f.pattern_result=0; f.save_result=-5; CHECK(i.poll(f)==-5 && i.state()==1);
    f.save_result=0; CHECK(i.poll(f)==0 && i.state()==255 && f.trace.back()=="save.load");
    auto size=f.trace.size(); CHECK(i.poll(f)==0 && f.trace.size()==size);
    i.release(f); CHECK(i.state()==0 && f.trace.size()==size+12);
    for(auto t:i.textures()) CHECK(t==0);
    FakeAssets failed; failed.fail_at=3; CHECK(i.poll(failed)==-2147483646 && i.state()==0);
    i.release(failed); CHECK(failed.trace.size()==7);
}
void test_clock() {
    FrameClock c; c.reset(60);
    CHECK(c.advance(100)==1 && c.advance(105)==1);
    CHECK(c.real_ticks==2 && c.scaled_ticks==2 && c.frame_count==2);
    CHECK(std::abs(c.elapsed_seconds-2.0f/60)<1e-6f);
    c.variable_tick_mode=true; c.scale=2;
    CHECK(c.advance(108)==6 && c.tick_delta==3 && c.real_ticks==5 && c.scaled_ticks==8);
    c.previous_timer=0xfffffffeu; CHECK(c.advance(1)==6 && c.tick_delta==3);
    c.frame_count=65535; c.advance(2); CHECK(c.frame_count==0);
    c.scale=65535; CHECK(c.advance(4)==65534);
}
struct FakeApp : AppServices {
    explicit FakeApp(std::vector<std::string>& t) : trace(t) {}
    std::vector<std::string>& trace; std::string fail; bool error=false;
    int call(std::string s) { trace.push_back(s); return s==fail ? -12 : 0; }
#define INT_METHOD(n) int n() override { return call(#n); }
#define VOID_METHOD(n) void n() override { trace.push_back(#n); }
    INT_METHOD(initialize_engine)
    int create_window(ScreenSettings& s) override { s=read_screen_settings(); return call("create_window"); }
    int initialize_graphics(int w,int h,const ScreenSettings& s,std::uint32_t bytes,std::uint16_t option) override { CHECK(w==640 && h==480 && s.bpp==32 && bytes==0x80000 && option==0); return call("initialize_graphics"); }
    int initialize_draw_packets(unsigned count,unsigned split) override { CHECK(count==13 && split==12); return call("initialize_draw_packets"); }
    int initialize_clock(unsigned hz) override { CHECK(hz==60); return call("initialize_clock"); }
    VOID_METHOD(reset_clock_mode)
    INT_METHOD(create_data_provider)
    int open_data_directory(std::string_view p) override { CHECK(p=="./data"); return call("open_data_directory"); }
    void register_data_provider(unsigned id,bool enabled) override { CHECK(id==32 && enabled); trace.push_back("register_data_provider"); }
    INT_METHOD(initialize_audio) INT_METHOD(initialize_input)
    VOID_METHOD(prepare_viewport) VOID_METHOD(begin_render) VOID_METHOD(pump_loader) VOID_METHOD(poll_input)
    VOID_METHOD(update_audio)
    void flush_draw_packets(unsigned f,std::uint32_t l) override { CHECK(f==0 && l==0xffffffffu); trace.push_back("flush_draw_packets"); }
    VOID_METHOD(select_frame_buffer) VOID_METHOD(draw_loader_error_if_available) VOID_METHOD(wait_and_advance_clock) VOID_METHOD(present)
    bool engine_error_pending() const override { return error; }
    VOID_METHOD(collect_finished_objects) VOID_METHOD(pump_window_messages) VOID_METHOD(release_mouse) VOID_METHOD(toggle_fullscreen)
    VOID_METHOD(shutdown_input) VOID_METHOD(shutdown_audio) VOID_METHOD(shutdown_loader) VOID_METHOD(destroy_data_provider)
    VOID_METHOD(shutdown_clock) VOID_METHOD(shutdown_draw_packets) VOID_METHOD(shutdown_graphics) VOID_METHOD(persist_fullscreen_and_close_window)
#undef INT_METHOD
#undef VOID_METHOD
};
void test_app() {
    std::vector<std::string> log;
    FakeApp backend(log); TraceProcess null(log,"null"), init(log,"init"), main(log,"main"), final(log,"final"), error(log,"error");
    ProcessController p(null); Application app(backend,p,{&init,&main,&final,&error});
    CHECK(app.initialize()==0);
    CHECK((log==std::vector<std::string>{"initialize_engine","create_window","initialize_graphics","initialize_draw_packets","initialize_clock","reset_clock_mode","create_data_provider","open_data_directory","register_data_provider","initialize_audio","initialize_input"}));
    log.clear(); CHECK(app.frame());
    CHECK((log==std::vector<std::string>{"prepare_viewport","begin_render","pump_loader","poll_input","null.leave","init.enter","init.update","init.draw","update_audio","flush_draw_packets","select_frame_buffer","draw_loader_error_if_available","wait_and_advance_clock","present","init.finish","collect_finished_objects"}));
    backend.error=true; app.frame(); CHECK(p.requested()==3 && (app.flags&error_transition_sent)); app.frame(); CHECK(p.current()==3);
    app.on_close(); CHECK(p.requested()==2 && (app.flags&close_requested)); app.frame(); CHECK(p.current()==2);
    CHECK(!app.on_window_message(6,0) && !app.window_active && log.back()=="release_mouse");
    CHECK(!app.on_window_message(6,1) && app.window_active);
    CHECK(app.on_window_message(256,27)); CHECK(app.on_window_message(256,122) && log.back()=="toggle_fullscreen");
    CHECK(app.on_window_message(260,13) && log.back()=="toggle_fullscreen"); CHECK(!app.on_window_message(256,13));
    log.clear(); app.shutdown();
    CHECK((log==std::vector<std::string>{"final.leave","shutdown_input","shutdown_audio","shutdown_loader","destroy_data_provider","shutdown_clock","shutdown_draw_packets","shutdown_graphics","persist_fullscreen_and_close_window"}));
    ProcessController p2(null); Application failing(backend,p2,{&init,&main,&final,&error});
    backend.fail="initialize_graphics"; log.clear(); CHECK(failing.initialize()==-12 && log.size()==3); failing.shutdown();
    for(auto& x:log) CHECK(x!="destroy_data_provider");
}
int main() {
    try {
        test_process(); std::cout<<"PASS process transitions and callbacks\n";
        test_config(); std::cout<<"PASS screen settings\n";
        test_assets(); std::cout<<"PASS asset initialization and cleanup\n";
        test_clock(); std::cout<<"PASS frame clock and integer wraparound\n";
        test_app(); std::cout<<"PASS application lifecycle and frame order\n";
        return 0;
    } catch (const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
}
