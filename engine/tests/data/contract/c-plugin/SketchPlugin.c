#include "SketchPlugin.h"

#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenInput.h"

enum { SKETCH_REQUIREMENTS = 3 };

// What the plugin keeps for one engine, which its definition points to: the service that it provides, the services that it requires, the owner of the open sketch and what it heard.
typedef struct SketchState {
    HaylenServiceProvision provisions[1];
    HaylenServiceRequirement requirements[SKETCH_REQUIREMENTS];
    HaylenObject lifetimes;
    HaylenObject settings;
    HaylenObject recognizers;
    HaylenOwner owner;
    TestSketchReading heard;
} SketchState;

static HaylenString sketchText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

static HaylenResult sketchHear(void* user, const HaylenStruct* arguments, HaylenError* error) {
    SketchState* state = (SketchState*)user;
    const HaylenInputRecognizersGesture* gesture = (const HaylenInputRecognizersGesture*)arguments;
    const size_t room = sizeof state->heard.type - 1;
    const size_t size = gesture->type.size < room ? gesture->type.size : room;
    (void)error;
    ++state->heard.gestures;
    memcpy(state->heard.type, gesture->type.data, size);
    state->heard.type[size] = '\0';
    state->heard.position = gesture->position;
    return HAYLEN_RESULT_OK;
}

static void sketchClose(void* self) {
    SketchState* state = (SketchState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    if (state->owner != 0) {
        lifetimes->end(state->lifetimes.self, state->owner);
        state->owner = 0;
    }
}

// The settings and the listener belong to one owner, whose end gives both back.
static HaylenResult sketchOpen(void* self, HaylenError* error) {
    SketchState* state = (SketchState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    const HaylenInputSettingsTable* settings = (const HaylenInputSettingsTable*)state->settings.table;
    const HaylenInputRecognizersTable* recognizers = (const HaylenInputRecognizersTable*)state->recognizers.table;
    const HaylenCallback heard = {sketchHear, state, NULL};
    HaylenCoreLifetimesOptions owner;
    HaylenInputSettingsValues values;
    HaylenHandle added = 0;
    HaylenResult result = HAYLEN_RESULT_OK;
    sketchClose(state);

    memset(&owner, 0, sizeof owner);
    owner.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    result = lifetimes->create(state->lifetimes.self, &owner, &state->owner, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    memset(&values, 0, sizeof values);
    values.header.type = HAYLEN_INPUT_SETTINGS_VALUES_TYPE;
    values.gestures.header.type = HAYLEN_INPUT_SETTINGS_GESTURES_TYPE;
    values.gestures.hasLongPressDuration = true;
    values.gestures.longPressDuration = 0.1F;
    result = settings->add(state->settings.self, &values, state->owner, &added, error);
    return result == HAYLEN_RESULT_OK ? recognizers->listen(state->recognizers.self, heard, state->owner, error) : result;
}

static void sketchRead(void* self, TestSketchReading* reading) {
    const SketchState* state = (const SketchState*)self;
    const HaylenInputSettingsTable* settings = (const HaylenInputSettingsTable*)state->settings.table;
    HaylenInputSettingsValues values;
    memset(&values, 0, sizeof values);
    values.header.type = HAYLEN_INPUT_SETTINGS_VALUES_TYPE;
    settings->getValues(state->settings.self, &values);
    *reading = state->heard;
    reading->longPressDuration = values.gestures.longPressDuration;
    reading->touched = settings->getLastDevice(state->settings.self) == HAYLEN_INPUT_INPUT_DEVICE_TOUCH;
}

static void sketchRelease(void* self) {
    free(self);
}

// The state of each definition holds everything that the definition points to, which `sketchRelease` frees.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_sketch(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static const TestSketchTable table = {sketchOpen, sketchClose, sketchRead};
    SketchState* state = (SketchState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->provisions[0].service = sketchText(TEST_SKETCH_SERVICE);
    state->provisions[0].object.table = &table;
    state->provisions[0].object.self = state;

    state->requirements[0].service = sketchText(HAYLEN_CORE_LIFETIMES_SERVICE);
    state->requirements[0].resolved = &state->lifetimes;
    state->requirements[1].service = sketchText(HAYLEN_INPUT_SETTINGS_SERVICE);
    state->requirements[1].resolved = &state->settings;
    state->requirements[2].service = sketchText(HAYLEN_INPUT_RECOGNIZERS_SERVICE);
    state->requirements[2].resolved = &state->recognizers;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = sketchText("c-sketch");
    definition->name = sketchText("Sketch of C");
    definition->version = sketchText("1.0.0");
    definition->provisions = state->provisions;
    definition->provisionCount = 1;
    definition->requirements = state->requirements;
    definition->requirementCount = SKETCH_REQUIREMENTS;
    definition->self = state;
    definition->stop = sketchClose;
    definition->release = sketchRelease;
    return HAYLEN_RESULT_OK;
}
