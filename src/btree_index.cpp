#include "btree_index.hpp"

#include <algorithm>
#include <cstddef>
#include <sstream>
#include <stdexcept>

namespace pf {

// Start: the root is an empty leaf on page 1, next page id is 2.
BPlusTree::BPlusTree() {
    root_ = NewNode(true);
}

BPlusTree::Node* BPlusTree::NewNode(bool leaf) {
    auto node = std::make_unique<Node>();
    node->page = next_page_++;
    node->leaf = leaf;
    nodes_.push_back(std::move(node));
    return nodes_.back().get();
}

std::size_t BPlusTree::ChildIndex(const Node* node, int key) {
    // child is chosen by counting keys less than or equal to key
    std::size_t i = 0;
    while (i < node->keys.size() && key >= node->keys[i]) {
        ++i;
    }
    return i;
}

BPlusTree::Node* BPlusTree::FindLeaf(int key, std::vector<Node*>* path) {
    Node* node = root_;
    while (!node->leaf) {
        Touch(node, 'R');
        if (path) {
            path->push_back(node);
        }
        node = node->children[ChildIndex(node, key)];
    }
    return node;
}

bool BPlusTree::Get(int key) {
    Node* leaf = FindLeaf(key, nullptr);
    Touch(leaf, 'R');
    bool found = std::binary_search(leaf->keys.begin(), leaf->keys.end(), key);
    if (found) {
        ++gets_found_;
    }
    return found;
}

void BPlusTree::Insert(int key) {
    std::vector<Node*> path;  // internal nodes from the root down
    Node* leaf = FindLeaf(key, &path);
    Touch(leaf, 'W');

    auto pos = std::lower_bound(leaf->keys.begin(), leaf->keys.end(), key);
    if (pos != leaf->keys.end() && *pos == key) {
        return;  // key exists, stop
    }
    leaf->keys.insert(pos, key);
    if (leaf->keys.size() <= kMaxKeys) {
        return;
    }

    // Leaf split: left keeps the first 3 keys, new right leaf takes the last 2
    // and the old next pointer. First key of the right leaf is copied up.
    ++leaf_splits_;
    Node* right = NewNode(true);
    right->keys.assign(leaf->keys.begin() + kLeafKeep, leaf->keys.end());
    leaf->keys.resize(kLeafKeep);
    right->next = leaf->next;
    leaf->next = right;
    Touch(right, 'W');

    int separator = right->keys.front();
    Node* left = leaf;

    // Internal step, repeated up the tree while nodes overflow.
    while (!path.empty()) {
        Node* parent = path.back();
        path.pop_back();
        Touch(parent, 'W');

        // insert the separator right after the pointer to the left child
        std::size_t at = static_cast<std::size_t>(
            std::find(parent->children.begin(), parent->children.end(), left) - parent->children.begin());
        parent->keys.insert(parent->keys.begin() + static_cast<std::ptrdiff_t>(at), separator);
        parent->children.insert(parent->children.begin() + static_cast<std::ptrdiff_t>(at) + 1, right);
        if (parent->keys.size() <= kMaxKeys) {
            return;
        }

        // Parent has 5 keys: left keeps 2 keys, middle key moves up,
        // new right node takes the last 2 keys and their children.
        ++internal_splits_;
        Node* new_right = NewNode(false);
        int middle = parent->keys[kInternalKeep];
        new_right->keys.assign(parent->keys.begin() + kInternalKeep + 1, parent->keys.end());
        new_right->children.assign(parent->children.begin() + kInternalKeep + 1, parent->children.end());
        parent->keys.resize(kInternalKeep);
        parent->children.resize(kInternalKeep + 1);
        Touch(new_right, 'W');

        left = parent;
        right = new_right;
        separator = middle;
    }

    // The root split: make a new root with one key. It is created last.
    Node* new_root = NewNode(false);
    new_root->keys = {separator};
    new_root->children = {left, right};
    root_ = new_root;
    Touch(new_root, 'W');
}

void BPlusTree::Delete(int key) {
    Node* leaf = FindLeaf(key, nullptr);
    auto pos = std::lower_bound(leaf->keys.begin(), leaf->keys.end(), key);
    if (pos != leaf->keys.end() && *pos == key) {
        Touch(leaf, 'W');
        leaf->keys.erase(pos);  // lazy delete, no borrowing or merging
    } else {
        Touch(leaf, 'R');
    }
}

int BPlusTree::RangeScan(int lo, int hi) {
    // go to the leaf for lo like a Get
    Node* leaf = FindLeaf(lo, nullptr);
    Touch(leaf, 'R');

    int count = 0;
    while (true) {
        bool all_at_most_hi = true;
        for (int k : leaf->keys) {
            if (k > hi) {
                all_at_most_hi = false;  // stop at the first key above hi
                break;
            }
            if (k >= lo) {
                ++count;
            }
        }
        // An empty leaf (after deletes) has no key above hi, so we keep going.
        if (!all_at_most_hi || leaf->next == nullptr) {
            break;
        }
        leaf = leaf->next;
        Touch(leaf, 'R');
    }
    range_keys_ += count;
    return count;
}

void BPlusTree::Run(const std::vector<Op>& ops) {
    for (const Op& op : ops) {
        switch (op.type) {
            case 'I': Insert(op.key); break;
            case 'G': Get(op.key); break;
            case 'D': Delete(op.key); break;
            case 'S': RangeScan(op.key, op.hi); break;
            default: throw std::runtime_error("unknown operation");
        }
    }
}

int BPlusTree::Height() const {
    // levels from root to leaf, a single root leaf has height 1
    int height = 1;
    for (const Node* node = root_; !node->leaf; node = node->children[0]) {
        ++height;
    }
    return height;
}

std::string BPlusTree::StructureLine() const {
    std::ostringstream out;
    out << "btree," << Height() << ',' << nodes_.size() << ',' << leaf_splits_ << ',' << internal_splits_ << ','
        << gets_found_ << ',' << range_keys_ << ',' << accesses_.size();
    return out.str();
}

}  // namespace pf
