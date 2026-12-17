#include "check.h"
#include "hal/system.h"
#include "library_store.h"
#include "modules/modules.h"
#include "trial_module.h"

static bool load_result;
static unsigned calls;
static unsigned closes;
static unsigned requests;
static uint32_t requested[2];
static const TrialBootModuleEntry *trial_entry;
static const LibraryModuleEntry *library_entry;

static bool load(LibraryStore *store)
{
    calls++;
    store->module_unavailable = false;
    store->available = load_result;
    return load_result;
}

static const TrialBootModuleEntry TRIAL = {
    .magic = SCREEN_MODULE_MAGIC(SCREEN_MODULE_TRIAL),
    .library_load = load,
};
static const LibraryModuleEntry LIBRARY = {
    .module = {.magic = SCREEN_MODULE_MAGIC(SCREEN_MODULE_LIBRARY)},
    .store_load = load,
};
static const TrialBootModuleEntry WRONG_TRIAL = {.magic = SCREEN_MODULE_MAGIC(SCREEN_MODULE_VIEWS)};
static const LibraryModuleEntry WRONG_LIBRARY = {
    .module = {.magic = SCREEN_MODULE_MAGIC(SCREEN_MODULE_SETTINGS)},
};

const void *hal_system_load_module(uint32_t module)
{
    CHECK(requests < 2);
    requested[requests++] = module;
    return module == SCREEN_MODULE_TRIAL ? (const void *)trial_entry : library_entry;
}

const TrialBootModuleEntry *trial_boot_module_get(void)
{
    return hal_system_load_module(SCREEN_MODULE_TRIAL);
}

void hal_file_close(HalFile *file)
{
    closes++;
    file->handle = -1;
}

static void reset(void)
{
    trial_entry = &TRIAL;
    library_entry = &LIBRARY;
    load_result = true;
    calls = closes = requests = 0;
}

static void a_valid_trial_loader_opens_the_store(void)
{
    reset();
    LibraryStore store = {.module_unavailable = true};
    CHECK(library_store_open(&store));
    CHECK(store.available && !store.module_unavailable);
    CHECK_EQUAL(1, requests);
    CHECK_EQUAL(SCREEN_MODULE_TRIAL, requested[0]);
    CHECK_EQUAL(1, calls);
}

static void the_library_loader_replaces_a_missing_or_wrong_trial(void)
{
    for (unsigned wrong = 0; wrong < 2; wrong++) {
        reset();
        trial_entry = wrong ? &WRONG_TRIAL : NULL;
        LibraryStore store = {0};
        CHECK(library_store_open(&store));
        CHECK(store.available && !store.module_unavailable);
        CHECK_EQUAL(2, requests);
        CHECK_EQUAL(SCREEN_MODULE_TRIAL, requested[0]);
        CHECK_EQUAL(SCREEN_MODULE_LIBRARY, requested[1]);
        CHECK_EQUAL(1, calls);
    }
}

static void a_catalog_error_does_not_reload_another_module(void)
{
    reset();
    load_result = false;
    LibraryStore store = {0};
    CHECK(!library_store_open(&store));
    CHECK(!store.available && !store.module_unavailable);
    CHECK_EQUAL(1, requests);
    CHECK_EQUAL(1, calls);
}

static void neither_loader_available_closes_the_old_store_safely(void)
{
    reset();
    trial_entry = NULL;
    library_entry = &WRONG_LIBRARY;
    LibraryStore store = {.file = {.handle = 3}, .available = true, .library = {.size = 100}};
    CHECK(!library_store_open(&store));
    CHECK(!store.available && store.module_unavailable);
    CHECK_EQUAL(0, store.library.size);
    CHECK_EQUAL(1, closes);
    CHECK_EQUAL(0, calls);
    CHECK_EQUAL(2, requests);
}

int main(void)
{
    static const TestCase cases[] = {
        TEST_CASE(a_valid_trial_loader_opens_the_store),
        TEST_CASE(the_library_loader_replaces_a_missing_or_wrong_trial),
        TEST_CASE(a_catalog_error_does_not_reload_another_module),
        TEST_CASE(neither_loader_available_closes_the_old_store_safely),
    };
    return test_run_all(cases, TEST_CASE_COUNT(cases));
}
