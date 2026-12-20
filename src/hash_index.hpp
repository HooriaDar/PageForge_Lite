#pragma once

#include <map>
#include <set>
#include <string>
#include <vector>

#include "ops.hpp"
#include "trace.hpp"

namespace pf {

// Extendible hash index. The directory is page 0 and every bucket is one page.
// hash(k) = k and the low global_depth bits of the key pick the bucket.
// Every page touch is saved in accesses() so it can go through the buffer pool.
class ExtendibleHash {
public:
    static constexpr std::size_t kBucketSize = 4;  // keys per bucket
    static constexpr int kDirectoryPage = 0;

    ExtendibleHash();

    void Insert(int key);
    bool Get(int key);
    void Delete(int key);
    void Run(const std::vector<Op>& ops);

    // "hash,<global_depth>,<buckets>,<splits>,<doublings>,<gets_found>,<accesses>"
    std::string StructureLine() const;
    const std::vector<Access>& accesses() const { return accesses_; }

private:
    struct Bucket {
        int local_depth;
        std::set<int> keys;
    };

    int BucketFor(int key) const;  // page id of the bucket for this key
    void Split(int page);
    void Touch(int page, char mode) { accesses_.push_back({page, mode}); }

    int global_depth_ = 1;
    std::vector<int> directory_;      // directory entry -> bucket page id
    std::map<int, Bucket> buckets_;   // page id -> bucket
    int next_page_ = 3;
    int splits_ = 0;
    int doublings_ = 0;
    int gets_found_ = 0;
    std::vector<Access> accesses_;
};

}  // namespace pf
