#include <gtest/gtest.h>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "btree_index.hpp"
#include "hash_index.hpp"
#include "ops.hpp"

namespace {

std::string DataPath(const std::string& rel) {
    return std::string(PAGEFORGE_DATA_DIR) + "/" + rel;
}

// Reads an expected/ file, skipping comments and blank lines.
std::vector<std::string> ReadExpected(const std::string& rel) {
    std::ifstream in(DataPath(rel));
    std::vector<std::string> lines;
    std::string line;
    while (std::getline(in, line)) {
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        lines.push_back(line);
    }
    return lines;
}

std::vector<std::string> ToLines(const std::vector<pf::Access>& accesses) {
    std::vector<std::string> lines;
    for (const auto& a : accesses) {
        lines.push_back(std::to_string(a.page) + " " + a.mode);
    }
    return lines;
}

TEST(HashIndex, TinyStructureAndDump) {
    pf::ExtendibleHash index;
    index.Run(pf::ReadOps(DataPath("traces/idx_tiny_hash.ops")));
    EXPECT_EQ(index.StructureLine(), "hash,3,4,2,2,1,30");
    EXPECT_EQ(ToLines(index.accesses()), ReadExpected("expected/idx_tiny_hash_page_accesses.txt"));
}

TEST(HashIndex, StartsWithTwoBucketsAndNoAccesses) {
    pf::ExtendibleHash index;
    EXPECT_EQ(index.StructureLine(), "hash,1,2,0,0,0,0");
}

TEST(HashIndex, DuplicateInsertWritesBucketOnly) {
    pf::ExtendibleHash index;
    index.Insert(5);
    index.Insert(5);
    EXPECT_EQ(ToLines(index.accesses()), (std::vector<std::string>{"0 R", "2 W", "0 R", "2 W"}));
    EXPECT_TRUE(index.Get(5));
}

TEST(HashIndex, DeleteMissingKeyReadsBucket) {
    pf::ExtendibleHash index;
    index.Delete(4);
    EXPECT_EQ(ToLines(index.accesses()), (std::vector<std::string>{"0 R", "1 R"}));
}

TEST(HashIndex, RangeScanIsRejected) {
    pf::ExtendibleHash index;
    EXPECT_THROW(index.Run({{'S', 1, 5}}), std::runtime_error);
}

TEST(BPlusTree, TinyStructureAndDump) {
    pf::BPlusTree tree;
    tree.Run(pf::ReadOps(DataPath("traces/idx_tiny_btree.ops")));
    EXPECT_EQ(tree.StructureLine(), "btree,3,9,5,1,1,8,56");
    EXPECT_EQ(ToLines(tree.accesses()), ReadExpected("expected/idx_tiny_btree_page_accesses.txt"));
}

TEST(BPlusTree, RootLeafHasHeightOne) {
    pf::BPlusTree tree;
    for (int k = 1; k <= 4; ++k) tree.Insert(k);
    EXPECT_EQ(tree.Height(), 1);
    EXPECT_EQ(tree.NodeCount(), 1u);
    tree.Insert(5);  // 5 keys -> leaf split -> new root
    EXPECT_EQ(tree.Height(), 2);
    EXPECT_EQ(tree.NodeCount(), 3u);
}

TEST(BPlusTree, RangeScanCountsInclusive) {
    pf::BPlusTree tree;
    for (int k = 1; k <= 17; ++k) tree.Insert(k);
    EXPECT_EQ(tree.RangeScan(3, 10), 8);
    EXPECT_EQ(tree.RangeScan(20, 30), 0);
}

TEST(BPlusTree, RangeScanContinuesPastEmptyLeaf) {
    // leaves after inserting 1..17: [1 2 3] [4 5 6] [7 8 9] ...
    // deleting 4, 5, 6 leaves an empty leaf; the scan must keep going
    pf::BPlusTree tree;
    for (int k = 1; k <= 17; ++k) tree.Insert(k);
    for (int k : {4, 5, 6}) tree.Delete(k);
    EXPECT_EQ(tree.RangeScan(1, 10), 7);  // 1 2 3 7 8 9 10
}

TEST(BPlusTree, LazyDelete) {
    pf::BPlusTree tree;
    for (int k = 1; k <= 10; ++k) tree.Insert(k);
    std::size_t nodes = tree.NodeCount();
    tree.Delete(3);
    EXPECT_FALSE(tree.Get(3));
    EXPECT_TRUE(tree.Get(4));
    EXPECT_EQ(tree.NodeCount(), nodes);  // no merging
}

TEST(Ops, BadLinesAreRejected) {
    std::string path = (std::filesystem::temp_directory_path() / "pageforge_bad.ops").string();
    {
        std::ofstream out(path);
        out << "I 1\nX 5\n";
    }
    EXPECT_THROW(pf::ReadOps(path), std::runtime_error);
    std::remove(path.c_str());
}

}  // namespace
