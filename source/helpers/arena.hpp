#pragma once
/* Small first-fit allocator over a fixed buffer. libnx-free for host tests. Single-threaded use. */
#include <cstddef>
#include <cstdint>
#include <cstring>

struct Arena {
    struct alignas(16) Block { std::size_t size; Block* next; bool used; };
    Block* head = nullptr;

    void Init(void* memory, std::size_t size) {
        head = static_cast<Block*>(memory);
        *head = {size - sizeof(Block), nullptr, false};
    }

    void* Allocate(std::size_t size, std::size_t align = 16) {
        if (align < 16) align = 16;
        size = (size + 15) & ~std::size_t(15);
        for (Block* b = head; b; b = b->next) {
            if (b->used) continue;
            const auto start = reinterpret_cast<std::uintptr_t>(b + 1);
            auto data = (start + align - 1) & ~(align - 1);
            /* a gap before the data must be big enough to stay a block of its own */
            while (data != start && data - start < sizeof(Block) + 16) data += align;
            const std::size_t gap = data - start;
            if (gap + size > b->size) continue;
            if (gap) b = Split(b, gap - sizeof(Block));
            if (b->size >= size + sizeof(Block) + 16) Split(b, size);
            b->used = true;
            return b + 1;
        }
        return nullptr;
    }

    void Free(void* p) {
        if (!p) return;
        (static_cast<Block*>(p) - 1)->used = false;
        for (Block* b = head; b && b->next;) {
            if (!b->used && !b->next->used) {
                b->size += sizeof(Block) + b->next->size;
                b->next = b->next->next;
            } else b = b->next;
        }
    }

    void* Reallocate(void* p, std::size_t size) {
        if (!p) return Allocate(size);
        void* n = Allocate(size);
        if (!n) return nullptr;
        const std::size_t old = (static_cast<Block*>(p) - 1)->size;
        std::memcpy(n, p, old < size ? old : size);
        Free(p);
        return n;
    }

  private:
    /* Cut b to `keep` bytes; returns the new free block after it. */
    static Block* Split(Block* b, std::size_t keep) {
        auto* rest = reinterpret_cast<Block*>(reinterpret_cast<char*>(b + 1) + keep);
        *rest = {b->size - keep - sizeof(Block), b->next, false};
        b->size = keep;
        b->next = rest;
        return rest;
    }
};
static_assert(sizeof(Arena::Block) % 16 == 0);
