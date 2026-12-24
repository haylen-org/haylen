#include "HillsPlugin.h"

#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/contract/c/HaylenTerrain3D.h"

// The services that the plugin requires, the samples that it writes at once and the last column of the hills.
enum { HILLS_REQUIREMENTS = 3, HILLS_BLOCK = 64, HILLS_LAST_COLUMN = 3 };

// What the plugin keeps for one engine, which its definition points to: the services that it provides and requires, the owner of its source and the handle of it, or 0 while it is away.
typedef struct HillsState {
    HaylenServiceProvision provisions[1];
    HaylenServiceRequirement requirements[HILLS_REQUIREMENTS];
    HaylenObject lifetimes;
    HaylenObject dataViews;
    HaylenObject tileSources;
    HaylenOwner owner;
    HaylenHandle source;
} HillsState;

static HaylenString hillsText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

// Workers call it, several at once, and it reads nothing of the state but the service of the views.
static HaylenResult hillsFill(void* self, int32_t column, int32_t row, const HaylenTerrain3DTerrains3DOptions* tile, const HaylenTerrain3DTerrains3DSamples* samples, HaylenError* error) {
    const HillsState* state = (const HillsState*)self;
    const HaylenPlatformDataViewsTable* views = (const HaylenPlatformDataViewsTable*)state->dataViews.table;
    const size_t count = (size_t)tile->resolution * tile->resolution;
    float heights[HILLS_BLOCK];
    HaylenResult result = HAYLEN_RESULT_OK;
    if (column > HILLS_LAST_COLUMN) {
        error->write(error->user, hillsText("The hills end after column 3."), hillsText(""));
        return HAYLEN_RESULT_FAILED;
    }

    for (size_t sample = 0; sample < HILLS_BLOCK; ++sample) {
        heights[sample] = (float)(column * 10 + row);
    }

    for (size_t first = 0; first < count && result == HAYLEN_RESULT_OK; first += HILLS_BLOCK) {
        const size_t left = count - first;
        const HaylenBytes block = {heights, (left < HILLS_BLOCK ? left : HILLS_BLOCK) * sizeof(float)};
        result = views->write(state->dataViews.self, samples->heights, first * sizeof(float), block, error);
    }

    return result;
}

static HaylenResult hillsSetPresent(void* self, bool present, HaylenError* error) {
    static const HaylenTerrain3DTileSource3DTable table = {hillsFill};
    HillsState* state = (HillsState*)self;
    const HaylenTerrain3DTileSources3DTable* sources = (const HaylenTerrain3DTileSources3DTable*)state->tileSources.table;
    HaylenResult result = HAYLEN_RESULT_OK;
    if (present && state->source == 0) {
        const HaylenObject source = {&table, state};
        return sources->add(state->tileSources.self, hillsText(TEST_HILLS_SOURCE), source, state->owner, &state->source, error);
    }

    if (!present && state->source != 0) {
        result = sources->remove(state->tileSources.self, state->source, error);
        state->source = 0;
    }

    return result;
}

static HaylenResult hillsStart(void* self, const HaylenKernel* kernel, HaylenError* error) {
    HillsState* state = (HillsState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    HaylenCoreLifetimesOptions owner;
    HaylenResult result = HAYLEN_RESULT_OK;
    (void)kernel;

    memset(&owner, 0, sizeof owner);
    owner.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    result = lifetimes->create(state->lifetimes.self, &owner, &state->owner, error);
    return result == HAYLEN_RESULT_OK ? hillsSetPresent(self, true, error) : result;
}

// The end of the owner takes the source out and returns once no worker is inside it.
static void hillsStop(void* self) {
    HillsState* state = (HillsState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    if (state->owner != 0) {
        lifetimes->end(state->lifetimes.self, state->owner);
        state->owner = 0;
        state->source = 0;
    }
}

static void hillsRelease(void* self) {
    hillsStop(self);
    free(self);
}

// The state of each definition holds everything that the definition points to, which `hillsRelease` frees.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_hills(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static const TestHillsTable table = {hillsSetPresent};
    HillsState* state = (HillsState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->provisions[0].service = hillsText(TEST_HILLS_SERVICE);
    state->provisions[0].object.table = &table;
    state->provisions[0].object.self = state;

    state->requirements[0].service = hillsText(HAYLEN_CORE_LIFETIMES_SERVICE);
    state->requirements[0].resolved = &state->lifetimes;
    state->requirements[1].service = hillsText(HAYLEN_PLATFORM_DATA_VIEWS_SERVICE);
    state->requirements[1].resolved = &state->dataViews;
    state->requirements[2].service = hillsText(HAYLEN_TERRAIN3D_TILE_SOURCES3D_SERVICE);
    state->requirements[2].resolved = &state->tileSources;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = hillsText("c-hills");
    definition->name = hillsText("Hills of C");
    definition->version = hillsText("1.0.0");
    definition->provisions = state->provisions;
    definition->provisionCount = 1;
    definition->requirements = state->requirements;
    definition->requirementCount = HILLS_REQUIREMENTS;
    definition->self = state;
    definition->start = hillsStart;
    definition->stop = hillsStop;
    definition->release = hillsRelease;
    return HAYLEN_RESULT_OK;
}
