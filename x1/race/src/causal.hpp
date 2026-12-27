#pragma once
#include "race/solver.hpp"

namespace race::internal::causal {
// Equal nonnegative ranks denote identical finish distributions on a
// board having a causal earliest-finishing strategy. Off has rank zero.
std::optional<Int> exact(Board x,Board y,bool matched);
bool policy(Result& b,bool matched);
} // namespace race::internal::causal
