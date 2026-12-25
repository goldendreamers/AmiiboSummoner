#pragma once
#include <cstdint>

namespace amiibo {
/* Installs the virtual nn::nfp hooks. Returns how many symbols were hooked (0: game has no nfp). */
int InstallNfpHooks();
std::uint64_t HardwareRandom();
}
