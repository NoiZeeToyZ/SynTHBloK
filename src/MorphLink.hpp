#pragma once
#include <atomic>

namespace morphlink {
inline std::atomic<int>& gen() { static std::atomic<int> g{0}; return g; }
inline void bump() { gen().fetch_add(1); }
}
