#include "VortexPlugin.h"

#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenParticles2D.h"
#include "haylen/contract/c/HaylenParticles3D.h"
#include "varn/varn.h"

enum { VORTEX_REQUIREMENTS = 3, VORTEX_OPTIONS = 3 };

// What the plugin keeps for one engine, which its definition points to: the services, the owner of its modules and the key of the last emitter.
typedef struct VortexState {
    HaylenServiceProvision provisions[1];
    HaylenServiceRequirement requirements[VORTEX_REQUIREMENTS];
    HaylenObject lifetimes;
    HaylenObject modules2D;
    HaylenObject modules3D;
    HaylenOwner owner;
    uint64_t emitter;
} VortexState;

// An option of the modules of both dimensions with its default.
typedef struct VortexOption {
    const char* name;
    HaylenVec4 value;
    uint32_t size;
} VortexOption;

// The particles of one update of either dimension.
typedef struct VortexParticles {
    uint32_t count;
    varn_dataview* rotations;
    varn_dataview* startSizes;
    varn_dataview* endSizes;
    varn_dataview* tints;
} VortexParticles;

static const VortexOption vortexOptions[VORTEX_OPTIONS] = {
    {"turn", {0.5F, 0.0F, 0.0F, 0.0F}, 1},
    {"size", {6.0F, 0.0F, 0.0F, 0.0F}, 1},
    {"tint", {1.0F, 1.0F, 1.0F, 1.0F}, 4},
};

static HaylenString vortexText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

static HaylenResult vortexChange(const VortexParticles* particles, const HaylenVec4* options) {
    float* const rotations = (float*)varn_dataview_data(particles->rotations);
    float* const startSizes = (float*)varn_dataview_data(particles->startSizes);
    float* const endSizes = (float*)varn_dataview_data(particles->endSizes);
    HaylenVec4* const tints = (HaylenVec4*)varn_dataview_data(particles->tints);
    uint32_t index;
    for (index = 0; index < particles->count; ++index) {
        rotations[index] = options[0].x;
        startSizes[index] = options[1].x;
        endSizes[index] = options[1].x;
        tints[index] = options[2];
    }

    return HAYLEN_RESULT_OK;
}

static HaylenResult vortexUpdate2D(void* self, const HaylenParticles2DModule2DStep* step, HaylenError* error) {
    const VortexParticles particles = {step->count, step->rotations, step->startSizes, step->endSizes, step->tints};
    (void)error;
    ((VortexState*)self)->emitter = step->emitter;
    return step->optionsCount == VORTEX_OPTIONS ? vortexChange(&particles, step->options) : HAYLEN_RESULT_INVALID;
}

static void vortexListOptions2D(void* self, HaylenSink options) {
    size_t index;
    (void)self;
    for (index = 0; index < VORTEX_OPTIONS; ++index) {
        HaylenParticles2DModule2DOption option;
        memset(&option, 0, sizeof option);
        option.header.type = HAYLEN_PARTICLES2D_MODULE2D_OPTION_TYPE;
        option.name = vortexText(vortexOptions[index].name);
        option.value = vortexOptions[index].value;
        option.size = vortexOptions[index].size;
        options.write(options.user, &option);
    }
}

static HaylenResult vortexUpdate3D(void* self, const HaylenParticles3DModule3DStep* step, HaylenError* error) {
    const VortexParticles particles = {step->count, step->rotations, step->startSizes, step->endSizes, step->tints};
    (void)error;
    ((VortexState*)self)->emitter = step->emitter;
    return step->optionsCount == VORTEX_OPTIONS ? vortexChange(&particles, step->options) : HAYLEN_RESULT_INVALID;
}

static void vortexListOptions3D(void* self, HaylenSink options) {
    size_t index;
    (void)self;
    for (index = 0; index < VORTEX_OPTIONS; ++index) {
        HaylenParticles3DModule3DOption option;
        memset(&option, 0, sizeof option);
        option.header.type = HAYLEN_PARTICLES3D_MODULE3D_OPTION_TYPE;
        option.name = vortexText(vortexOptions[index].name);
        option.value = vortexOptions[index].value;
        option.size = vortexOptions[index].size;
        options.write(options.user, &option);
    }
}

static uint64_t vortexGetEmitter(void* self) {
    return ((const VortexState*)self)->emitter;
}

static HaylenResult vortexStart(void* self, const HaylenKernel* kernel, HaylenError* error) {
    static const HaylenParticles2DModule2DTable table2D = {vortexUpdate2D, NULL, NULL, vortexListOptions2D};
    static const HaylenParticles3DModule3DTable table3D = {vortexUpdate3D, NULL, NULL, vortexListOptions3D};
    VortexState* state = (VortexState*)self;
    const HaylenObject module2D = {&table2D, state};
    const HaylenObject module3D = {&table3D, state};
    HaylenCoreLifetimesOptions options;
    HaylenHandle added = 0;
    HaylenResult result;
    (void)kernel;
    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    result = ((const HaylenCoreLifetimesTable*)state->lifetimes.table)->create(state->lifetimes.self, &options, &state->owner, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    result = ((const HaylenParticles2DModules2DTable*)state->modules2D.table)->add(state->modules2D.self, vortexText("test.vortex"), module2D, state->owner, &added, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    return ((const HaylenParticles3DModules3DTable*)state->modules3D.table)->add(state->modules3D.self, vortexText("test.vortex"), module3D, state->owner, &added, error);
}

static void vortexStop(void* self) {
    const VortexState* state = (const VortexState*)self;
    ((const HaylenCoreLifetimesTable*)state->lifetimes.table)->end(state->lifetimes.self, state->owner);
}

static void vortexRelease(void* self) {
    free(self);
}

// The state of each definition holds everything that the definition points to, which `vortexRelease` frees.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_vortex(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static const TestVortexTable table = {vortexGetEmitter};
    VortexState* state = (VortexState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->provisions[0].service = vortexText(TEST_VORTEX_SERVICE);
    state->provisions[0].object.table = &table;
    state->provisions[0].object.self = state;
    state->requirements[0].service = vortexText(HAYLEN_CORE_LIFETIMES_SERVICE);
    state->requirements[0].resolved = &state->lifetimes;
    state->requirements[1].service = vortexText(HAYLEN_PARTICLES2D_MODULES2D_SERVICE);
    state->requirements[1].resolved = &state->modules2D;
    state->requirements[2].service = vortexText(HAYLEN_PARTICLES3D_MODULES3D_SERVICE);
    state->requirements[2].resolved = &state->modules3D;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = vortexText("c-vortex");
    definition->name = vortexText("Vortex of C");
    definition->version = vortexText("1.0.0");
    definition->provisions = state->provisions;
    definition->provisionCount = 1;
    definition->requirements = state->requirements;
    definition->requirementCount = VORTEX_REQUIREMENTS;
    definition->self = state;
    definition->start = vortexStart;
    definition->stop = vortexStop;
    definition->release = vortexRelease;
    return HAYLEN_RESULT_OK;
}
