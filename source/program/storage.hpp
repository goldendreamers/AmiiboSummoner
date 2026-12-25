#pragma once
#include "amiibo_core.hpp"

/* sd:/amiibo_summoner/{config.json,saves/<id>.bin}. Every call is a no-op if the SD card is unavailable. */
namespace amiibo {
void LoadConfig(); /* once; also installs the clock hook if configured */
bool KeepUid();
bool ReadSave(u64 id, SaveData* out);
void WriteSave(u64 id, const SaveData& data);
}
