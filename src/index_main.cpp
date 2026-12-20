// Index simulator.
// Usage: index_sim <ops_file> <hash|btree> <frames> <policy> [--dump]
// Prints the structure line, then the buffer pool line. With --dump every
// page access is printed first as "<page_id> <R|W>".

#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include "btree_index.hpp"
#include "buffer_pool.hpp"
#include "hash_index.hpp"
#include "ops.hpp"
#include "policy.hpp"

int main(int argc, char** argv) {
    if (argc != 5 && argc != 6) {
        std::cerr << "usage: index_sim <ops_file> <hash|btree> <frames> <policy> [--dump]\n";
        return 2;
    }

    try {
        const std::string ops_file = argv[1];
        const std::string index_type = argv[2];
        const std::size_t frames = pf::ParseFrames(argv[3]);
        const std::string policy_name = argv[4];
        bool dump = false;
        if (argc == 6) {
            if (std::string(argv[5]) != "--dump") {
                throw std::invalid_argument(std::string("unknown option: ") + argv[5]);
            }
            dump = true;
        }
        if (index_type != "hash" && index_type != "btree") {
            throw std::invalid_argument("index must be hash or btree");
        }
        // check the policy before running anything, so we never print half the output
        std::unique_ptr<pf::ReplacementPolicy> policy = pf::MakePolicy(policy_name, frames);

        std::vector<pf::Op> ops = pf::ReadOps(ops_file);
        std::string structure;
        std::vector<pf::Access> accesses;
        if (index_type == "hash") {
            pf::ExtendibleHash index;
            index.Run(ops);
            structure = index.StructureLine();
            accesses = index.accesses();
        } else {
            pf::BPlusTree index;
            index.Run(ops);
            structure = index.StructureLine();
            accesses = index.accesses();
        }

        // every page touch goes through the same buffer pool as sim
        pf::BufferPool pool(frames, *policy);
        pool.Run(accesses);

        if (dump) {
            for (const pf::Access& a : accesses) {
                std::cout << a.page << ' ' << a.mode << '\n';
            }
        }
        std::cout << structure << '\n';
        std::cout << pf::PoolLine(policy_name, frames, pool.Stats()) << '\n';
    } catch (const std::exception& e) {
        std::cerr << "index_sim: " << e.what() << '\n';
        return 2;
    }
    return 0;
}
