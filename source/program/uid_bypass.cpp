#include "nfp_hook.hpp"

/* Once-a-day bypass: every summon gets a new UID, seeded from the system counter. */
namespace amiibo {
std::uint64_t HardwareRandom() {
    static std::uint64_t s_state;
    std::uint64_t tick;
    asm volatile("mrs %0, cntpct_el0" : "=r"(tick));
    s_state += 0x9E3779B97F4A7C15ull ^ tick;
    std::uint64_t z = s_state;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}
}
