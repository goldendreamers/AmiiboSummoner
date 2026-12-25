#include "lib.hpp"
#include "arena.hpp"
#include "memoryHelper.h"

namespace Mem {
namespace {
constexpr std::size_t PoolSize = 12 * 1024 * 1024;
alignas(0x1000) char s_pool[PoolSize];
Arena s_arena;

void* Check(void* p) {
    if (!p) {
        constexpr char text[] = "[amiibo] out of memory";
        svcOutputDebugString(text, sizeof(text) - 1);
        EXL_ABORT("AmiiboSummoner pool exhausted");
    }
    return p;
}
}
void Init() { if (!s_arena.head) s_arena.Init(s_pool, PoolSize); }
void* Allocate(std::size_t size) { return Check(s_arena.Allocate(size)); }
void* AllocateAlign(std::size_t align, std::size_t size) { return Check(s_arena.Allocate((size + align - 1) & ~(align - 1), align)); }
void Deallocate(void* ptr) { s_arena.Free(ptr); }
void* Reallocate(void* ptr, std::size_t size) { return Check(s_arena.Reallocate(ptr, size)); }
}
