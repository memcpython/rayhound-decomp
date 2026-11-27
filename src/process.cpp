#include "rh/process.hpp"
#include <stdexcept>
#include <utility>
namespace rh {
void ProcessController::configure(std::vector<Process*> slots) { // 0040FF10
    if (slots.size() > invalid) throw std::invalid_argument("too many process slots");
    slots_ = std::move(slots);
    flags_ = 0;
    current_ = requested_ = invalid;
    active_ = null_;
}
int ProcessController::request(std::uint32_t slot) { // 00401530
    requested_ = slot < slots_.size() ? static_cast<std::uint16_t>(slot) : invalid;
    flags_ |= pending;
    return requested_ == invalid ? -1 : requested_;
}
int ProcessController::transition() { // 0040FF40
    flags_ &= ~pending;
    active_->leave();
    if (requested_ < slots_.size() && slots_[requested_]) {
        current_ = requested_;
        active_ = slots_[current_];
    } else {
        current_ = invalid;
        active_ = null_;
    }
    phase = phase_aux = 0;
    flags_ |= entered;
    return active_->enter(*this);
}
int ProcessController::update() { // 0040FFA0
    if (flags_ & pending) {
        const int result = transition();
        if (result < 0) return result;
    }
    if (!(flags_ & flag4) || !(flags_ & flag8)) active_->update();
    flags_ &= ~flag8;
    return 0;
}
void ProcessController::draw() { if (flags_ & entered) active_->draw(); }
void ProcessController::finish_frame() { active_->finish_frame(); }
void ProcessController::shutdown() {
    active_->leave();
    active_ = null_;
    slots_.clear(); // The original clears the table pointer; remaining scalar state is retained.
}
}
