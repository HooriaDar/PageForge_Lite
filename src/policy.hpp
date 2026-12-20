#pragma once

#include <cstddef>
#include <memory>
#include <string>

namespace pf {

// Common interface for all replacement policies (Table 1 in the brief).
// The buffer pool only talks to a policy through these functions, so a
// policy can be swapped without touching the main loop.
class ReplacementPolicy {
public:
    virtual ~ReplacementPolicy() = default;

    // Called on every access to a resident page, and when a page is loaded.
    virtual void RecordAccess(int page) = 0;

    // Returns the page to remove. Only called when the pool is full.
    virtual int Evict() = 0;

    // Forgets a page that was evicted.
    virtual void Remove(int page) = 0;

    // Number of pages the policy tracks as resident.
    virtual std::size_t Size() const = 0;

    // Extra hook, called on a miss before Evict(). Only ARC needs it,
    // because ARC changes p and its ghost lists based on the page that
    // is coming in. The other policies keep the default (do nothing).
    virtual void BeforeMiss(int /*page*/) {}
};

// Builds a policy from its name: lru, clock, lru2 or arc.
std::unique_ptr<ReplacementPolicy> MakePolicy(const std::string& name, std::size_t frames);

// True if the name is one of the four policies.
bool IsValidPolicy(const std::string& name);

}  // namespace pf
