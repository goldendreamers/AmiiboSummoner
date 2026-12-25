#pragma once
/* libnx-free virtual amiibo logic, so host tests can build it. */
#include <cstdint>
#include <cstddef>
#include <cstring>

namespace amiibo {

using u8 = std::uint8_t; using u16 = std::uint16_t; using u32 = std::uint32_t; using u64 = std::uint64_t;
using RandomFn = u64 (*)();

/* Layouts match nn::nfp (same as libnx nfc.h). */
struct TagInfo { u8 uid[10]; u8 uid_length; u8 r0[0x15]; u32 protocol; u32 tag_type; u8 r1[0x30]; };
struct CommonInfo { u16 year; u8 month; u8 day; u16 write_counter; u16 version; u32 app_area_size; u8 r[0x34]; };
struct ModelInfo { u8 character_id[3]; u8 series_id; u16 numbering_id; u8 nfp_type; u8 r[0x39]; };
static_assert(sizeof(TagInfo) == 0x58 && sizeof(CommonInfo) == 0x40 && sizeof(ModelInfo) == 0x40);

constexpr u32 AppAreaSize = 0xD8;

/* saves/<amiibo_id>.bin */
struct SaveData {
    u32 magic = Magic;
    u8 uid[7] = {};
    u8 has_area = 0;
    u32 app_id = 0;
    u8 area[AppAreaSize] = {};
    static constexpr u32 Magic = 0x31564D41; /* "AMV1" */
};
static_assert(sizeof(SaveData) == 0xE8);

/* Integer value of "key" in a flat JSON object; fallback if absent. true/false read as 1/0. */
inline long ConfigValue(const char* json, const char* key, long fallback) {
    const std::size_t n = std::strlen(key);
    for (const char* p = std::strchr(json, '"'); p; p = std::strchr(p + 1, '"')) {
        if (std::strncmp(p + 1, key, n) != 0 || p[n + 1] != '"') continue;
        for (p += n + 2; *p == ' ' || *p == ':' || *p == '\t' || *p == '\n' || *p == '\r'; p++) {}
        if (*p == 't') return 1;
        if (*p == 'f') return 0;
        const bool negative = *p == '-';
        if (negative) p++;
        if (*p < '0' || *p > '9') return fallback;
        long v = 0;
        for (; *p >= '0' && *p <= '9' && v < 1000000; p++) v = v * 10 + (*p - '0');
        return negative ? -v : v;
    }
    return fallback;
}

constexpr u32 NfpResult(u32 desc) { return 115u | (desc << 9); }
constexpr u32 ResultSuccess = 0;
constexpr u32 ResultInvalidArgument = NfpResult(65);
constexpr u32 ResultWrongDeviceState = NfpResult(73);
constexpr u32 ResultNotRegistered = NfpResult(120);
constexpr u32 ResultNoAppArea = NfpResult(128);
constexpr u32 ResultWrongAppId = NfpResult(152);
constexpr u32 ResultAppAreaExists = NfpResult(168);

enum class DeviceState : u32 { Initialized, Searching, TagFound, TagRemoved, TagMounted, Unavailable, Finalized };

struct Uid { u8 b[7]; };

inline Uid MakeUid(RandomFn rng) {
    Uid u{};
    u.b[0] = 0x04; /* NXP */
    u64 r = rng();
    for (int i = 1; i < 7; i++) u.b[i] = static_cast<u8>(r >> (8 * i));
    return u;
}

inline void FillTagInfo(TagInfo* out, const Uid& uid) {
    std::memset(out, 0, sizeof(*out));
    std::memcpy(out->uid, uid.b, sizeof(uid.b));
    out->uid_length = 7;
    out->protocol = 0xFFFFFFFF;
    out->tag_type = 0xFFFFFFFF;
}

/* id is the 8-byte amiibo_id read big-endian, e.g. Mario (Smash) = 0x0000000000000002. */
inline void FillModelInfo(ModelInfo* out, u64 id) {
    auto at = [id](int i) { return static_cast<u8>(id >> (56 - 8 * i)); };
    std::memset(out, 0, sizeof(*out));
    for (int i = 0; i < 3; i++) out->character_id[i] = at(i);
    out->nfp_type = at(3);
    out->numbering_id = static_cast<u16>((at(4) << 8) | at(5));
    out->series_id = at(6);
}

inline void FillCommonInfo(CommonInfo* out) {
    std::memset(out, 0, sizeof(*out));
    out->year = 2026; out->month = 1; out->day = 1;
    out->app_area_size = AppAreaSize;
}

/* Virtual NFC device. Methods that change tag presence tell the caller which event to signal. */
class Device {
  public:
    u64 amiibo_id = 0x0000000000000002;

    void Initialize() { m_state = DeviceState::Initialized; m_init = true; }
    void Finalize() { m_state = DeviceState::Finalized; m_init = false; }
    bool IsInitialized() const { return m_init; }
    DeviceState State() const { return m_state; }

