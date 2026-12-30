#include "ScoutPlugin.h"

#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenDebug.h"

// What the plugin keeps for one engine, which its definition points to: the service that it provides and the statistics.
typedef struct ScoutState {
    HaylenServiceProvision provisions[1];
    HaylenServiceRequirement requirements[1];
    HaylenObject statistics;
} ScoutState;

// The search of one number, which the listing of the statistics fills while it runs.
typedef struct ScoutSearch {
    HaylenString name;
    TestScoutFinding* finding;
} ScoutSearch;

static HaylenString scoutText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

static void scoutSee(void* user, const void* item) {
    const ScoutSearch* search = (const ScoutSearch*)user;
    const HaylenDebugStatisticsValue* value = (const HaylenDebugStatisticsValue*)item;
    if (value->name.size == search->name.size && memcmp(value->name.data, search->name.data, search->name.size) == 0) {
        search->finding->found = true;
        search->finding->number = value->number;
        search->finding->unit = value->unit;
    }
}

static HaylenResult scoutFind(void* self, HaylenString name, TestScoutFinding* finding, HaylenError* error) {
    const ScoutState* state = (const ScoutState*)self;
    ScoutSearch search = {name, finding};
    const HaylenSink sink = {scoutSee, &search};
    memset(finding, 0, sizeof *finding);
    return ((const HaylenDebugStatisticsTable*)state->statistics.table)->read(state->statistics.self, sink, error);
}

static void scoutRelease(void* self) {
    free(self);
}

// The state of each definition holds everything that the definition points to, which `scoutRelease` frees.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_scout(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static const TestScoutTable table = {scoutFind};
    ScoutState* state = (ScoutState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->provisions[0].service = scoutText(TEST_SCOUT_SERVICE);
    state->provisions[0].object.table = &table;
    state->provisions[0].object.self = state;
    state->requirements[0].service = scoutText(HAYLEN_DEBUG_STATISTICS_SERVICE);
    state->requirements[0].resolved = &state->statistics;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = scoutText("c-scout");
    definition->name = scoutText("Scout of C");
    definition->version = scoutText("1.0.0");
    definition->provisions = state->provisions;
    definition->provisionCount = 1;
    definition->requirements = state->requirements;
    definition->requirementCount = 1;
    definition->self = state;
    definition->release = scoutRelease;
    return HAYLEN_RESULT_OK;
}
