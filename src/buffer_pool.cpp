#include "buffer_pool.hpp"

#include <cctype>
#include <sstream>
#include <stdexcept>

namespace pf {

BufferPool::BufferPool(std::size_t frames, ReplacementPolicy& policy) : frames_(frames), policy_(policy) {
    if (frames_ == 0) {
        throw std::invalid_argument("frames must be greater than 0");
    }
}

void BufferPool::AccessPage(int page, char mode) {
    if (resident_.count(page)) {
        ++stats_.hits;
    } else {
        ++stats_.misses;
        policy_.BeforeMiss(page);

        if (resident_.size() == frames_) {
            int victim = policy_.Evict();
            if (!resident_.count(victim)) {
                throw std::logic_error("policy picked page " + std::to_string(victim) + " which is not in the pool");
            }
            ++stats_.evictions;
            if (dirty_.erase(victim)) {
                ++stats_.writebacks;  // dirty page is written back when evicted
            }
            resident_.erase(victim);
            policy_.Remove(victim);
        }
        resident_.insert(page);
    }

    if (mode == 'W') {
        dirty_.insert(page);  // on a hit or on the load after a miss
    }
    policy_.RecordAccess(page);

    if (policy_.Size() != resident_.size()) {
        throw std::logic_error("policy size does not match the pool");
    }
}

void BufferPool::Run(const std::vector<Access>& accesses) {
    for (const Access& a : accesses) {
        AccessPage(a.page, a.mode);
    }
}

std::string PoolLine(const std::string& policy, std::size_t frames, const PoolStats& stats) {
    std::size_t total = stats.hits + stats.misses;
    double ratio = total == 0 ? 0.0 : static_cast<double>(stats.hits) / static_cast<double>(total);

    std::ostringstream out;
    out << policy << ',' << frames << ',' << stats.hits << ',' << stats.misses << ',' << stats.evictions << ','
        << stats.writebacks << ',';
    out.setf(std::ios::fixed);
    out.precision(4);
    out << ratio;
    return out.str();
}

std::size_t ParseFrames(const std::string& text) {
    bool all_digits = !text.empty();
    for (char ch : text) {
        if (!std::isdigit(static_cast<unsigned char>(ch))) {
            all_digits = false;
        }
    }
    if (!all_digits || text.size() > 9) {
        throw std::invalid_argument("frames must be a positive whole number (got '" + text + "')");
    }
    std::size_t frames = std::stoul(text);
    if (frames == 0) {
        throw std::invalid_argument("frames must be greater than 0");
    }
    return frames;
}

}  // namespace pf
