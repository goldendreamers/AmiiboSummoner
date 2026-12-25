#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include "../source/helpers/arena.hpp"
int main() {
    alignas(4096) static unsigned char pool[1 << 22];
    Arena a; a.Init(pool, sizeof(pool));
    struct Live { unsigned char* p; std::size_t n; unsigned char tag; };
    std::vector<Live> live;
    for (int i = 0; i < 100000; i++) {
        if (live.size() < 100 && std::rand() % 2) {
            std::size_t n = 1 + std::rand() % 5000, al = std::size_t(1) << (std::rand() % 13);
            auto* p = static_cast<unsigned char*>(a.Allocate(n, al));
            assert(p && reinterpret_cast<std::uintptr_t>(p) % al == 0 && p + n <= pool + sizeof(pool));
            std::memset(p, i & 255, n);
            live.push_back({p, n, static_cast<unsigned char>(i)});
        } else if (!live.empty()) {
            std::size_t k = std::rand() % live.size();
            for (std::size_t j = 0; j < live[k].n; j++) assert(live[k].p[j] == live[k].tag);
            a.Free(live[k].p);
            live.erase(live.begin() + k);
        }
    }
    for (auto& l : live) a.Free(l.p);
    assert(a.head->size == sizeof(pool) - sizeof(Arena::Block) && !a.head->next);
    std::puts("arena tests OK");
}
