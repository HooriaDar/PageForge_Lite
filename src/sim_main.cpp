// Buffer pool simulator.
// Usage: sim <trace_file> <frames> <policy>
// Prints: <policy>,<frames>,<hits>,<misses>,<evictions>,<writebacks>,<hit_ratio>

#include <iostream>
#include <stdexcept>
#include <string>

#include "buffer_pool.hpp"
#include "policy.hpp"
#include "trace.hpp"

int main(int argc, char** argv) {
    if (argc != 4) {
        std::cerr << "usage: sim <trace_file> <frames> <policy>\n"
                  << "policy = lru | clock | lru2 | arc\n";
        return 2;
    }

    try {
        const std::string trace_file = argv[1];
        const std::size_t frames = pf::ParseFrames(argv[2]);
        const std::string policy_name = argv[3];

        std::unique_ptr<pf::ReplacementPolicy> policy = pf::MakePolicy(policy_name, frames);
        pf::BufferPool pool(frames, *policy);
        pf::ForEachAccess(trace_file, [&](pf::Access access) {
            pool.AccessPage(access.page, access.mode);
        });
        std::cout << pf::PoolLine(policy_name, frames, pool.Stats()) << '\n';
    } catch (const std::exception& e) {
        std::cerr << "sim: " << e.what() << '\n';
        return 2;
    }
    return 0;
}
