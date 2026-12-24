#include "DiggerPlugin.h"

#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/contract/c/HaylenTerrain3D.h"

// The services that the plugin requires, and the samples of a trench on a side and in all.
enum { DIGGER_REQUIREMENTS = 3, DIGGER_SIDE = 3, DIGGER_SAMPLES = DIGGER_SIDE * DIGGER_SIDE };

// What the plugin keeps for one engine, which its definition points to: the services that it provides and requires, the owner of its handles, the views of a trench and of what it held before, and the place of that trench.
typedef struct DiggerState {
    HaylenServiceProvision provisions[1];
    HaylenServiceRequirement requirements[DIGGER_REQUIREMENTS];
    HaylenObject lifetimes;
    HaylenObject dataViews;
    HaylenObject terrains;
    HaylenOwner owner;
    HaylenTerrain3DTerrains3DRegion region;
    HaylenTerrain3DTerrains3DSamples samples;
    HaylenTerrain3DTerrains3DSamples before;
} DiggerState;

static HaylenString diggerText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

static const HaylenTerrain3DTerrains3DTable* diggerTerrains(const DiggerState* state) {
    return (const HaylenTerrain3DTerrains3DTable*)state->terrains.table;
}

static HaylenResult diggerFind(const DiggerState* state, uint64_t tree, uint64_t node, HaylenHandle* terrain, HaylenError* error) {
    return diggerTerrains(state)->getOfComponent(state->terrains.self, tree, node, state->owner, terrain, error);
}

static void diggerDrop(const DiggerState* state, HaylenHandle terrain) {
    diggerTerrains(state)->release(state->terrains.self, terrain, NULL);
}

