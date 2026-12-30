#include "QuillPlugin.h"

#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenInput.h"
#include "haylen/contract/c/HaylenUi.h"

enum { QUILL_REQUIREMENTS = 3, QUILL_LAYER = 5 };

// What the plugin keeps for one engine, which its definition points to: the service that it provides, the services that it requires, the owner of its filter and its layer and what each of them heard.
typedef struct QuillState {
    HaylenServiceProvision provisions[1];
    HaylenServiceRequirement requirements[QUILL_REQUIREMENTS];
    HaylenObject lifetimes;
    HaylenObject filters;
    HaylenObject layers;
    HaylenOwner owner;
    TestQuillReading filtered;
    TestQuillReading layered;
} QuillState;

static HaylenString quillText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

static TestQuillReading quillRead(const HaylenPlatformEventQueuePen* pen, bool fromPen, bool hovering) {
    const TestQuillReading reading = {fromPen, hovering, pen->pressure, pen->tilt, pen->rotation};
    return reading;
}

static HaylenResult quillFilter(void* self, const HaylenInputFilterInput* input, bool* result, HaylenError* error) {
    (void)error;
    ((QuillState*)self)->filtered = quillRead(&input->pen, input->fromPen, false);
    *result = false;
    return HAYLEN_RESULT_OK;
}

static bool quillHitTest(void* self, HaylenVec2 point) {
    (void)self;
    (void)point;
    return true;
}

static HaylenResult quillHandlePointer(void* self, const HaylenUiLayerPointer* event, bool* result, HaylenError* error) {
    (void)error;
    ((QuillState*)self)->layered = quillRead(&event->pen, event->device == HAYLEN_PLATFORM_POINTER_DEVICE_PEN, event->hovering);
    *result = false;
    return HAYLEN_RESULT_OK;
}

static HaylenResult quillDraw(void* self, HaylenObject painter, HaylenError* error) {
    (void)self;
    (void)painter;
    (void)error;
    return HAYLEN_RESULT_OK;
}

static TestQuillReading quillGetFiltered(void* self) {
    return ((const QuillState*)self)->filtered;
}

static TestQuillReading quillGetLayered(void* self) {
    return ((const QuillState*)self)->layered;
}

static HaylenResult quillStart(void* self, const HaylenKernel* kernel, HaylenError* error) {
    static const HaylenInputFilterTable filterTable = {.filter = quillFilter};
    static const HaylenUiLayerTable layerTable = {.hitTest = quillHitTest, .handlePointer = quillHandlePointer, .draw = quillDraw};
    QuillState* state = (QuillState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    const HaylenInputFiltersTable* filters = (const HaylenInputFiltersTable*)state->filters.table;
    const HaylenUiLayersTable* layers = (const HaylenUiLayersTable*)state->layers.table;
    const HaylenObject filter = {&filterTable, state};
    const HaylenObject layer = {&layerTable, state};
    HaylenCoreLifetimesOptions options;
    HaylenHandle added = 0;
    HaylenResult result = HAYLEN_RESULT_OK;
    (void)kernel;
    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    result = lifetimes->create(state->lifetimes.self, &options, &state->owner, error);
    if (result == HAYLEN_RESULT_OK) {
        result = filters->add(state->filters.self, filter, state->owner, &added, error);
    }

    return result == HAYLEN_RESULT_OK ? layers->add(state->layers.self, layer, QUILL_LAYER, state->owner, &added, error) : result;
}

static void quillStop(void* self) {
    const QuillState* state = (const QuillState*)self;
    ((const HaylenCoreLifetimesTable*)state->lifetimes.table)->end(state->lifetimes.self, state->owner);
}

static void quillRelease(void* self) {
    free(self);
}

// The state of each definition holds everything that the definition points to, which `quillRelease` frees.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_quill(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static const TestQuillTable table = {quillGetFiltered, quillGetLayered};
    QuillState* state = (QuillState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->provisions[0].service = quillText(TEST_QUILL_SERVICE);
    state->provisions[0].object.table = &table;
    state->provisions[0].object.self = state;
    state->requirements[0].service = quillText(HAYLEN_CORE_LIFETIMES_SERVICE);
    state->requirements[0].resolved = &state->lifetimes;
    state->requirements[1].service = quillText(HAYLEN_INPUT_FILTERS_SERVICE);
    state->requirements[1].resolved = &state->filters;
    state->requirements[2].service = quillText(HAYLEN_UI_LAYERS_SERVICE);
    state->requirements[2].resolved = &state->layers;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = quillText("c-quill");
    definition->name = quillText("Quill of C");
    definition->version = quillText("1.0.0");
    definition->provisions = state->provisions;
    definition->provisionCount = 1;
    definition->requirements = state->requirements;
    definition->requirementCount = QUILL_REQUIREMENTS;
    definition->self = state;
    definition->start = quillStart;
    definition->stop = quillStop;
    definition->release = quillRelease;
    return HAYLEN_RESULT_OK;
}
