// Declarations of every parallel k-core variant (task T2a), so the driver
// and the tests can call them by one signature. See
// vault/03 Design/Variants.md for what each one is and whose idea it is.
//
// Each variant returns core[v] for all n vertices, which must equal B0's
// answer exactly, and fills o.st with its counters. Timing is done by the
// driver, not inside the variant.

#pragma once

#include "graph.h"
#include "opts.h"

#include <vector>

std::vector<int> jul(const G& g, Opts& o);   // B1: Julienne-style peeling (julienne.cpp, T3)
std::vector<int> smp(const G& g, Opts& o);   // B2: simplified sampling from paper #36 (sample.cpp, T4)
std::vector<int> hyb(const G& g, Opts& o);   // C1: degree-aware hybrid hub update, ours (hybrid.cpp, T5)
std::vector<int> lq (const G& g, Opts& o);   // C2: local queues from paper #36, Tier 2 (lq.cpp, T11)
