#include "ShadePlugin.h"

#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenGpu.h"
#include "haylen/contract/c/HaylenGraphics3D.h"

// What the plugin keeps for one engine, which its definition points to: the services that it requires, the device that draws the app and the owner of its effect.
typedef struct ShadeState {
    HaylenServiceRequirement requirements[3];
    HaylenObject lifetimes;
    HaylenObject devices;
    HaylenObject effects;
    HaylenObject device;
    HaylenOwner owner;
} ShadeState;

// The red channel of the occlusion image, which holds the share of the light of the sky.
static const uint32_t SHADE_SKY = 1;

static HaylenString shadeText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

static HaylenResult shadeGetSupport(void* self, uint32_t tier, HaylenGraphics3DViewEffect3DSupport* result, HaylenError* error) {
    (void)self;
    (void)tier;
    (void)error;
    result->state = HAYLEN_GRAPHICS3D_VIEW_EFFECT3D_STATE_SUPPORTED;
    return HAYLEN_RESULT_OK;
}

static HaylenResult shadeGetNeeds(void* self, uint32_t tier, HaylenGraphics3DViewEffect3DNeeds* result, HaylenError* error) {
    (void)self;
    (void)tier;
    (void)result;
    (void)error;
    return HAYLEN_RESULT_OK;
}

static HaylenResult shadeGetOutputs(void* self, uint32_t tier, HaylenGraphics3DViewEffect3DOutputs* result, HaylenError* error) {
    (void)self;
    (void)tier;
    (void)error;
    result->occlusion = SHADE_SKY;
    return HAYLEN_RESULT_OK;
}

static HaylenResult shadeRender(void* self, const HaylenGraphics3DViewEffect3DFrame* frame, bool* result, HaylenError* error) {
    const ShadeState* state = (const ShadeState*)self;
    const HaylenGpuGraphicsDeviceTable* device = (const HaylenGpuGraphicsDeviceTable*)state->device.table;
    const HaylenColor quarter = {0.25F, 1.0F, 1.0F, 1.0F};
    HaylenGpuGraphicsDeviceColorAttachment color;
    HaylenGpuGraphicsDevicePassOptions pass;
    HaylenResult drawn = HAYLEN_RESULT_OK;

    memset(&color, 0, sizeof color);
    color.header.type = HAYLEN_GPU_GRAPHICS_DEVICE_COLOR_ATTACHMENT_TYPE;
    color.image = frame->occlusion;
    color.load = HAYLEN_GPU_LOAD_CLEAR;
    color.clear = quarter;

    memset(&pass, 0, sizeof pass);
    pass.header.type = HAYLEN_GPU_GRAPHICS_DEVICE_PASS_OPTIONS_TYPE;
    pass.colors = &color;
    pass.colorsCount = 1;
    pass.label = shadeText("shade");
    pass.views = (int32_t)frame->eyesCount;

    *result = false;
    drawn = device->beginPass(state->device.self, &pass, error);
    return drawn == HAYLEN_RESULT_OK ? device->endPass(state->device.self, error) : drawn;
}

static HaylenResult shadeListTileChanges(void* self, uint32_t reach, HaylenSink changes, HaylenError* error) {
    (void)self;
    (void)reach;
    (void)changes;
    (void)error;
    return HAYLEN_RESULT_OK;
}

static HaylenResult shadeStart(void* self, const HaylenKernel* kernel, HaylenError* error) {
    static const HaylenGraphics3DViewEffect3DTable effectTable = {shadeGetSupport, shadeGetNeeds, shadeGetOutputs, shadeRender, shadeListTileChanges};
    ShadeState* state = (ShadeState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    const HaylenGpuDeviceTable* devices = (const HaylenGpuDeviceTable*)state->devices.table;
    const HaylenGraphics3DViewEffects3DTable* effects = (const HaylenGraphics3DViewEffects3DTable*)state->effects.table;
    const HaylenObject effect = {&effectTable, state};
    HaylenCoreLifetimesOptions owner;
    HaylenHandle added = 0;
    HaylenResult result = devices->getGraphicsDevice(state->devices.self, &state->device, error);
    (void)kernel;
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    memset(&owner, 0, sizeof owner);
    owner.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    result = lifetimes->create(state->lifetimes.self, &owner, &state->owner, error);
    return result == HAYLEN_RESULT_OK ? effects->add(state->effects.self, shadeText("shade"), effect, state->owner, &added, error) : result;
}

static void shadeStop(void* self) {
    const ShadeState* state = (const ShadeState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    lifetimes->end(state->lifetimes.self, state->owner);
}

static void shadeRelease(void* self) {
    free(self);
}

HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_shade(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    ShadeState* state = (ShadeState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->requirements[0].service = shadeText(HAYLEN_CORE_LIFETIMES_SERVICE);
    state->requirements[0].resolved = &state->lifetimes;
    state->requirements[1].service = shadeText(HAYLEN_GPU_DEVICE_SERVICE);
    state->requirements[1].resolved = &state->devices;
    state->requirements[2].service = shadeText(HAYLEN_GRAPHICS3D_VIEW_EFFECTS3D_SERVICE);
    state->requirements[2].resolved = &state->effects;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = shadeText("c-shade");
    definition->name = shadeText("Shade of C");
    definition->version = shadeText("1.0.0");
    definition->requirements = state->requirements;
    definition->requirementCount = 3;
    definition->self = state;
    definition->start = shadeStart;
    definition->stop = shadeStop;
    definition->release = shadeRelease;
    return HAYLEN_RESULT_OK;
}
