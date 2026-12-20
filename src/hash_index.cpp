#include "hash_index.hpp"

#include <sstream>
#include <stdexcept>

namespace pf {

// Start: directory on page 0, global depth 1, buckets on pages 1 and 2 with
// local depth 1. Creating these pages is not counted as an access.
ExtendibleHash::ExtendibleHash() : directory_{1, 2} {
    buckets_[1] = {1, {}};
    buckets_[2] = {1, {}};
}

int ExtendibleHash::BucketFor(int key) const {
    // low global_depth bits of the key (negative keys use their two's complement bits)
    unsigned mask = (1u << global_depth_) - 1u;
    return directory_[static_cast<unsigned>(key) & mask];
}

void ExtendibleHash::Insert(int key) {
    while (true) {
        Touch(kDirectoryPage, 'R');
        int page = BucketFor(key);
        Bucket& bucket = buckets_.at(page);

        // key already there, or there is room: write the bucket and stop
        if (bucket.keys.count(key) || bucket.keys.size() < kBucketSize) {
            Touch(page, 'W');
            bucket.keys.insert(key);
            return;
        }
        Split(page);  // then retry from reading the directory
    }
}

void ExtendibleHash::Split(int page) {
    Bucket& old_bucket = buckets_.at(page);
    int depth = old_bucket.local_depth;

    // local depth == global depth: double the directory first
    if (depth == global_depth_) {
        std::size_t old_size = directory_.size();
        directory_.resize(old_size * 2);
        for (std::size_t i = 0; i < old_size; ++i) {
            directory_[old_size + i] = directory_[i];  // new half copies the old half
        }
        ++global_depth_;
        ++doublings_;
    }

    int new_page = next_page_++;
    ++splits_;

    // keys whose bit number `depth` is 1 move to the new bucket
    Bucket new_bucket{depth + 1, {}};
    for (auto it = old_bucket.keys.begin(); it != old_bucket.keys.end();) {
        if ((static_cast<unsigned>(*it) >> depth) & 1u) {
            new_bucket.keys.insert(*it);
            it = old_bucket.keys.erase(it);
        } else {
            ++it;
        }
    }
    old_bucket.local_depth = depth + 1;

    // directory entries that pointed to the old bucket and have that bit set
    // now point to the new bucket
    for (std::size_t i = 0; i < directory_.size(); ++i) {
        if (directory_[i] == page && ((i >> depth) & 1u)) {
            directory_[i] = new_page;
        }
    }
    buckets_[new_page] = std::move(new_bucket);

    Touch(page, 'W');
    Touch(new_page, 'W');
    Touch(kDirectoryPage, 'W');
}

bool ExtendibleHash::Get(int key) {
    Touch(kDirectoryPage, 'R');
    int page = BucketFor(key);
    Touch(page, 'R');
    bool found = buckets_.at(page).keys.count(key) > 0;
    if (found) {
        ++gets_found_;
    }
    return found;
}

void ExtendibleHash::Delete(int key) {
    // buckets never merge and the directory never shrinks
    Touch(kDirectoryPage, 'R');
    int page = BucketFor(key);
    Bucket& bucket = buckets_.at(page);
    if (bucket.keys.count(key)) {
        Touch(page, 'W');
        bucket.keys.erase(key);
    } else {
        Touch(page, 'R');
    }
}

void ExtendibleHash::Run(const std::vector<Op>& ops) {
    for (const Op& op : ops) {
        switch (op.type) {
            case 'I': Insert(op.key); break;
            case 'G': Get(op.key); break;
            case 'D': Delete(op.key); break;
            default: throw std::runtime_error("range scan (S) is not supported by the hash index");
        }
    }
}

std::string ExtendibleHash::StructureLine() const {
    std::ostringstream out;
    out << "hash," << global_depth_ << ',' << buckets_.size() << ',' << splits_ << ',' << doublings_ << ','
        << gets_found_ << ',' << accesses_.size();
    return out.str();
}

}  // namespace pf
