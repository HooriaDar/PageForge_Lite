#pragma once
#include <cstddef>
#include <memory>
#include <string>
#include <vector>

namespace pf {
struct Access { int page; char mode; };
struct Stats { std::size_t hits=0, misses=0, evictions=0, writebacks=0; };

class Policy {
public:
    virtual ~Policy() = default;
    virtual void RecordAccess(int page)=0;
    virtual void OnMiss(int) {}
    virtual int Evict()=0;
    virtual void Remove(int page)=0;
    virtual std::size_t Size() const=0;
};
std::unique_ptr<Policy> make_policy(const std::string& name, std::size_t frames);
std::vector<Access> read_trace(const std::string& path);
Stats run_pool(const std::vector<Access>& accesses, std::size_t frames, Policy& policy);
std::string pool_line(const std::string& policy, std::size_t frames, const Stats& stats);

struct IndexResult {
    std::string structure;
    std::vector<Access> accesses;
};
IndexResult run_hash(const std::string& path);
IndexResult run_btree(const std::string& path);
}
