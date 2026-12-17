#include "library_store.h"

#include "core/seam.h"
#include "hal/system.h"
#include "modules/modules.h"
#include "trial_module.h"

CORE_SEAM bool library_store_open(LibraryStore *store)
{
    const TrialBootModuleEntry *trial = trial_boot_module_get();
    if (trial != NULL && trial->magic == SCREEN_MODULE_MAGIC(SCREEN_MODULE_TRIAL)) {
        return trial->library_load(store);
    }
    const LibraryModuleEntry *library = hal_system_load_module(SCREEN_MODULE_LIBRARY);
    if (library != NULL && library->module.magic == SCREEN_MODULE_MAGIC(SCREEN_MODULE_LIBRARY)) {
        return library->store_load(store);
    }
    if (store->available) {
        hal_file_close(&store->file);
    }
    store->library = (Library){0};
    store->available = false;
    store->module_unavailable = true;
    return false;
}
