#include "lib.hpp"
#include "picker.hpp"
#include "storage.hpp"

namespace amiibo {
namespace {

struct FileHandle { u64 value; };
struct WriteOption { int flags; };
struct PosixTime { s64 value; };

u32 (*s_mount)(const char*);
u32 (*s_open)(FileHandle*, const char*, int);
u32 (*s_read)(u64*, FileHandle, s64, void*, u64);
u32 (*s_write)(FileHandle, s64, const void*, u64, const WriteOption&);
u32 (*s_create)(const char*, s64);
u32 (*s_mkdir)(const char*);
void (*s_close)(FileHandle);

bool s_loaded, s_sd, s_keepUid;
s64 s_offsetSeconds;

template <typename F> bool Find(F& f, const char* mangled) {
    f = reinterpret_cast<F>(FindByPrefix(mangled, true));
    return f != nullptr;
}

HOOK_DEFINE_TRAMPOLINE(Clock) {
    static u32 Callback(PosixTime* out) {
        const u32 r = Orig(out);
        if (r == 0 && out) out->value += s_offsetSeconds;
        return r;
    }
};

/* "amsd:/amiibo_summoner/saves/0123456789abcdef.bin" */
struct SavePath {
    char text[64] = "amsd:/amiibo_summoner/saves/0000000000000000.bin";
    explicit SavePath(u64 id) {
        char* digits = text + sizeof("amsd:/amiibo_summoner/saves/") - 1;
        for (int i = 0; i < 16; i++) digits[i] = "0123456789abcdef"[(id >> (60 - 4 * i)) & 15];
    }
};

bool ReadAll(const char* path, void* out, u64 size, u64* got) {
    FileHandle file;
    if (!s_sd || s_open(&file, path, 1 /* Read */) != 0) return false;
    const bool ok = s_read(got, file, 0, out, size) == 0;
    s_close(file);
    return ok;
}

} // namespace

void LoadConfig() {
    if (s_loaded) return;
    s_loaded = true;
    if (!(Find(s_mount, "_ZN2nn2fs19MountSdCardForDebugEPKc") &&
          Find(s_open, "_ZN2nn2fs8OpenFileEPNS0_10FileHandleEPKci") &&
          Find(s_read, "_ZN2nn2fs8ReadFileEPmNS0_10FileHandleElPvm") &&
          Find(s_write, "_ZN2nn2fs9WriteFileENS0_10FileHandleElPKvmRKNS0_11WriteOptionE") &&
          Find(s_create, "_ZN2nn2fs10CreateFileEPKcl") &&
          Find(s_mkdir, "_ZN2nn2fs15CreateDirectoryEPKc") &&
          Find(s_close, "_ZN2nn2fs9CloseFileENS0_10FileHandleE")))
        return;
    if (s_mount("amsd") != 0) return;
    s_sd = true;
    s_mkdir("amsd:/amiibo_summoner"); /* "already exists" is fine */
    s_mkdir("amsd:/amiibo_summoner/saves");

    char json[512] = {};
    u64 got = 0;
    if (!ReadAll("amsd:/amiibo_summoner/config.json", json, sizeof(json) - 1, &got)) return;
    s_keepUid = ConfigValue(json, "persistent_uid", 0) != 0;
    s_offsetSeconds = ConfigValue(json, "clock_offset_days", 0) * 86400L;
    if (s_offsetSeconds) {
        const uintptr_t at = FindByPrefix("_ZN2nn4time23StandardUserSystemClock14GetCurrentTimeEPNS0_9PosixTimeE", true);
        if (at) Clock::InstallAtPtr(at);
    }
}

bool KeepUid() { return s_keepUid; }

bool ReadSave(u64 id, SaveData* out) {
    LoadConfig();
    u64 got = 0;
    return ReadAll(SavePath(id).text, out, sizeof(*out), &got) && got == sizeof(*out) && out->magic == SaveData::Magic;
}

void WriteSave(u64 id, const SaveData& data) {
    if (!s_sd) return;
    const SavePath path(id);
    s_create(path.text, sizeof(data)); /* fails harmlessly if it exists: the size never changes */
    FileHandle file;
    if (s_open(&file, path.text, 2 /* Write */) != 0) return;
    s_write(file, 0, &data, sizeof(data), WriteOption{1 /* Flush */});
    s_close(file);
}

} // namespace amiibo
