#include <gtest/gtest.h>

#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "buffer_pool.hpp"
#include "policies.hpp"
#include "policy.hpp"
#include "trace.hpp"

namespace {

// Turns "1R 2W 3R" into a list of accesses.
std::vector<pf::Access> MakeTrace(const std::string& text) {
    std::vector<pf::Access> out;
    std::size_t i = 0;
    while (i < text.size()) {
        if (text[i] == ' ') {
            ++i;
            continue;
        }
        std::size_t j = i;
        while (j < text.size() && text[j] >= '0' && text[j] <= '9') ++j;
        out.push_back({std::stoi(text.substr(i, j - i)), text[j]});
        i = j + 1;
    }
    return out;
}

pf::PoolStats RunPolicy(const std::string& policy, std::size_t frames, const std::vector<pf::Access>& trace) {
    auto p = pf::MakePolicy(policy, frames);
    pf::BufferPool pool(frames, *p);
    pool.Run(trace);
    return pool.Stats();
}

// The tiny trace from the brief.
const char* kTiny = "1R 2R 3W 1R 4R 2R 5W 1R 2R 3R 4W 5R 1R 6R 2R 1W 3R 7R 1R 2R 3R 4R 5R 1R";

struct TinyCase {
    const char* policy;
    const char* expected_line;
};

class TinyTraceTest : public ::testing::TestWithParam<TinyCase> {};

// Table 5 in the brief
TEST_P(TinyTraceTest, MatchesTable5) {
    const TinyCase& c = GetParam();
    pf::PoolStats s = RunPolicy(c.policy, 3, MakeTrace(kTiny));
    EXPECT_EQ(pf::PoolLine(c.policy, 3, s), c.expected_line);
}

TEST_P(TinyTraceTest, SameResultFromFile) {
    const TinyCase& c = GetParam();
    auto trace = pf::ReadTrace(std::string(PAGEFORGE_DATA_DIR) + "/traces/tiny.trace");
    ASSERT_EQ(trace.size(), 24u);
    pf::PoolStats s = RunPolicy(c.policy, 3, trace);
    EXPECT_EQ(pf::PoolLine(c.policy, 3, s), c.expected_line);
}

INSTANTIATE_TEST_SUITE_P(AllPolicies, TinyTraceTest,
                         ::testing::Values(TinyCase{"lru", "lru,3,4,20,17,4,0.1667"},
                                           TinyCase{"clock", "clock,3,3,21,18,4,0.1250"},
                                           TinyCase{"lru2", "lru2,3,9,15,12,3,0.3750"},
                                           TinyCase{"arc", "arc,3,6,18,15,4,0.2500"}),
                         [](const ::testing::TestParamInfo<TinyCase>& info) { return std::string(info.param.policy); });

TEST(Lru, EvictsLeastRecentlyUsed) {
    // 1 is used again before 3 comes, so 2 is the oldest and gets evicted
    pf::PoolStats s = RunPolicy("lru", 2, MakeTrace("1R 2R 1R 3R 1R 2R"));
    EXPECT_EQ(s.hits, 2u);  // 1R (2nd) and 1R (3rd)
    EXPECT_EQ(s.misses, 4u);
}

TEST(Clock, SecondChanceAndHandPosition) {
    pf::ClockPolicy clock(3);
    for (int p : {1, 2, 3}) clock.RecordAccess(p);  // frames 0,1,2, all bits 1
    // all bits are 1: hand clears them all, comes back to frame 0 -> victim 1
    EXPECT_EQ(clock.Evict(), 1);
    clock.Remove(1);
    clock.RecordAccess(4);  // takes frame 0, hand is now at frame 1
    // frame 1 (page 2) has bit 0 now, so it is the next victim
    EXPECT_EQ(clock.Evict(), 2);
}

TEST(Lru2, PageWithOneAccessGoesFirst) {
    pf::Lru2Policy lru2;
    lru2.RecordAccess(1);  // t=0
    lru2.RecordAccess(1);  // t=1, page 1 now has 2 accesses
    lru2.RecordAccess(2);  // t=2, page 2 has only 1
    EXPECT_EQ(lru2.Evict(), 2);
}

TEST(Lru2, OldestSecondAccessGoesFirst) {
    pf::Lru2Policy lru2;
    for (int p : {1, 2, 1, 2}) lru2.RecordAccess(p);  // 2nd most recent: page 1 -> t=0, page 2 -> t=1
    EXPECT_EQ(lru2.Evict(), 1);
}

TEST(Arc, GhostHitInB1GoesToT2AndRaisesP) {
    // c = 2. After "1 1 2 3", page 2 is in B1. The next 2 is a B1 hit:
    // p goes from 0 to 1 and page 2 must go into T2 (case II of the paper).
    // Then 4 is a new page and REPLACE takes the LRU of T2, which is page 2,
    // so page 3 (still in T1) is a hit at the end.
    auto arc = std::make_unique<pf::ArcPolicy>(2);
    pf::ArcPolicy* raw = arc.get();
    pf::BufferPool pool(2, *arc);
    pool.Run(MakeTrace("1R 1R 2R 3R 2R"));
    EXPECT_DOUBLE_EQ(raw->Target(), 1.0);
    pool.Run(MakeTrace("4R 3R"));
    EXPECT_EQ(pool.Stats().hits, 2u);  // second 1R and the last 3R
}

TEST(BufferPool, WriteBackOnlyForDirtyPages) {
    pf::PoolStats s = RunPolicy("lru", 1, MakeTrace("1W 2R 1R 2R"));
    EXPECT_EQ(s.evictions, 3u);
    EXPECT_EQ(s.writebacks, 1u);  // only the first eviction of page 1 was dirty
}

TEST(BufferPool, PagesLeftAtEndAreNotFlushed) {
    pf::PoolStats s = RunPolicy("lru", 4, MakeTrace("1W 2W 3W"));
    EXPECT_EQ(s.writebacks, 0u);
    EXPECT_EQ(s.evictions, 0u);
}

TEST(BufferPool, EmptyTraceGivesZeroRatio) {
    EXPECT_EQ(pf::PoolLine("lru", 3, pf::PoolStats{}), "lru,3,0,0,0,0,0.0000");
}

TEST(Args, ParseFramesRejectsBadValues) {
    EXPECT_EQ(pf::ParseFrames("128"), 128u);
    EXPECT_THROW(pf::ParseFrames("0"), std::invalid_argument);
    EXPECT_THROW(pf::ParseFrames("-1"), std::invalid_argument);
    EXPECT_THROW(pf::ParseFrames("3abc"), std::invalid_argument);
    EXPECT_THROW(pf::ParseFrames(""), std::invalid_argument);
}

TEST(Args, UnknownPolicyThrows) {
    EXPECT_THROW(pf::MakePolicy("fifo", 3), std::invalid_argument);
}

}  // namespace
