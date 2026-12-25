/* Picker: state, controls (nn::hid) and drawing (ImGui over NVN).
 * NVN hook flow adapted from Totgocpro/ImGui-nvn (GPL-2.0). */
#include "lib.hpp"
#include "nvn_Cpp.h"
#include "nvn_CppFuncPtrImpl.h"
#include "imgui_backend/imgui_impl_nvn.hpp"
#include "helpers/memoryHelper.h"
#include "imgui.h"
#include "picker.hpp"

extern int g_outputWidth, g_outputHeight;
extern const nvn::Texture* g_renderTarget;

namespace amiibo {
namespace {

struct Entry { std::uint64_t id; const char* name; int series; const char* game; };
struct Pin { std::uint64_t title; const char* game; };
#include "amiibo_db.inc"

constexpr int kCount = sizeof(kAmiibo) / sizeof(kAmiibo[0]);
constexpr int kSeriesCount = sizeof(kSeries) / sizeof(kSeries[0]);
constexpr int kRows = 14;

bool s_open, s_ready;
int s_tab; /* 0: this game (pinned), 1: all, 2+: series */
int s_cursor, s_viewCount;
std::uint16_t s_view[kCount];

std::uint64_t ProgramId() {
    u64 id = 0;
    svcGetInfo(&id, static_cast<InfoType>(18), CUR_PROCESS_HANDLE, 0);
    return id;
}

bool IsPinned(const Entry& e) {
    static const std::uint64_t title = ProgramId();
    for (const Pin& p : kPins)
        if (p.title == title && std::strcmp(p.game, e.game) == 0) return true;
    return false;
}

void BuildView() {
    s_viewCount = 0;
    for (int i = 0; i < kCount; i++) {
        const Entry& e = kAmiibo[i];
        if (s_tab == 1 || (s_tab == 0 && IsPinned(e)) || (s_tab >= 2 && e.series == s_tab - 2))
            s_view[s_viewCount++] = i;
    }
    s_cursor = 0;
}

/* HidNpadButton bits */
constexpr u64 A = 1 << 0, B = 1 << 1, L = 1 << 6, R = 1 << 7;
constexpr u64 Left = (1 << 12) | (1 << 16), Up = (1 << 13) | (1 << 17);
constexpr u64 Right = (1 << 14) | (1 << 18), Down = (1 << 15) | (1 << 19);
constexpr u64 Combo = L | R | (1 << 15);

void Press(u64 down, u64 held) {
    if ((held & Combo) == Combo && (down & Combo)) {
        if (s_open) PickerClose(); else PickerOpen();
        return;
    }
    if (!s_open) return;
    const int tabs = kSeriesCount + 2;
    if (down & L) { s_tab = (s_tab + tabs - 1) % tabs; BuildView(); }
    if (down & R) { s_tab = (s_tab + 1) % tabs; BuildView(); }
    if (!s_viewCount) { if (down & B) PickerClose(); return; }
    if (down & Up) s_cursor = (s_cursor + s_viewCount - 1) % s_viewCount;
    if (down & Down) s_cursor = (s_cursor + 1) % s_viewCount;
    if (down & Left) s_cursor = s_cursor > kRows ? s_cursor - kRows : 0;
    if (down & Right) s_cursor = s_cursor + kRows < s_viewCount ? s_cursor + kRows : s_viewCount - 1;
    if (down & A) { SummonChoice(kAmiibo[s_view[s_cursor]].id); PickerClose(); }
    else if (down & B) PickerClose();
}

/* Common head of every nn::hid::Npad*State. */
struct PadState { u64 sample; u64 buttons; s32 stick[4]; u32 attributes; u32 reserved; };
static_assert(sizeof(PadState) == 0x28);

u64 s_prev[2];
bool s_swallow[2]; /* hide buttons from the game until released after closing */

void Filter(PadState* state, u32 npadId) {
    const int slot = npadId == 0x20;
    const u64 held = state->buttons;
    const u64 down = held & ~s_prev[slot];
    s_prev[slot] = held;
    const bool wasOpen = s_open;
    if (down) Press(down, held);
    if (wasOpen || s_open) s_swallow[slot] = true;
    if (s_swallow[slot]) {
        state->buttons = 0;
        std::memset(state->stick, 0, sizeof(state->stick));
        if (!s_open && !held) s_swallow[slot] = false;
    }
}

/* One trampoline per overload: each pad style has its own function. */
template <int N>
struct OneState : exl::hook::impl::TrampolineHook<OneState<N>> {
    static void Callback(PadState* out, const u32& id) {
        exl::hook::impl::TrampolineHook<OneState<N>>::Orig(out, id);
        Filter(out, id);
    }
};

int InstallHid() {
    int installed = 0;
    for (int i = static_cast<int>(exl::util::ModuleIndex::Start); i < static_cast<int>(exl::util::ModuleIndex::End); i++) {
        auto index = static_cast<exl::util::ModuleIndex>(i);
        if (!exl::util::HasModule(index)) continue;
        auto module = exl::reloc::impl::GetModuleRuntime(index);
        for (std::size_t s = 0; s < module->hash_nchain_value; s++) {
            const auto& sym = module->dynsym[s];
            if (!sym.st_shndx || !sym.st_value) continue;
            /* Only the single-state getters; games reading history use GetNpadStates, hooked below. */
            if (std::strncmp(module->dynstr + sym.st_name, "_ZN2nn3hid12GetNpadStateE", 25) != 0) continue;
            const uintptr_t at = reinterpret_cast<uintptr_t>(module->module_base) + sym.st_value;
            switch (installed++) {
                case 0: OneState<0>::InstallAtPtr(at); break;
                case 1: OneState<1>::InstallAtPtr(at); break;
                case 2: OneState<2>::InstallAtPtr(at); break;
                case 3: OneState<3>::InstallAtPtr(at); break;
                case 4: OneState<4>::InstallAtPtr(at); break;
                case 5: OneState<5>::InstallAtPtr(at); break;
                default: break;
            }
        }
    }
    return installed;
}

template <int N>
struct ManyStates : exl::hook::impl::TrampolineHook<ManyStates<N>> {
    static int Callback(PadState* out, int count, const u32& id) {
        const int n = exl::hook::impl::TrampolineHook<ManyStates<N>>::Orig(out, count, id);
        if (n > 0) {
            Filter(&out[0], id); /* newest first */
            for (int i = 1; i < n; i++)
                if (s_swallow[id == 0x20]) { out[i].buttons = 0; std::memset(out[i].stick, 0, sizeof(out[i].stick)); }
        }
        return n;
    }
};

void InstallHidHistory() {
    int installed = 0;
    for (int i = static_cast<int>(exl::util::ModuleIndex::Start); i < static_cast<int>(exl::util::ModuleIndex::End); i++) {
        auto index = static_cast<exl::util::ModuleIndex>(i);
        if (!exl::util::HasModule(index)) continue;
        auto module = exl::reloc::impl::GetModuleRuntime(index);
        for (std::size_t s = 0; s < module->hash_nchain_value; s++) {
            const auto& sym = module->dynsym[s];
            if (!sym.st_shndx || !sym.st_value) continue;
            if (std::strncmp(module->dynstr + sym.st_name, "_ZN2nn3hid13GetNpadStatesE", 26) != 0) continue;
            const uintptr_t at = reinterpret_cast<uintptr_t>(module->module_base) + sym.st_value;
            switch (installed++) {
                case 0: ManyStates<0>::InstallAtPtr(at); break;
                case 1: ManyStates<1>::InstallAtPtr(at); break;
                case 2: ManyStates<2>::InstallAtPtr(at); break;
                case 3: ManyStates<3>::InstallAtPtr(at); break;
                case 4: ManyStates<4>::InstallAtPtr(at); break;
                case 5: ManyStates<5>::InstallAtPtr(at); break;
                default: break;
            }
        }
    }
}

void Draw() {
    ImGuiIO& io = ImGui::GetIO();
    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.2f, io.DisplaySize.y * 0.08f));
    ImGui::SetNextWindowSize(ImVec2(io.DisplaySize.x * 0.6f, io.DisplaySize.y * 0.84f));
    ImGui::Begin("Amiibo Summoner", nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings);
    const char* tab = s_tab == 0 ? "This game" : s_tab == 1 ? "All" : kSeries[s_tab - 2];
    ImGui::Text("< L   %s (%d)   R >", tab, s_viewCount);
    ImGui::Separator();
    const int first = s_cursor / kRows * kRows;
    for (int i = first; i < s_viewCount && i < first + kRows; i++) {
        const Entry& e = kAmiibo[s_view[i]];
        ImGui::PushID(i);
        ImGui::Selectable(e.name, i == s_cursor);
        ImGui::SameLine(ImGui::GetWindowWidth() * 0.6f);
        ImGui::TextDisabled("%s", kSeries[e.series]);
        ImGui::PopID();
    }
    ImGui::Separator();
    ImGui::TextDisabled("A summon  B close  Left/Right page");
    ImGui::End();
}

