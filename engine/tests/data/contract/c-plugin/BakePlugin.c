#include "BakePlugin.h"

#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenGraphics3D.h"
#include "haylen/contract/c/HaylenLighting3D.h"
#include "haylen/contract/c/HaylenPlatform.h"

// The services that the plugin requires, the probes of its grid with the numbers of each one, and the angles of a profile from its direction and around it.
enum { BAKE_REQUIREMENTS = 5, BAKE_PROBES = 8, BAKE_NUMBERS = 27, BAKE_ROWS = 64, BAKE_COLUMNS = 16 };

// What the plugin keeps for one engine, which its definition points to: the services that it provides and requires and the owner of everything that it makes.
typedef struct BakeState {
    HaylenServiceProvision provisions[1];
    HaylenServiceRequirement requirements[BAKE_REQUIREMENTS];
    HaylenObject lifetimes;
    HaylenObject dataViews;
    HaylenObject probes;
    HaylenObject profiles;
    HaylenObject worlds;
    HaylenOwner owner;
} BakeState;

static HaylenString bakeText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

// Copies floats into a view of their own, which the caller releases.
static HaylenResult bakeWrite(const BakeState* state, const float* values, size_t count, varn_dataview** view, HaylenError* error) {
    const HaylenPlatformDataViewsTable* views = (const HaylenPlatformDataViewsTable*)state->dataViews.table;
    const HaylenBytes bytes = {values, count * sizeof *values};
    const HaylenResult result = views->allocate(state->dataViews.self, bytes.size, view, error);
    return result == HAYLEN_RESULT_OK ? views->write(state->dataViews.self, *view, 0, bytes, error) : result;
}

static void bakeDrop(const BakeState* state, varn_dataview* view) {
    const HaylenPlatformDataViewsTable* views = (const HaylenPlatformDataViewsTable*)state->dataViews.table;
    if (view != NULL) {
        views->release(state->dataViews.self, view, NULL);
    }
}

// The harmonics of a red light of one unit from the direction (1, 0, 0), the same for every probe, whose handle leaves once the component holds them.
static HaylenResult bakeLightGrid(void* self, uint64_t tree, uint64_t node, HaylenError* error) {
    static const float red[9] = {0.282095F, 0.0F, 0.0F, 0.488603F, 0.0F, 0.0F, -0.315392F, 0.0F, 0.546274F};
    const BakeState* state = (const BakeState*)self;
    const HaylenLighting3DLightProbes3DTable* probes = (const HaylenLighting3DLightProbes3DTable*)state->probes.table;
    float harmonics[BAKE_PROBES * BAKE_NUMBERS] = {0.0F};
    HaylenLighting3DLightProbes3DOptions options;
    HaylenHandle made = 0;
    HaylenResult result = HAYLEN_RESULT_OK;
    for (size_t number = 0; number < BAKE_PROBES * BAKE_NUMBERS; number += 3) {
        harmonics[number] = red[number / 3 % 9];
    }

    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_LIGHTING3D_LIGHT_PROBES3D_OPTIONS_TYPE;
    options.countX = 2;
    options.countY = 2;
    options.countZ = 2;
    result = bakeWrite(state, harmonics, BAKE_PROBES * BAKE_NUMBERS, &options.harmonics, error);
    if (result == HAYLEN_RESULT_OK) {
        result = probes->create(state->probes.self, state->owner, &options, &made, error);
    }

    bakeDrop(state, options.harmonics);
    if (result == HAYLEN_RESULT_OK) {
        result = probes->setOfComponent(state->probes.self, made, tree, node, error);
    }

    return result == HAYLEN_RESULT_OK ? probes->release(state->probes.self, made, error) : result;
}

