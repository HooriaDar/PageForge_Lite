#include <algorithm>
#include <stdexcept>

#include "policies.hpp"

// ARC as in Megiddo and Modha (2003), with c = number of frames.
//
// How the buffer pool calls us on a miss for page x:
//   1. BeforeMiss(x)  - adapt p and trim the ghost lists (cases II, III, IV)
//   2. Evict()        - only if the pool is full, picks the victim (REPLACE)
//   3. Remove(victim) - victim moves from T1/T2 to B1/B2
//   4. RecordAccess(x) - x goes into T1 (new page) or T2 (ghost hit)
// On a hit only RecordAccess(x) is called (case I).

namespace pf {

ArcPolicy::ArcPolicy(std::size_t frames) : c_(frames) {}

std::list<int>& ArcPolicy::ListFor(ListId id) {
    switch (id) {
        case ListId::T1: return t1_;
        case ListId::T2: return t2_;
        case ListId::B1: return b1_;
        case ListId::B2: return b2_;
    }
    throw std::logic_error("ARC: unknown list");
}

void ArcPolicy::PushMru(ListId id, int page) {
    std::list<int>& list = ListFor(id);
    list.push_back(page);
    where_[page] = {id, std::prev(list.end())};
}

void ArcPolicy::Erase(int page) {
    auto found = where_.find(page);
    if (found != where_.end()) {
        ListFor(found->second.list).erase(found->second.it);
        where_.erase(found);
    }
}

void ArcPolicy::DropLru(ListId id) {
    std::list<int>& list = ListFor(id);
    if (!list.empty()) {
        Erase(list.front());
    }
}

void ArcPolicy::BeforeMiss(int page) {
    if (c_ == 0) {
        throw std::logic_error("ARC: zero frames");
    }
    incoming_was_ghost_ = false;
    incoming_from_b2_ = false;
    drop_t1_lru_ = false;

    const double b1 = static_cast<double>(b1_.size());
    const double b2 = static_cast<double>(b2_.size());
    const double c = static_cast<double>(c_);

    auto found = where_.find(page);
    if (found != where_.end() && found->second.list == ListId::B1) {
        // Case II: hit in B1, so T1 should be bigger. p += max(|B2|/|B1|, 1), capped at c.
        p_ = std::min(c, p_ + std::max(b2 / b1, 1.0));
        incoming_was_ghost_ = true;
        return;
    }
    if (found != where_.end() && found->second.list == ListId::B2) {
        // Case III: hit in B2, so T2 should be bigger. p -= max(|B1|/|B2|, 1), floored at 0.
        p_ = std::max(0.0, p_ - std::max(b1 / b2, 1.0));
        incoming_was_ghost_ = true;
        incoming_from_b2_ = true;
        return;
    }

    // Case IV: page is not in any list.
    const std::size_t l1 = t1_.size() + b1_.size();
    const std::size_t total = l1 + t2_.size() + b2_.size();
    if (l1 == c_) {
        if (t1_.size() < c_) {
            DropLru(ListId::B1);  // forget oldest ghost in B1, then REPLACE
        } else {
            drop_t1_lru_ = true;  // |T1| = c and B1 is empty: drop LRU of T1 completely
        }
    } else if (total == 2 * c_) {
        DropLru(ListId::B2);  // all four lists hold 2c pages, forget oldest ghost in B2, then REPLACE
    }
}

int ArcPolicy::Evict() {
    if (t1_.empty() && t2_.empty()) {
        throw std::logic_error("ARC: evict called with no pages");
    }
    if (drop_t1_lru_ || t2_.empty()) {
        return t1_.front();
    }
    if (t1_.empty()) {
        return t2_.front();
    }
    // REPLACE: take from T1 if |T1| > p, or if x came from B2 and |T1| == p.
    const double t1 = static_cast<double>(t1_.size());
    bool from_t1 = t1 > p_ || (incoming_from_b2_ && t1 == p_);
    return from_t1 ? t1_.front() : t2_.front();
}

void ArcPolicy::Remove(int page) {
    auto found = where_.find(page);
    if (found == where_.end()) {
        return;
    }
    ListId list = found->second.list;
    Erase(page);

    if (list == ListId::T1) {
        if (drop_t1_lru_) {
            drop_t1_lru_ = false;  // dropped, not kept as a ghost
        } else {
            PushMru(ListId::B1, page);
        }
    } else if (list == ListId::T2) {
        PushMru(ListId::B2, page);
    }
    // a ghost page that is removed is just forgotten
}

void ArcPolicy::RecordAccess(int page) {
    auto found = where_.find(page);
    if (found != where_.end() && (found->second.list == ListId::T1 || found->second.list == ListId::T2)) {
        // Case I: hit in T1 or T2, move to the most recent end of T2.
        Erase(page);
        PushMru(ListId::T2, page);
        return;
    }

    // Page is being loaded after a miss.
    Erase(page);  // take it out of B1/B2 if it was a ghost
    if (incoming_was_ghost_) {
        PushMru(ListId::T2, page);  // cases II and III
    } else {
        PushMru(ListId::T1, page);  // case IV
    }
    incoming_was_ghost_ = false;
    incoming_from_b2_ = false;
}

std::size_t ArcPolicy::Size() const {
    return t1_.size() + t2_.size();
}

}  // namespace pf
