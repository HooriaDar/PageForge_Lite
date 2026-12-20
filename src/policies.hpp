#pragma once

#include <cstddef>
#include <list>
#include <optional>
#include <unordered_map>
#include <vector>

#include "policy.hpp"

namespace pf {

// LRU: evict the least recently used page.
// The list is kept in order, oldest at the front, newest at the back.
class LruPolicy : public ReplacementPolicy {
public:
    void RecordAccess(int page) override;
    int Evict() override;
    void Remove(int page) override;
    std::size_t Size() const override;

private:
    std::list<int> order_;
    std::unordered_map<int, std::list<int>::iterator> position_;
};

// Clock: N frames in a ring, one reference bit per frame, and a hand.
class ClockPolicy : public ReplacementPolicy {
public:
    explicit ClockPolicy(std::size_t frames);
    void RecordAccess(int page) override;
    int Evict() override;
    void Remove(int page) override;
    std::size_t Size() const override;

private:
    std::vector<std::optional<int>> frame_page_;  // page in each frame (empty if free)
    std::vector<bool> ref_bit_;
    std::size_t hand_ = 0;
    std::optional<std::size_t> victim_frame_;  // frame freed by the last Evict()
    std::unordered_map<int, std::size_t> frame_of_;
};

// LRU-2: keeps the last two access times of each resident page.
class Lru2Policy : public ReplacementPolicy {
public:
    void RecordAccess(int page) override;
    int Evict() override;
    void Remove(int page) override;
    std::size_t Size() const override;

private:
    struct History {
        std::size_t last;   // most recent access time
        std::size_t prev;   // second most recent time (same as last when count == 1)
        std::size_t count;  // number of accesses since the page was loaded
    };
    std::unordered_map<int, History> history_;
    std::size_t clock_ = 0;  // access number, goes up by one on every access
};

// ARC (Megiddo and Modha). T1 and T2 hold resident pages, B1 and B2 are
// ghost lists that only remember page ids. p is the target size of T1.
class ArcPolicy : public ReplacementPolicy {
public:
    explicit ArcPolicy(std::size_t frames);
    void BeforeMiss(int page) override;
    void RecordAccess(int page) override;
    int Evict() override;
    void Remove(int page) override;
    std::size_t Size() const override;

    // used by the tests to check p
    double Target() const { return p_; }

private:
    enum class ListId { T1, T2, B1, B2 };
    struct Entry {
        ListId list;
        std::list<int>::iterator it;
    };

    std::list<int>& ListFor(ListId id);
    void PushMru(ListId id, int page);  // add page at the most recent end
    void Erase(int page);               // remove page from whatever list it is in
    void DropLru(ListId id);            // forget the least recent page of a list

    std::size_t c_;
    double p_ = 0.0;
    std::list<int> t1_, t2_, b1_, b2_;  // front = least recent, back = most recent
    std::unordered_map<int, Entry> where_;

    // Set by BeforeMiss() for the page that is being loaded.
    bool incoming_was_ghost_ = false;  // page was in B1 or B2, so it goes to T2
    bool incoming_from_b2_ = false;    // used for the tie rule in REPLACE
    bool drop_t1_lru_ = false;         // |T1| = c and B1 empty: LRU of T1 is dropped, not ghosted
};

}  // namespace pf