/* ---- NVN ---- */
nvn::Device* s_device;
const nvn::TexturePool* s_texturePool;
const nvn::SamplerPool* s_samplerPool;
bool s_imgui, s_failed;
nvn::WindowBuilderSetTexturesFunc s_setTextures;
nvn::DeviceGetProcAddressFunc s_getProc;
nvn::DeviceInitializeFunc s_deviceInit;
nvn::QueuePresentTextureFunc s_present;
nvn::WindowSetCropFunc s_setCrop;
nvn::CommandBufferSetTexturePoolFunc s_setTexturePool;
nvn::CommandBufferSetSamplerPoolFunc s_setSamplerPool;

void Trace(const char* what) { svcOutputDebugString(what, std::strlen(what)); }

/* Our own command buffer: the game's buffers are never touched. */
constexpr int kFrames = 3;
constexpr size_t kCmdSize = 0x40000, kCtrlSize = 0x10000;
nvn::CommandBuffer s_cmd;
nvn::MemoryPool s_cmdPool;
void* s_ctrl[kFrames];
int s_frame;
nvn::Texture* s_targets[8];
int s_targetCount;

void InitImGui(nvn::Queue* queue) {
    if (s_imgui || s_failed || !s_device) return;
    Trace("[amiibo] init: heap");
    Mem::Init();
    ImGui::SetAllocatorFunctions([](size_t n, void*) { return static_cast<void*>(Mem::Allocate(n)); },
                                 [](void* p, void*) { Mem::Deallocate(p); }, nullptr);
    Trace("[amiibo] init: command buffer");
    nvn::MemoryPoolBuilder builder{};
    builder.SetDefaults().SetDevice(s_device)
        .SetFlags(nvn::MemoryPoolFlags::CPU_UNCACHED | nvn::MemoryPoolFlags::GPU_CACHED)
        .SetStorage(Mem::AllocateAlign(0x1000, kFrames * kCmdSize), kFrames * kCmdSize);
    for (void*& c : s_ctrl) c = Mem::AllocateAlign(0x1000, kCtrlSize);
    if (!s_cmdPool.Initialize(&builder) || !s_cmd.Initialize(s_device)) { s_failed = true; Trace("[amiibo] init failed"); return; }
    Trace("[amiibo] init: imgui");
    {
        int v[4] = {};
        s_device->GetInteger(nvn::DeviceInfo::GLSLC_MIN_SUPPORTED_GPU_CODE_MAJOR_VERSION, &v[0]);
        s_device->GetInteger(nvn::DeviceInfo::GLSLC_MIN_SUPPORTED_GPU_CODE_MINOR_VERSION, &v[1]);
        s_device->GetInteger(nvn::DeviceInfo::GLSLC_MAX_SUPPORTED_GPU_CODE_MAJOR_VERSION, &v[2]);
        s_device->GetInteger(nvn::DeviceInfo::GLSLC_MAX_SUPPORTED_GPU_CODE_MINOR_VERSION, &v[3]);
        char line[] = "[amiibo] driver gpu code 00.00 - 00.00";
        const int at[4] = {25, 28, 33, 36};
        for (int i = 0; i < 4; i++) { line[at[i]] = '0' + v[i] / 10 % 10; line[at[i] + 1] = '0' + v[i] % 10; }
        Trace(line);
    }
    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;
    ImGui::StyleColorsDark();
    ImguiNvnBackend::InitBackend({.device = s_device, .queue = queue, .cmdBuf = &s_cmd});
    /* Never draw with a half-built backend: without the menu the game still runs. */
    ImGuiIO& io = ImGui::GetIO();
    const bool backend = ImguiNvnBackend::getBackendData()->isInitialized;
    const bool atlas = io.Fonts->TexIsBuilt;
    ImFontBaked* baked = atlas && io.Fonts->Fonts.Size ? io.Fonts->Fonts[0]->GetFontBaked(26.0f) : nullptr;
    const bool glyphs = baked && baked->FindGlyphNoFallback('A') && baked->FindGlyph('?');
    Trace(backend ? "[amiibo] backend ok" : "[amiibo] backend FAILED");
    Trace(atlas ? "[amiibo] atlas built" : "[amiibo] atlas NOT built");
    Trace(glyphs ? "[amiibo] glyphs ok" : "[amiibo] glyphs MISSING");
    s_imgui = backend && glyphs;
    s_failed = !s_imgui;
}

