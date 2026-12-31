// SPDX-License-Identifier: AGPL-3.0-only
// Counts allocations on request. In a file of its own: inlined into the tests, GCC takes the pair for a mismatch.
#include <cstdlib>
#include <new>

bool gCounting = false;
int gAllocations = 0;

void* operator new (std::size_t n)
{
    if (gCounting)
        ++gAllocations;
    if (void* p = std::malloc (n ? n : 1))
        return p;
    throw std::bad_alloc();
}
void operator delete (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }
