// MorphLink (Nov 12 2026): RANDROYD tells every MORPH that it just rolled / mutated the rack, so MORPH re-captures the
// knobs it holds into the slot it last recalled and never drags a rolled rack back (docs/morph.md, Nick's decision).
// A counter, bumped on the UI thread; each MORPH panel compares it in step().
#pragma once
#include <atomic>

namespace morphlink {
inline std::atomic<int>& gen() { static std::atomic<int> g{0}; return g; }
inline void bump() { gen().fetch_add(1); }
}  // namespace morphlink
