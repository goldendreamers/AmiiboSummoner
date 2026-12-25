#include "lib.hpp"
#include "nfp_hook.hpp"
#include "picker.hpp"

/* AmiiboSummoner: universal subsdk9. Hooks are installed from here. */
extern "C" void exl_main(void* x0, void* x1) {
    exl::hook::Initialize();
    /* Games without nfp are left completely untouched. */
    if (amiibo::InstallNfpHooks()) amiibo::InstallPickerHooks();
}

extern "C" NORETURN void exl_exception_entry() {
    EXL_ABORT("Default exception handler called!");
}
