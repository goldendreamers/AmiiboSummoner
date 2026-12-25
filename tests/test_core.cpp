#include <cassert>
#include <cstdio>
#include "../source/program/amiibo_core.hpp"
using namespace amiibo;
static u64 s_seed = 1;
static u64 Rng() { return s_seed = s_seed * 6364136223846793005ull + 1442695040888963407ull; }

int main() {
    ModelInfo m; FillModelInfo(&m, 0x01020304050607ABull);
    assert(m.character_id[0] == 1 && m.character_id[2] == 3 && m.nfp_type == 4);
    assert(m.numbering_id == 0x0506 && m.series_id == 7);

    Device d; bool gone;
    assert(d.StartDetection() == ResultWrongDeviceState);
    d.Initialize();
    assert(!d.Summon(2, Rng));
    TagInfo a, b;
    assert(d.StartDetection() == 0 && d.Summon(2, Rng));
    assert(d.GetModelInfo(&m) == ResultWrongDeviceState);
    assert(d.Mount() == 0 && d.GetTagInfo(&a) == 0 && d.GetModelInfo(&m) == 0 && m.series_id == 0);
    assert(a.uid[0] == 0x04 && a.uid_length == 7);
    assert(d.Unmount() == 0 && d.StopDetection(&gone) == 0 && gone);
    assert(d.StartDetection() == 0 && d.Summon(2, Rng) && d.GetTagInfo(&b) == 0);
    assert(std::memcmp(a.uid, b.uid, 7) != 0);
    assert(ConfigValue("{\"clock_offset_days\": -3, \"persistent_uid\":true}", "clock_offset_days", 0) == -3);
    assert(ConfigValue("{\"persistent_uid\":true}", "persistent_uid", 0) == 1 && ConfigValue("{}", "x", 7) == 7);

    /* app area survives a re-summon and keeps the UID */
    u8 in[4] = {9, 8, 7, 6}, out[0xD8]; u32 n;
    Device e; e.Initialize();
    assert(e.StartDetection() == 0 && e.Summon(5, Rng) && e.Mount() == 0);
    assert(e.OpenAppArea(1) == ResultNoAppArea && e.CreateAppArea(1, in, 4, false) == 0);
    assert(e.CreateAppArea(1, in, 4, false) == ResultAppAreaExists);
    const SaveData saved = *e.TakeDirty();
    assert(!e.TakeDirty() && e.StopDetection(&gone) == 0);
    assert(e.StartDetection() == 0 && e.Summon(5, Rng, &saved) && e.Mount() == 0);
    TagInfo t; assert(e.GetTagInfo(&t) == 0 && std::memcmp(t.uid, saved.uid, 7) == 0);
    assert(e.OpenAppArea(2) == ResultWrongAppId && e.OpenAppArea(1) == 0);
    assert(e.GetAppArea(out, &n, sizeof(out)) == 0 && n == 0xD8 && std::memcmp(out, in, 4) == 0);
    assert(e.SetAppArea(in, 0x100) == ResultInvalidArgument);
    std::puts("core tests OK");
}
