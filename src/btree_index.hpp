#pragma once

#include <memory>
#include <string>
#include <vector>

#include "ops.hpp"
#include "trace.hpp"

namespace pf {

// B+tree index. Every node is one page and holds at most 4 keys.
// Leaves are linked left to right for range scans. Deletes are lazy
// (no borrowing or merging).
class BPlusTree {
public:
    static constexpr std::size_t kMaxKeys = 4;
    static constexpr std::size_t kLeafKeep = 3;      // left leaf keeps the first 3 keys on a split
    static constexpr std::size_t kInternalKeep = 2;  // left internal node keeps the first 2 keys

    BPlusTree();

    void Insert(int key);
    bool Get(int key);
    void Delete(int key);
    int RangeScan(int lo, int hi);  // returns how many keys are in [lo, hi]
    void Run(const std::vector<Op>& ops);

    int Height() const;
    std::size_t NodeCount() const { return nodes_.size(); }

    // "btree,<height>,<nodes>,<leaf_splits>,<internal_splits>,<gets_found>,<range_keys>,<accesses>"
    std::string StructureLine() const;
    const std::vector<Access>& accesses() const { return accesses_; }

private:
    struct Node {
        int page = 0;
        bool leaf = true;
        std::vector<int> keys;
        std::vector<Node*> children;  // internal nodes only, keys.size() + 1 children
        Node* next = nullptr;         // leaves only, the next leaf to the right
    };

    Node* NewNode(bool leaf);
    static std::size_t ChildIndex(const Node* node, int key);  // number of keys <= key
    Node* FindLeaf(int key, std::vector<Node*>* path);         // reads every internal node on the way
    void Touch(const Node* node, char mode) { accesses_.push_back({node->page, mode}); }

    std::vector<std::unique_ptr<Node>> nodes_;  // owns all nodes
    Node* root_ = nullptr;
    int next_page_ = 1;
    int leaf_splits_ = 0;
    int internal_splits_ = 0;
    int gets_found_ = 0;
    int range_keys_ = 0;
    std::vector<Access> accesses_;
};

}  // namespace pf
