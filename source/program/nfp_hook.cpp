#include "lib.hpp"
#include <lib/reloc/reloc.hpp>
#include "amiibo_core.hpp"
#include "nfp_hook.hpp"
#include "picker.hpp"
#include "storage.hpp"

/* Signatures follow open-ead/nnheaders include/nn/nfp/nfp.h. Originals are never called. */
namespace amiibo {

/* Defined symbol whose mangled name starts with prefix, in any loaded module. */
uintptr_t FindByPrefix(const char* prefix, bool exact) {
    const std::size_t len = std::strlen(prefix) + (exact ? 1 : 0);
    for (int i = static_cast<int>(exl::util::ModuleIndex::Start); i < static_cast<int>(exl::util::ModuleIndex::End); i++) {
        auto index = static_cast<exl::util::ModuleIndex>(i);
        if (!exl::util::HasModule(index)) continue;
        auto module = exl::reloc::impl::GetModuleRuntime(index);
        for (std::size_t s = 0; s < module->hash_nchain_value; s++) {
            const auto& sym = module->dynsym[s];
            if (sym.st_shndx && sym.st_value && std::strncmp(module->dynstr + sym.st_name, prefix, len) == 0)
                return reinterpret_cast<uintptr_t>(module->module_base) + sym.st_value;
        }
    }
    return 0;
}

namespace {

struct DeviceHandle { u64 id; };
struct SystemEvent; /* nn::os::SystemEventType, storage owned by the game */

Device s_device;
SystemEvent* s_activate;
SystemEvent* s_deactivate;
u32 (*s_createEvent)(SystemEvent*, u32 clearMode, bool interProcess);
void (*s_signalEvent)(SystemEvent*);

void Attach(SystemEvent** slot, SystemEvent* event) {
    s_createEvent(event, 1 /* AutoClear */, false);
    *slot = event;
}
void Signal(SystemEvent* event) { if (event) s_signalEvent(event); }

#define HOOK(name, ret, params, ...) \
    HOOK_DEFINE_REPLACE(name) { static ret Callback params { __VA_ARGS__ } };

void Persist() { if (const SaveData* d = s_device.TakeDirty()) WriteSave(s_device.amiibo_id, *d); }

HOOK(Initialize, u32, (), LoadConfig(); s_device.Initialize(); return ResultSuccess;)
HOOK(Finalize, u32, (), s_device.Finalize(); s_activate = s_deactivate = nullptr; return ResultSuccess;)
HOOK(ListDevices, u32, (DeviceHandle* out, int* total, int count),
    if (!out || !total || count < 1) return ResultInvalidArgument;
    out[0].id = 0x20; *total = 1; return ResultSuccess;)
HOOK(StartDetection, u32, (const DeviceHandle&),
    u32 r = s_device.StartDetection();
    if (r == ResultSuccess) { if (PickerReady()) PickerOpen(); else SummonChoice(s_device.amiibo_id); }
    return r;)
HOOK(StopDetection, u32, (const DeviceHandle&),
    PickerClose(); bool gone; u32 r = s_device.StopDetection(&gone); if (gone) Signal(s_deactivate); return r;)
HOOK(Mount, u32, (const DeviceHandle&, u32, u32), return s_device.Mount();)
HOOK(Unmount, u32, (const DeviceHandle&), Persist(); return s_device.Unmount();)
HOOK(GetTagInfo, u32, (TagInfo* out, const DeviceHandle&), return s_device.GetTagInfo(out);)
HOOK(GetModelInfo, u32, (ModelInfo* out, const DeviceHandle&), return s_device.GetModelInfo(out);)
HOOK(GetCommonInfo, u32, (CommonInfo* out, const DeviceHandle&), return s_device.GetCommonInfo(out);)
HOOK(GetRegisterInfo, u32, (void*, const DeviceHandle&), return ResultNotRegistered;)
HOOK(AttachActivateEvent, u32, (SystemEvent* e, const DeviceHandle&), Attach(&s_activate, e); return ResultSuccess;)
HOOK(AttachDeactivateEvent, u32, (SystemEvent* e, const DeviceHandle&), Attach(&s_deactivate, e); return ResultSuccess;)
HOOK(AttachAvailability, u32, (SystemEvent* e), s_createEvent(e, 1, false); return ResultSuccess;)
HOOK(GetState, u32, (), return s_device.IsInitialized() ? 1u : 0u;)
HOOK(GetDeviceState, u32, (const DeviceHandle&), return static_cast<u32>(s_device.State());)
HOOK(GetNpadId, u32, (u32* out, const DeviceHandle&), if (out) *out = 0; return ResultSuccess;)
HOOK(OpenAppArea, u32, (const DeviceHandle&, u32 appId), return s_device.OpenAppArea(appId);)
HOOK(CreateAppArea, u32, (const DeviceHandle&, u32 appId, const void* data, u64 size),
    u32 r = s_device.CreateAppArea(appId, data, size, false); Persist(); return r;)
HOOK(RecreateAppArea, u32, (const DeviceHandle&, u32 appId, const void* data, u64 size),
    u32 r = s_device.CreateAppArea(appId, data, size, true); Persist(); return r;)
HOOK(GetAppArea, u32, (void* out, u32* outSize, const DeviceHandle&, u64 size), return s_device.GetAppArea(out, outSize, size);)
HOOK(SetAppArea, u32, (const DeviceHandle&, const void* data, u64 size), return s_device.SetAppArea(data, size);)
HOOK(DeleteAppArea, u32, (const DeviceHandle&), u32 r = s_device.DeleteAppArea(); Persist(); return r;)
HOOK(GetAppAreaSize, u32, (), return AppAreaSize;)
HOOK(Flush, u32, (const DeviceHandle&), Persist(); return ResultSuccess;)

template <typename Hook>
int Install(const char* prefix) {
    const uintptr_t address = FindByPrefix(prefix);
    if (!address) return 0;
    Hook::InstallAtPtr(address);
    return 1;
}

} // namespace

bool SummonChoice(std::uint64_t id) {
    s_device.amiibo_id = id;
    SaveData saved;
    const bool have = ReadSave(id, &saved);
    if (!s_device.Summon(id, HardwareRandom, have ? &saved : nullptr, KeepUid())) return false;
    Persist();
    Signal(s_activate);
    return true;
}

int InstallNfpHooks() {
    s_createEvent = reinterpret_cast<decltype(s_createEvent)>(FindByPrefix("_ZN2nn2os17CreateSystemEventE"));
    s_signalEvent = reinterpret_cast<decltype(s_signalEvent)>(FindByPrefix("_ZN2nn2os17SignalSystemEventE"));
    if (!s_createEvent || !s_signalEvent) return 0;

    int n = 0;
#define NFP(hook, mangled) n += Install<hook>("_ZN2nn3nfp" mangled "E")
    NFP(Initialize, "10Initialize");
    NFP(Finalize, "8Finalize");
    NFP(ListDevices, "11ListDevices");
    NFP(StartDetection, "14StartDetection");
    NFP(StopDetection, "13StopDetection");
    NFP(Mount, "5Mount");
    NFP(Unmount, "7Unmount");
    NFP(GetTagInfo, "10GetTagInfo");
    NFP(GetModelInfo, "12GetModelInfo");
    NFP(GetCommonInfo, "13GetCommonInfo");
    NFP(GetRegisterInfo, "15GetRegisterInfo");
    NFP(AttachActivateEvent, "19AttachActivateEvent");
    NFP(AttachDeactivateEvent, "21AttachDeactivateEvent");
    NFP(AttachAvailability, "29AttachAvailabilityChangeEvent");
    NFP(GetState, "8GetState");
    NFP(GetDeviceState, "14GetDeviceState");
    NFP(GetNpadId, "9GetNpadId");
    NFP(OpenAppArea, "19OpenApplicationArea");
    NFP(GetAppArea, "18GetApplicationArea");
    NFP(SetAppArea, "18SetApplicationArea");
    NFP(CreateAppArea, "21CreateApplicationArea");
    NFP(RecreateAppArea, "23RecreateApplicationArea");
    NFP(DeleteAppArea, "21DeleteApplicationArea");
    NFP(GetAppAreaSize, "22GetApplicationAreaSize");
    NFP(Flush, "5Flush");
#undef NFP
    return n;
}

} // namespace amiibo
