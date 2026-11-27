#pragma once
#include <cstdint>
#include <vector>
namespace rh {
class ProcessController;
// Semantic interface, NOT an original binary-compatible vtable.
struct Process {
    virtual ~Process() = default;
    virtual int enter(ProcessController&) = 0;
    virtual void leave() = 0;
    virtual void update() = 0;
    virtual void draw() = 0;
    virtual void finish_frame() = 0;
};
class ProcessController {
public:
    static constexpr std::uint16_t invalid = 0xffff;
    enum Flag : std::uint16_t { entered = 1, pending = 2, flag4 = 4, flag8 = 8 };
    explicit ProcessController(Process& null_process) : null_(&null_process), active_(&null_process) {}
    void configure(std::vector<Process*> slots);
    int request(std::uint32_t slot); // 00401530
    int transition(); // 0040FF40
    int update(); // 0040FFA0
    void draw(); // 0040FFD0
    void finish_frame(); // 0040FF00
    void shutdown(); // 0040FEE0
    bool running() const { return current_ < slots_.size(); }
    std::uint16_t current() const { return current_; }
    std::uint16_t requested() const { return requested_; }
    std::uint16_t flags() const { return flags_; }
    void set_flags(std::uint16_t flags) { flags_ = flags; }
    std::uint16_t phase = 0; // +20
    std::uint16_t phase_aux = 0; // +22
private:
    Process* null_;
    Process* active_;
    std::vector<Process*> slots_;
    std::uint16_t flags_ = 0, current_ = invalid, requested_ = invalid;
};
}