static HaylenResult bakeAddLamp(void* self, uint64_t tree, HaylenError* error) {
    const BakeState* state = (const BakeState*)self;
    const HaylenLighting3DLightProfiles3DTable* profiles = (const HaylenLighting3DLightProfiles3DTable*)state->profiles.table;
    const HaylenGraphics3DRenderWorlds3DTable* worlds = (const HaylenGraphics3DRenderWorlds3DTable*)state->worlds.table;
    float samples[BAKE_ROWS * BAKE_COLUMNS] = {0.0F};
    HaylenLighting3DLightProfiles3DOptions options;
    HaylenGraphics3DRenderWorlds3DLight light;
    HaylenHandle world = 0;
    HaylenHandle lamp = 0;
    HaylenResult result = HAYLEN_RESULT_OK;
    for (size_t sample = 0; sample < BAKE_ROWS * BAKE_COLUMNS / 2; ++sample) {
        samples[sample] = 1.0F;
    }

    worlds->getDefaultLight(state->worlds.self, &light);
    light.type = HAYLEN_GRAPHICS3D_RENDER_WORLDS3D_LIGHT_TYPE_POINT;
    light.intensity = 100.0F;
    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_LIGHTING3D_LIGHT_PROFILES3D_OPTIONS_TYPE;
    options.peakIntensity = 100.0F;
    result = bakeWrite(state, samples, BAKE_ROWS * BAKE_COLUMNS, &options.samples, error);
    if (result == HAYLEN_RESULT_OK) {
        result = profiles->create(state->profiles.self, state->owner, &options, &light.profile, error);
    }

    bakeDrop(state, options.samples);
    if (result == HAYLEN_RESULT_OK) {
        result = worlds->getOfTree(state->worlds.self, tree, state->owner, &world, error);
    }

    return result == HAYLEN_RESULT_OK ? worlds->addLight(state->worlds.self, world, &light, state->owner, &lamp, error) : result;
}

static HaylenResult bakeSample(void* self, uint64_t tree, HaylenVec3 point, HaylenVec3 normal, TestBakeLight* light, HaylenError* error) {
    const BakeState* state = (const BakeState*)self;
    const HaylenGraphics3DRenderWorlds3DTable* worlds = (const HaylenGraphics3DRenderWorlds3DTable*)state->worlds.table;
    HaylenGraphics3DRenderWorlds3DLightSample sample;
    HaylenHandle world = 0;
    HaylenResult result = worlds->getOfTree(state->worlds.self, tree, state->owner, &world, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    memset(&sample, 0, sizeof sample);
    sample.header.type = HAYLEN_GRAPHICS3D_RENDER_WORLDS3D_LIGHT_SAMPLE_TYPE;
    result = worlds->sampleLightProbes(state->worlds.self, world, point, normal, 1, NULL, &sample, error);
    light->illuminance = sample.illuminance;
    light->share = sample.share;
    light->complete = sample.complete;
    worlds->release(state->worlds.self, world, NULL);
    return result;
}

static HaylenResult bakeStart(void* self, const HaylenKernel* kernel, HaylenError* error) {
    BakeState* state = (BakeState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    HaylenCoreLifetimesOptions owner;
    (void)kernel;

    memset(&owner, 0, sizeof owner);
    owner.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    return lifetimes->create(state->lifetimes.self, &owner, &state->owner, error);
}

static void bakeStop(void* self) {
    BakeState* state = (BakeState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    if (state->owner != 0) {
        lifetimes->end(state->lifetimes.self, state->owner);
        state->owner = 0;
    }
}

static void bakeRelease(void* self) {
    bakeStop(self);
    free(self);
}

static void bakeRequire(BakeState* state, size_t index, const char* service, HaylenObject* resolved) {
    state->requirements[index].service = bakeText(service);
    state->requirements[index].resolved = resolved;
}

// The state of each definition holds everything that the definition points to, which `bakeRelease` frees.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_bake(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static const TestBakeTable table = {bakeLightGrid, bakeAddLamp, bakeSample};
    BakeState* state = (BakeState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->provisions[0].service = bakeText(TEST_BAKE_SERVICE);
    state->provisions[0].object.table = &table;
    state->provisions[0].object.self = state;

    bakeRequire(state, 0, HAYLEN_CORE_LIFETIMES_SERVICE, &state->lifetimes);
    bakeRequire(state, 1, HAYLEN_PLATFORM_DATA_VIEWS_SERVICE, &state->dataViews);
    bakeRequire(state, 2, HAYLEN_LIGHTING3D_LIGHT_PROBES3D_SERVICE, &state->probes);
    bakeRequire(state, 3, HAYLEN_LIGHTING3D_LIGHT_PROFILES3D_SERVICE, &state->profiles);
    bakeRequire(state, 4, HAYLEN_GRAPHICS3D_RENDER_WORLDS3D_SERVICE, &state->worlds);

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = bakeText("c-bake");
    definition->name = bakeText("Baked light of C");
    definition->version = bakeText("1.0.0");
    definition->provisions = state->provisions;
    definition->provisionCount = 1;
    definition->requirements = state->requirements;
    definition->requirementCount = BAKE_REQUIREMENTS;
    definition->self = state;
    definition->start = bakeStart;
    definition->stop = bakeStop;
    definition->release = bakeRelease;
    return HAYLEN_RESULT_OK;
}
