#include <stdexcept>

#include "policies.hpp"

namespace pf {

ClockPolicy::ClockPolicy(std::size_t frames) : frame_page_(frames), ref_bit_(frames, false) {}

void ClockPolicy::RecordAccess(int page) {
    auto found = frame_of_.find(page);
    if (found != frame_of_.end()) {
        ref_bit_[found->second] = true;  // hit: set the bit
        return;
    }

    // New page. Use the frame freed by Evict(), or else the first free frame
    // (free frames are filled in order 0, 1, 2, ...).
    std::size_t frame = 0;
    if (victim_frame_) {
        frame = *victim_frame_;
        victim_frame_.reset();
    } else {
        while (frame < frame_page_.size() && frame_page_[frame]) {
            ++frame;
        }
        if (frame == frame_page_.size()) {
            throw std::logic_error("Clock: no free frame for new page");
        }
    }
    frame_page_[frame] = page;
    ref_bit_[frame] = true;  // a loaded page gets bit 1
    frame_of_[page] = frame;
}

int ClockPolicy::Evict() {
    if (frame_page_.empty()) {
        throw std::logic_error("Clock: zero frames");
    }
    // Move the hand: bit 1 -> clear it and move on, bit 0 -> victim.
    while (true) {
        if (frame_page_[hand_] && !ref_bit_[hand_]) {
            break;
        }
        ref_bit_[hand_] = false;
        hand_ = (hand_ + 1) % frame_page_.size();
    }
    int victim = *frame_page_[hand_];
    victim_frame_ = hand_;  // the new page takes this frame
    hand_ = (hand_ + 1) % frame_page_.size();  // hand moves one step past it
    return victim;
}

void ClockPolicy::Remove(int page) {
    auto found = frame_of_.find(page);
    if (found != frame_of_.end()) {
        frame_page_[found->second].reset();
        ref_bit_[found->second] = false;
        frame_of_.erase(found);
    }
}

std::size_t ClockPolicy::Size() const {
    return frame_of_.size();
}

}  // namespace pf