void SetTextures(nvn::WindowBuilder* b, int count, nvn::Texture* const* textures) {
    s_targetCount = count < 8 ? count : 8;
    for (int i = 0; i < s_targetCount; i++) s_targets[i] = textures[i];
    s_setTextures(b, count, textures);
}

void SetTexturePool(nvn::CommandBuffer* c, const nvn::TexturePool* p) { s_texturePool = p; s_setTexturePool(c, p); }
void SetSamplerPool(nvn::CommandBuffer* c, const nvn::SamplerPool* p) { s_samplerPool = p; s_setSamplerPool(c, p); }
void SetCrop(nvn::Window* w, int x, int y, int width, int height) {
    s_setCrop(w, x, y, width, height);
    if (width > 0 && height > 0) { g_outputWidth = width; g_outputHeight = height; }
}

void Present(nvn::Queue* queue, nvn::Window* window, int index) {
    InitImGui(queue);
    const bool canDraw = s_imgui && index >= 0 && index < s_targetCount;
    s_ready = canDraw;
    /* The game's frame is only touched while the menu is open. */
    if (s_open && canDraw) {
        static bool traced;
        if (!traced) Trace("[amiibo] first menu frame");
        s_frame = (s_frame + 1) % kFrames;
        s_cmd.AddCommandMemory(&s_cmdPool, s_frame * kCmdSize, kCmdSize);
        s_cmd.AddControlMemory(s_ctrl[s_frame], kCtrlSize);
        g_renderTarget = s_targets[index];
        ImguiNvnBackend::newFrame();
        ImGui::NewFrame();
        Draw();
        ImGui::Render();
        ImguiNvnBackend::renderDrawData(ImGui::GetDrawData());
        /* Hand the game's descriptor pools back. */
        if (s_texturePool && s_samplerPool) {
            s_cmd.BeginRecording();
            s_setTexturePool(&s_cmd, s_texturePool);
            s_setSamplerPool(&s_cmd, s_samplerPool);
            auto handle = s_cmd.EndRecording();
            queue->SubmitCommands(1, &handle);
        }
        if (!traced) { traced = true; Trace("[amiibo] first menu frame submitted"); }
    }
    s_present(queue, window, index);
}

