#include <stdexcept>

#include "policies.hpp"

namespace pf {

void LruPolicy::RecordAccess(int page) {
    // move the page to the back (most recent end)
    auto found = position_.find(page);
    if (found != position_.end()) {
        order_.erase(found->second);
    }
    order_.push_back(page);
    position_[page] = std::prev(order_.end());
}

int LruPolicy::Evict() {
    if (order_.empty()) {
        throw std::logic_error("LRU: evict called with no pages");
    }
    return order_.front();  // least recently used
}

void LruPolicy::Remove(int page) {
    auto found = position_.find(page);
    if (found != position_.end()) {
        order_.erase(found->second);
        position_.erase(found);
    }
}

std::size_t LruPolicy::Size() const {
    return position_.size();
}

}  // namespace pf
