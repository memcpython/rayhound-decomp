#pragma once
#include "rh/process.hpp"
#include <cstdint>
#include <functional>
#include <string_view>
#include <utility>
namespace rh {
inline constexpr int logical_width = 640, logical_height = 480, tick_rate = 60;
inline constexpr std::string_view window_title = "RAY-HOUND v0.93";
inline constexpr std::uint32_t pause_or_cancel = 0x4, error_transition_sent = 0x10000, close_requested = 0x20000;
using ReadProfileInt = std::function<std::uint32_t(std::string_view, std::string_view, std::uint32_t)>;
struct ScreenSettings {
    std::uint32_t width = 640, height = 480, bpp = 32, depth_bpp = 16, refresh_rate = 60;
    bool fullscreen = false;
    std::uint32_t window_flags() const { return fullscreen ? 65665u : 129u; }
};
ScreenSettings read_screen_settings(const ReadProfileInt& read = {}); // 004022A0
// Each operation is still a platform/engine dependency; no fake implementation is supplied.
struct AppServices {
    virtual ~AppServices() = default;
    virtual int initialize_engine() = 0;
    virtual int create_window(ScreenSettings&) = 0;
    virtual int initialize_graphics(int width, int height, const ScreenSettings&, std::uint32_t draw_bytes, std::uint16_t option) = 0;
    virtual int initialize_draw_packets(unsigned count, unsigned split) = 0;
    virtual int initialize_clock(unsigned hz) = 0;
    virtual void reset_clock_mode() = 0;
    virtual int create_data_provider() = 0; // includes original 0x6c allocation / construction
    virtual int open_data_directory(std::string_view) = 0;
    virtual void register_data_provider(unsigned id, bool enabled) = 0;
    virtual int initialize_audio() = 0;
    virtual int initialize_input() = 0;
    virtual void prepare_viewport() = 0;
    virtual void begin_render() = 0;
    virtual void pump_loader() = 0;
    virtual void poll_input() = 0;
    virtual void update_audio() = 0;
    virtual void flush_draw_packets(unsigned first, std::uint32_t last) = 0;
    virtual void select_frame_buffer() = 0;
    virtual void draw_loader_error_if_available() = 0;
    virtual void wait_and_advance_clock() = 0;
    virtual void present() = 0;
    virtual bool engine_error_pending() const = 0;
    virtual void collect_finished_objects() = 0;
    virtual void pump_window_messages() = 0;
    virtual void release_mouse() = 0;
    virtual void toggle_fullscreen() = 0;
    virtual void shutdown_input() = 0;
    virtual void shutdown_audio() = 0;
    virtual void shutdown_loader() = 0;
    virtual void destroy_data_provider() = 0;
    virtual void shutdown_clock() = 0;
    virtual void shutdown_draw_packets() = 0;
    virtual void shutdown_graphics() = 0;
    virtual void persist_fullscreen_and_close_window() = 0;
};
class Application {
public:
    Application(AppServices& services, ProcessController& process, std::vector<Process*> slots)
        : services_(services), process_(process), slots_(std::move(slots)) {}
    // Set before initialize() when process instances reference Application::flags.
    void set_process_slots(std::vector<Process*> slots) { slots_ = std::move(slots); }
    int initialize(); // 004015B0
    bool frame(); // 00401760
    int run(); // 00402110
    void shutdown(); // 004012C0
    bool on_window_message(std::uint32_t msg, std::uint32_t parameter); // 00402200
    void on_close(); // 004020D0
    std::uint32_t flags = 0;
    bool window_active = true;
private:
    AppServices& services_;
    ProcessController& process_;
    std::vector<Process*> slots_;
    bool data_provider_created_ = false;
};
}