NVNboolean DeviceInit(nvn::Device* device, const nvn::DeviceBuilder* builder) {
    NVNboolean ok = s_deviceInit(device, builder);
    s_device = device;
    nvn::nvnLoadCPPProcs(device, s_getProc);
    return ok;
}
nvn::GenericFuncPtrFunc GetProc(const nvn::Device* device, const char* name) {
    nvn::GenericFuncPtrFunc real = s_getProc(device, name);
#define WRAP(fn, slot, mine) \
    if (std::strcmp(name, fn) == 0) { slot = reinterpret_cast<decltype(slot)>(real); return reinterpret_cast<nvn::GenericFuncPtrFunc>(&mine); }
    if (std::strcmp(name, "nvnDeviceGetProcAddress") == 0) return reinterpret_cast<nvn::GenericFuncPtrFunc>(&GetProc);
    WRAP("nvnDeviceInitialize", s_deviceInit, DeviceInit)
    WRAP("nvnQueuePresentTexture", s_present, Present)
    WRAP("nvnWindowSetCrop", s_setCrop, SetCrop)
    WRAP("nvnWindowBuilderSetTextures", s_setTextures, SetTextures)
    WRAP("nvnCommandBufferSetTexturePool", s_setTexturePool, SetTexturePool)
    WRAP("nvnCommandBufferSetSamplerPool", s_setSamplerPool, SetSamplerPool)
#undef WRAP
    return real;
}

HOOK_DEFINE_TRAMPOLINE(Bootstrap) {
    static void* Callback(const char* name) {
        void* real = Orig(name);
        if (std::strcmp(name, "nvnDeviceInitialize") == 0) {
            s_deviceInit = reinterpret_cast<nvn::DeviceInitializeFunc>(real);
            return reinterpret_cast<void*>(&DeviceInit);
        }
        if (std::strcmp(name, "nvnDeviceGetProcAddress") == 0) {
            s_getProc = reinterpret_cast<nvn::DeviceGetProcAddressFunc>(real);
            return reinterpret_cast<void*>(&GetProc);
        }
        return real;
    }
};

} // namespace

bool PickerReady() { return s_ready; }
void PickerOpen() {
    if (!s_ready || s_open) return; /* never swallow input for an invisible menu */
    if (!s_viewCount) { BuildView(); if (!s_viewCount) { s_tab = 1; BuildView(); } }
    s_open = true;
}
void PickerClose() { s_open = false; }

void InstallPickerHooks() {
    const uintptr_t boot = FindByPrefix("nvnBootstrapLoader");
    if (!boot) return;
    Bootstrap::InstallAtPtr(boot);
    InstallHid();
    InstallHidHistory();
}

} // namespace amiibo
