#pragma once

#include <cstddef>
#include <string>
#include <unordered_set>
#include <vector>

#include "policy.hpp"
#include "trace.hpp"

namespace pf {

struct PoolStats {
    std::size_t hits = 0;
    std::size_t misses = 0;
    std::size_t evictions = 0;
    std::size_t writebacks = 0;
};

// Simulated buffer pool. It only tracks which page ids are in memory and
// which are dirty. The policy decides what to evict.
class BufferPool {
public:
    BufferPool(std::size_t frames, ReplacementPolicy& policy);

    void AccessPage(int page, char mode);  // mode is 'R' or 'W'
    void Run(const std::vector<Access>& accesses);
    const PoolStats& Stats() const { return stats_; }

private:
    std::size_t frames_;
    ReplacementPolicy& policy_;
    std::unordered_set<int> resident_;
    std::unordered_set<int> dirty_;
    PoolStats stats_;
};

// "<policy>,<frames>,<hits>,<misses>,<evictions>,<writebacks>,<hit_ratio>"
std::string PoolLine(const std::string& policy, std::size_t frames, const PoolStats& stats);

// Parses the frames argument. Must be a whole number greater than 0.
std::size_t ParseFrames(const std::string& text);

}  // namespace pf
