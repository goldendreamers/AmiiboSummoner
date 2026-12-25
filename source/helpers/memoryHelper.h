#pragma once
/* Allocations come from a fixed pool inside the module; the game's heaps are not used. */
#include <cstddef>
#include <cstring>

namespace Mem {
void Init();
void* Allocate(std::size_t size);
void* AllocateAlign(std::size_t align, std::size_t size);
void Deallocate(void* ptr);
void* Reallocate(void* ptr, std::size_t size);
inline void* Set(void* p, int v, std::size_t n) { return std::memset(p, v, n); }
inline void* Copy(void* d, const void* s, std::size_t n) { return std::memcpy(d, s, n); }
}
