#include "LockerPlugin.h"

#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenStorage.h"

// The values that the locker holds and the room of a key and of a value.
enum { LOCKER_VALUES = 16, LOCKER_KEY = 64, LOCKER_VALUE = 4096 };

// A value of the locker, which an empty key leaves free.
typedef struct LockerValue {
    char key[LOCKER_KEY];
    char value[LOCKER_VALUE];
} LockerValue;

// What the plugin keeps for one engine, which its definition points to: the service that it provides and the values of the app.
typedef struct LockerState {
    HaylenServiceProvision provisions[1];
    LockerValue values[LOCKER_VALUES];
    bool dirty;
} LockerState;

static HaylenString lockerText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

static HaylenResult lockerFail(HaylenError* error, HaylenResult result, const char* message) {
    error->write(error->user, lockerText(message), lockerText(""));
    return result;
}

// Finds the value of a key, or the first free one for an empty key.
static LockerValue* lockerFind(LockerState* state, HaylenString key) {
    for (size_t index = 0; index < LOCKER_VALUES; ++index) {
        LockerValue* value = &state->values[index];
        if (strlen(value->key) == key.size && (key.size == 0 || memcmp(value->key, key.data, key.size) == 0)) {
            return value;
        }
    }

    return NULL;
}

static HaylenResult lockerGet(void* self, HaylenString key, HaylenString* result, HaylenError* error) {
    const LockerValue* value = key.size == 0 ? NULL : lockerFind((LockerState*)self, key);
    (void)error;
    *result = lockerText(value == NULL ? "null" : value->value);
    return HAYLEN_RESULT_OK;
}

static HaylenResult lockerSet(void* self, HaylenString key, HaylenString text, HaylenError* error) {
    LockerState* state = (LockerState*)self;
    LockerValue* value = lockerFind(state, key);
    if (key.size == 0 || key.size >= LOCKER_KEY || text.size >= LOCKER_VALUE) {
        return lockerFail(error, HAYLEN_RESULT_INVALID, "The locker has no room for the preference.");
    }

    if (value == NULL) {
        value = lockerFind(state, lockerText(""));
    }

    if (value == NULL) {
        return lockerFail(error, HAYLEN_RESULT_INVALID, "The locker is full.");
    }

    memset(value, 0, sizeof *value);
    memcpy(value->key, key.data, key.size);
    memcpy(value->value, text.data, text.size);
    state->dirty = true;
    return HAYLEN_RESULT_OK;
}

static HaylenResult lockerRemove(void* self, HaylenString key, bool* result, HaylenError* error) {
    LockerState* state = (LockerState*)self;
    LockerValue* value = key.size == 0 ? NULL : lockerFind(state, key);
    (void)error;
    *result = value != NULL;
    if (value != NULL) {
        memset(value, 0, sizeof *value);
        state->dirty = true;
    }

    return HAYLEN_RESULT_OK;
}

static HaylenResult lockerHas(void* self, HaylenString key, bool* result, HaylenError* error) {
    (void)error;
    *result = key.size > 0 && lockerFind((LockerState*)self, key) != NULL;
    return HAYLEN_RESULT_OK;
}

static HaylenResult lockerGetValues(void* self, HaylenString* result, HaylenError* error) {
    (void)self;
    (void)result;
    return lockerFail(error, HAYLEN_RESULT_FAILED, "The locker hands out one value at a time.");
}

static HaylenResult lockerClear(void* self, HaylenError* error) {
    LockerState* state = (LockerState*)self;
    (void)error;
    memset(state->values, 0, sizeof state->values);
    state->dirty = true;
    return HAYLEN_RESULT_OK;
}

static bool lockerIsDirty(void* self) {
    return ((const LockerState*)self)->dirty;
}

static HaylenResult lockerSave(void* self, HaylenError* error) {
    (void)error;
    ((LockerState*)self)->dirty = false;
    return HAYLEN_RESULT_OK;
}

static HaylenResult lockerLoad(void* self, HaylenError* error) {
    (void)self;
    (void)error;
    return HAYLEN_RESULT_OK;
}

static void lockerRelease(void* self) {
    free(self);
}

// The state of each definition holds everything that the definition points to, which `lockerRelease` frees.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_locker(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static const HaylenStoragePreferencesTable table = {.get = lockerGet, .set = lockerSet, .remove = lockerRemove, .has = lockerHas, .getValues = lockerGetValues, .clear = lockerClear, .isDirty = lockerIsDirty, .save = lockerSave, .load = lockerLoad};
    LockerState* state = (LockerState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->provisions[0].service = lockerText(HAYLEN_STORAGE_PREFERENCES_SERVICE);
    state->provisions[0].object.table = &table;
    state->provisions[0].object.self = state;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = lockerText("c-locker");
    definition->name = lockerText("Locker of C");
    definition->version = lockerText("1.0.0");
    definition->provisions = state->provisions;
    definition->provisionCount = 1;
    definition->self = state;
    definition->release = lockerRelease;
    return HAYLEN_RESULT_OK;
}
