#include "input.h"

namespace input {

uint32_t Input::update(uint32_t held) {
    constexpr int kDelay = 24, kInterval = 6; // cuadros a 60 Hz
    uint32_t actions = held & ~previous_;
    const uint32_t repeatable = held & previous_ & (Up | Down);
    heldFrames_ = repeatable && held == previous_ ? heldFrames_ + 1 : 0;
    if (heldFrames_ >= kDelay && (heldFrames_ - kDelay) % kInterval == 0)
        actions |= repeatable;
    previous_ = held;
    return actions;
}

} // namespace input