// Lowers the samples that it reads by the depth and cuts a hole in the middle one.
static HaylenResult diggerDig(void* self, uint64_t tree, uint64_t node, uint32_t column, uint32_t row, float depth, HaylenError* error) {
    DiggerState* state = (DiggerState*)self;
    const HaylenPlatformDataViewsTable* views = (const HaylenPlatformDataViewsTable*)state->dataViews.table;
    float heights[DIGGER_SAMPLES];
    uint8_t holes[DIGGER_SAMPLES] = {0};
    const HaylenBytes lowered = {heights, sizeof heights};
    const HaylenBytes cut = {holes, sizeof holes};
    HaylenBytes read = {0};
    HaylenHandle terrain = 0;
    HaylenResult result = diggerFind(state, tree, node, &terrain, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    state->region.column = column;
    state->region.row = row;
    result = diggerTerrains(state)->readRegion(state->terrains.self, terrain, &state->region, &state->samples, error);
    if (result == HAYLEN_RESULT_OK) {
        result = views->read(state->dataViews.self, state->samples.heights, &read, error);
    }

    if (result == HAYLEN_RESULT_OK) {
        memcpy(heights, read.data, sizeof heights);
        for (size_t sample = 0; sample < DIGGER_SAMPLES; ++sample) {
            heights[sample] -= depth;
        }

        holes[DIGGER_SAMPLES / 2] = 1;
        result = views->write(state->dataViews.self, state->samples.heights, 0, lowered, error);
    }

    if (result == HAYLEN_RESULT_OK) {
        result = views->write(state->dataViews.self, state->samples.holes, 0, cut, error);
    }

    if (result == HAYLEN_RESULT_OK) {
        result = diggerTerrains(state)->writeRegion(state->terrains.self, terrain, &state->region, &state->samples, &state->before, error);
    }

    diggerDrop(state, terrain);
    return result;
}

static HaylenResult diggerFill(void* self, uint64_t tree, uint64_t node, HaylenError* error) {
    const DiggerState* state = (const DiggerState*)self;
    HaylenTerrain3DTerrains3DSamples nothing;
    HaylenHandle terrain = 0;
    HaylenResult result = diggerFind(state, tree, node, &terrain, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    memset(&nothing, 0, sizeof nothing);
    nothing.header.type = HAYLEN_TERRAIN3D_TERRAINS3D_SAMPLES_TYPE;
    result = diggerTerrains(state)->writeRegion(state->terrains.self, terrain, &state->region, &state->before, &nothing, error);
    diggerDrop(state, terrain);
    return result;
}

static HaylenResult diggerGetHeight(void* self, uint64_t tree, uint64_t node, float x, float z, float* height, HaylenError* error) {
    const DiggerState* state = (const DiggerState*)self;
    HaylenHandle terrain = 0;
    HaylenResult result = diggerFind(state, tree, node, &terrain, error);
    if (result == HAYLEN_RESULT_OK) {
        result = diggerTerrains(state)->getHeight(state->terrains.self, terrain, x, z, height, error);
        diggerDrop(state, terrain);
    }

    return result;
}

static HaylenResult diggerDropRay(void* self, uint64_t tree, uint64_t node, float x, float z, bool* hit, float* distance, HaylenError* error) {
    const DiggerState* state = (const DiggerState*)self;
    const HaylenVec3 origin = {x, 100.0F, z};
    const HaylenVec3 down = {0.0F, -1.0F, 0.0F};
    HaylenTerrain3DTerrains3DHit found;
    HaylenHandle terrain = 0;
    HaylenResult result = diggerFind(state, tree, node, &terrain, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    memset(&found, 0, sizeof found);
    found.header.type = HAYLEN_TERRAIN3D_TERRAINS3D_HIT_TYPE;
    result = diggerTerrains(state)->raycast(state->terrains.self, terrain, origin, down, 0.0F, &found, error);
    *hit = found.hit;
    *distance = found.distance;
    diggerDrop(state, terrain);
    return result;
}

static HaylenResult diggerAllocate(const DiggerState* state, HaylenTerrain3DTerrains3DSamples* samples, HaylenError* error) {
    const HaylenPlatformDataViewsTable* views = (const HaylenPlatformDataViewsTable*)state->dataViews.table;
    HaylenResult result = HAYLEN_RESULT_OK;
    samples->header.type = HAYLEN_TERRAIN3D_TERRAINS3D_SAMPLES_TYPE;
    result = views->allocate(state->dataViews.self, DIGGER_SAMPLES * sizeof(float), &samples->heights, error);
    return result == HAYLEN_RESULT_OK ? views->allocate(state->dataViews.self, DIGGER_SAMPLES, &samples->holes, error) : result;
}

static HaylenResult diggerStart(void* self, const HaylenKernel* kernel, HaylenError* error) {
    DiggerState* state = (DiggerState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    HaylenCoreLifetimesOptions owner;
    HaylenResult result = HAYLEN_RESULT_OK;
    (void)kernel;

    memset(&owner, 0, sizeof owner);
    owner.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    state->region.header.type = HAYLEN_TERRAIN3D_TERRAINS3D_REGION_TYPE;
    state->region.columns = DIGGER_SIDE;
    state->region.rows = DIGGER_SIDE;
    result = lifetimes->create(state->lifetimes.self, &owner, &state->owner, error);
    if (result == HAYLEN_RESULT_OK) {
        result = diggerAllocate(state, &state->samples, error);
    }

    return result == HAYLEN_RESULT_OK ? diggerAllocate(state, &state->before, error) : result;
}

static void diggerFree(const DiggerState* state, varn_dataview** view) {
    const HaylenPlatformDataViewsTable* views = (const HaylenPlatformDataViewsTable*)state->dataViews.table;
    if (*view != NULL) {
        views->release(state->dataViews.self, *view, NULL);
        *view = NULL;
    }
}

static void diggerStop(void* self) {
    DiggerState* state = (DiggerState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    if (state->owner != 0) {
        lifetimes->end(state->lifetimes.self, state->owner);
        state->owner = 0;
    }

    diggerFree(state, &state->samples.heights);
    diggerFree(state, &state->samples.holes);
    diggerFree(state, &state->before.heights);
    diggerFree(state, &state->before.holes);
}

static void diggerRelease(void* self) {
    diggerStop(self);
    free(self);
}

// The state of each definition holds everything that the definition points to, which `diggerRelease` frees.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_digger(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static const TestDiggerTable table = {diggerDig, diggerFill, diggerGetHeight, diggerDropRay};
    DiggerState* state = (DiggerState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->provisions[0].service = diggerText(TEST_DIGGER_SERVICE);
    state->provisions[0].object.table = &table;
    state->provisions[0].object.self = state;

    state->requirements[0].service = diggerText(HAYLEN_CORE_LIFETIMES_SERVICE);
    state->requirements[0].resolved = &state->lifetimes;
    state->requirements[1].service = diggerText(HAYLEN_PLATFORM_DATA_VIEWS_SERVICE);
    state->requirements[1].resolved = &state->dataViews;
    state->requirements[2].service = diggerText(HAYLEN_TERRAIN3D_TERRAINS3D_SERVICE);
    state->requirements[2].resolved = &state->terrains;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = diggerText("c-digger");
    definition->name = diggerText("Digger of C");
    definition->version = diggerText("1.0.0");
    definition->provisions = state->provisions;
    definition->provisionCount = 1;
    definition->requirements = state->requirements;
    definition->requirementCount = DIGGER_REQUIREMENTS;
    definition->self = state;
    definition->start = diggerStart;
    definition->stop = diggerStop;
    definition->release = diggerRelease;
    return HAYLEN_RESULT_OK;
}
