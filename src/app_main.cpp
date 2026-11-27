#include "rh/app_main.hpp"
namespace rh {
ScreenSettings read_screen_settings(const ReadProfileInt& read) {
    auto get = [&](std::string_view key, std::uint32_t def) { return read ? read("Screen", key, def) : def; };
    ScreenSettings s;
    s.width = get("Width", 640);
    s.height = get("Height", 0);
    if (!s.height) s.height = (480u * s.width) / 640u;
    s.bpp = get("Bpp", 32);
    s.refresh_rate = get("RefreshRate", 60);
    s.fullscreen = get("FullScreen", 0) != 0;
    return s;
}
int Application::initialize() {
    int r = services_.initialize_engine();
    if (r < 0) return r;
    ScreenSettings screen;
    if ((r = services_.create_window(screen)) < 0) return r;
    if ((r = services_.initialize_graphics(640, 480, screen, 0x80000, 0)) < 0) return r;
    if ((r = services_.initialize_draw_packets(13, 12)) < 0) return r;
    if ((r = services_.initialize_clock(60)) < 0) return r;
    services_.reset_clock_mode();
    if ((r = services_.create_data_provider()) < 0) return r;
    data_provider_created_ = true;
    if ((r = services_.open_data_directory("./data")) < 0) return r;
    services_.register_data_provider(32, true);
    if ((r = services_.initialize_audio()) < 0) return r;
    if ((r = services_.initialize_input()) < 0) return r;
    process_.configure(slots_);
    process_.request(0);
    return 0;
}
bool Application::frame() {
    services_.prepare_viewport();
    services_.begin_render();
    services_.pump_loader(); // Original decompiler has undefined ECX; loader acts on global state.
    services_.poll_input();
    process_.update(); // Original caller ignores the result.
    process_.draw();
    services_.update_audio();
    services_.flush_draw_packets(0, 0xffffffffu);
    services_.select_frame_buffer();
    services_.draw_loader_error_if_available();
    services_.wait_and_advance_clock();
    services_.present();
    if (!(flags & error_transition_sent) && services_.engine_error_pending()) {
        process_.request(3);
        flags |= error_transition_sent;
    }
    process_.finish_frame();
    services_.collect_finished_objects();
    return process_.running();
}
int Application::run() {
    if (initialize() >= 0) {
        do {
            do { services_.pump_window_messages(); }
            while (!window_active && !(flags & close_requested));
        } while (frame());
    }
    shutdown();
    return 1;
}
void Application::shutdown() {
    process_.shutdown();
    services_.shutdown_input();
    services_.shutdown_audio();
    services_.shutdown_loader();
    if (data_provider_created_) {
        services_.destroy_data_provider();
        data_provider_created_ = false;
    }
    services_.shutdown_clock();
    services_.shutdown_draw_packets();
    services_.shutdown_graphics();
    services_.persist_fullscreen_and_close_window();
}
bool Application::on_window_message(std::uint32_t msg, std::uint32_t parameter) {
    switch (msg) {
    case 6: // WM_ACTIVATE
        window_active = (parameter & 0xffffu) != 0;
        if (!window_active) { flags |= pause_or_cancel; services_.release_mouse(); }
        return false;
    case 256: // WM_KEYDOWN
        if (parameter == 27) { flags |= pause_or_cancel; return true; }
        if (parameter != 122) return false; // F11
        break;
    case 260: // WM_SYSKEYDOWN
        if (parameter != 13) return false; // Alt+Enter
        break;
    default: return false;
    }
    flags |= pause_or_cancel;
    services_.toggle_fullscreen();
    return true;
}
void Application::on_close() {
    if (!(flags & close_requested)) {
        process_.request(2);
        flags |= close_requested;
    }
}
}
