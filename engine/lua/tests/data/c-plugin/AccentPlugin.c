#include "AccentPlugin.h"

#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenLua.h"

enum { ACCENT_REQUIREMENTS = 2 };

static const char ACCENT_OFFSET[] = "local name, inner = ... local math = inner() return setmetatable({lerp = function(...) return math.lerp(...) + 1 end}, {__index = math})";
static const char ACCENT_DOUBLE[] = "local name, inner = ... local math = inner() return setmetatable({lerp = function(...) return math.lerp(...) * 2 end}, {__index = math})";

// What a plugin keeps for one engine, which its definition points to: the services that it requires, the owner of its module and the source of the module.
typedef struct AccentState {
    HaylenServiceRequirement requirements[ACCENT_REQUIREMENTS];
    HaylenObject lifetimes;
    HaylenObject modules;
    HaylenOwner owner;
    const char* source;
} AccentState;

static HaylenString accentText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

static HaylenString accentGetSource(void* self) {
    return accentText(((const AccentState*)self)->source);
}

static uint32_t accentGetFieldCount(void* self) {
    (void)self;
    return 0;
}

static HaylenResult accentGetField(void* self, uint32_t index, HaylenLuaModuleField* result, HaylenError* error) {
    (void)self;
    (void)index;
    (void)result;
    error->write(error->user, accentText("The module has no objects."), accentText(""));
    return HAYLEN_RESULT_INVALID;
}

static HaylenResult accentStart(void* self, const HaylenKernel* kernel, HaylenError* error) {
    static const HaylenLuaModuleTable table = {accentGetSource, accentGetFieldCount, accentGetField};
    AccentState* state = (AccentState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    const HaylenLuaModulesTable* modules = (const HaylenLuaModulesTable*)state->modules.table;
    const HaylenObject module = {&table, state};
    HaylenCoreLifetimesOptions options;
    HaylenHandle added = 0;
    HaylenResult result = HAYLEN_RESULT_OK;
    (void)kernel;
    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    result = lifetimes->create(state->lifetimes.self, &options, &state->owner, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    return modules->replace(state->modules.self, accentText("haylen.math"), module, state->owner, &added, error);
}

static void accentStop(void* self) {
    const AccentState* state = (const AccentState*)self;
    ((const HaylenCoreLifetimesTable*)state->lifetimes.table)->end(state->lifetimes.self, state->owner);
}

static void accentRelease(void* self) {
    free(self);
}

// The state of each definition holds everything that the definition points to, which `accentRelease` frees.
static HaylenResult accentDefine(HaylenPluginDefinition* definition, const char* id, const char* source) {
    AccentState* state = (AccentState*)calloc(1, sizeof *state);
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->source = source;
    state->requirements[0].service = accentText(HAYLEN_CORE_LIFETIMES_SERVICE);
    state->requirements[0].resolved = &state->lifetimes;
    state->requirements[1].service = accentText(HAYLEN_LUA_MODULES_SERVICE);
    state->requirements[1].resolved = &state->modules;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = accentText(id);
    definition->name = accentText("Accent of C");
    definition->version = accentText("1.0.0");
    definition->requirements = state->requirements;
    definition->requirementCount = ACCENT_REQUIREMENTS;
    definition->self = state;
    definition->start = accentStart;
    definition->stop = accentStop;
    definition->release = accentRelease;
    return HAYLEN_RESULT_OK;
}

HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_offset(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    (void)kernel;
    return accentDefine(definition, "c-offset", ACCENT_OFFSET);
}

HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_double(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    (void)kernel;
    return accentDefine(definition, "c-double", ACCENT_DOUBLE);
}
