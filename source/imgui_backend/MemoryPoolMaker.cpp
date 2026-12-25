/* Adapted from Totgocpro/ImGui-nvn (GPL-2.0); modified for AmiiboSummoner (2026). */
#include "MemoryPoolMaker.h"
#include "imgui_impl_nvn.hpp"
#include "helpers/memoryHelper.h"

bool MemoryPoolMaker::createPool(nvn::MemoryPool* result, size_t size, const nvn::MemoryPoolFlags& flags) {

    auto bd = ImguiNvnBackend::getBackendData();

    size = ALIGN_UP(size, 0x1000);
    void* poolPtr = Mem::AllocateAlign(0x1000, size);

    nvn::MemoryPoolBuilder memPoolBuilder{};
    memPoolBuilder.SetDefaults().SetDevice(bd->device).SetFlags(flags).SetStorage(poolPtr, size);

    if (!result->Initialize(&memPoolBuilder)) {
        return false;
    }

    return true;
}