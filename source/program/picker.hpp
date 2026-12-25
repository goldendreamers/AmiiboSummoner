#pragma once
#include <cstdint>

namespace amiibo {
uintptr_t FindByPrefix(const char* prefix, bool exact = false);
bool SummonChoice(std::uint64_t id); /* nfp_hook.cpp */

bool PickerReady(); /* a frame has been presented, so the menu can be drawn */
void PickerOpen();
void PickerClose();
void InstallPickerHooks();
}