    u32 StartDetection() {
        if (!m_init || (m_state != DeviceState::Initialized && m_state != DeviceState::TagRemoved))
            return ResultWrongDeviceState;
        m_state = DeviceState::Searching;
        return ResultSuccess;
    }
    /* Present the chosen figure. True: signal the activate event. */
    /* saved: this figure's file, if any. Its UID is reused when it holds game data. */
    bool Summon(u64 id, RandomFn rng, const SaveData* saved = nullptr, bool keepUid = false) {
        if (m_state != DeviceState::Searching) return false;
        amiibo_id = id;
        const bool valid = saved && saved->magic == SaveData::Magic;
        m_save = valid ? *saved : SaveData{};
        if (valid && (m_save.has_area || keepUid)) std::memcpy(m_uid.b, m_save.uid, 7);
        else m_uid = MakeUid(rng);
        std::memcpy(m_save.uid, m_uid.b, 7);
        m_open = false;
        m_dirty = keepUid && !valid;
        m_state = DeviceState::TagFound;
        return true;
    }
    /* deactivate is set if a tag was present. */
    u32 StopDetection(bool* deactivate) {
        *deactivate = HasTag();
        if (!m_init) return ResultWrongDeviceState;
        m_state = DeviceState::Initialized;
        return ResultSuccess;
    }
    u32 Mount() { return Move(DeviceState::TagFound, DeviceState::TagMounted); }
    u32 Unmount() { m_open = false; return Move(DeviceState::TagMounted, DeviceState::TagFound); }

    /* ---- application area ---- */
    u32 OpenAppArea(u32 appId) {
        if (m_state != DeviceState::TagMounted) return ResultWrongDeviceState;
        if (!m_save.has_area) return ResultNoAppArea;
        if (m_save.app_id != appId) return ResultWrongAppId;
        m_open = true;
        return ResultSuccess;
    }
    u32 CreateAppArea(u32 appId, const void* data, u64 size, bool replace) {
        if (m_state != DeviceState::TagMounted) return ResultWrongDeviceState;
        if (m_save.has_area && !replace) return ResultAppAreaExists;
        if (!data || size > AppAreaSize) return ResultInvalidArgument;
        m_save.has_area = 1;
        m_save.app_id = appId;
        Store(data, size);
        return ResultSuccess;
    }
    u32 GetAppArea(void* out, u32* outSize, u64 size) const {
        if (m_state != DeviceState::TagMounted) return ResultWrongDeviceState;
        if (!m_open) return ResultNoAppArea;
        if (!out || !outSize) return ResultInvalidArgument;
        *outSize = static_cast<u32>(size < AppAreaSize ? size : AppAreaSize);
        std::memcpy(out, m_save.area, *outSize);
        return ResultSuccess;
    }
    u32 SetAppArea(const void* data, u64 size) {
        if (m_state != DeviceState::TagMounted) return ResultWrongDeviceState;
        if (!m_open) return ResultNoAppArea;
        if (!data || size > AppAreaSize) return ResultInvalidArgument;
        Store(data, size);
        return ResultSuccess;
    }
    u32 DeleteAppArea() {
        if (m_state != DeviceState::TagMounted) return ResultWrongDeviceState;
        if (!m_save.has_area) return ResultNoAppArea;
        m_save = SaveData{};
        std::memcpy(m_save.uid, m_uid.b, 7);
        m_open = false;
        m_dirty = true;
        return ResultSuccess;
    }
    /* The data to write out, or null if nothing changed. */
    const SaveData* TakeDirty() {
        if (!m_dirty) return nullptr;
        m_dirty = false;
        return &m_save;
    }

    u32 GetTagInfo(TagInfo* out) const {
        if (!out) return ResultInvalidArgument;
        if (!HasTag()) return ResultWrongDeviceState;
        FillTagInfo(out, m_uid);
        return ResultSuccess;
    }
    u32 GetModelInfo(ModelInfo* out) const {
        if (!out) return ResultInvalidArgument;
        if (m_state != DeviceState::TagMounted) return ResultWrongDeviceState;
        FillModelInfo(out, amiibo_id);
        return ResultSuccess;
    }
    u32 GetCommonInfo(CommonInfo* out) const {
        if (!out) return ResultInvalidArgument;
        if (m_state != DeviceState::TagMounted) return ResultWrongDeviceState;
        FillCommonInfo(out);
        return ResultSuccess;
    }

  private:
    bool HasTag() const { return m_state == DeviceState::TagFound || m_state == DeviceState::TagMounted; }
    u32 Move(DeviceState from, DeviceState to) {
        if (m_state != from) return ResultWrongDeviceState;
        m_state = to;
        return ResultSuccess;
    }
    void Store(const void* data, u64 size) {
        std::memset(m_save.area, 0, AppAreaSize);
        std::memcpy(m_save.area, data, size);
        m_dirty = true;
    }
    SaveData m_save{};
    bool m_open = false, m_dirty = false;
    DeviceState m_state = DeviceState::Finalized;
    bool m_init = false;
    Uid m_uid{};
};

} // namespace amiibo
