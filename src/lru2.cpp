#include <stdexcept>

#include "policies.hpp"

namespace pf {

// Time is the access number (0, 1, 2, ...). This gives the same order as the
// 0-based line number in the trace, because comment lines are never accesses.
void Lru2Policy::RecordAccess(int page) {
    auto found = history_.find(page);
    if (found == history_.end()) {
        history_[page] = {clock_, clock_, 1};
    } else {
        History& h = found->second;
        h.prev = h.last;
        h.last = clock_;
        ++h.count;
    }
    ++clock_;
}

int Lru2Policy::Evict() {
    if (history_.empty()) {
        throw std::logic_error("LRU-2: evict called with no pages");
    }

    // Pages with fewer than 2 accesses go first (earliest first access first).
    // Otherwise evict the page whose second most recent access is the oldest.
    // All times are different, so there are no ties.
    auto best = history_.begin();
    for (auto it = history_.begin(); it != history_.end(); ++it) {
        const History& a = it->second;
        const History& b = best->second;
        bool a_new = a.count < 2;
        bool b_new = b.count < 2;
        if (a_new != b_new) {
            if (a_new) {
                best = it;
            }
        } else if (a.prev < b.prev) {
            best = it;
        }
    }
    return best->first;
}

void Lru2Policy::Remove(int page) {
    history_.erase(page);  // history is deleted when a page is evicted
}

std::size_t Lru2Policy::Size() const {
    return history_.size();
}

}  // namespace pf
