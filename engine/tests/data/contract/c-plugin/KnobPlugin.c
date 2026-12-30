#include "KnobPlugin.h"

#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/contract/c/HaylenUi.h"

// The services that the plugin requires.
enum { KNOBS_REQUIREMENTS = 3 };

// The object of one node: its value from 0 to 1, where its content lies and whether a pointer turns it.
typedef struct Knob {
    double value;
    HaylenRect bounds;
    bool turning;
} Knob;

// What the plugin keeps for one engine, which its definition points to: the service that it provides, the ones that it requires, the type of its nodes, the node made last and the nodes that live.
typedef struct KnobsState {
    HaylenServiceProvision provisions[1];
    HaylenServiceRequirement requirements[KNOBS_REQUIREMENTS];
    HaylenObject lifetimes;
    HaylenObject types;
    HaylenObject kinds;
    HaylenOwner owner;
    uint32_t type;
    Knob* last;
    uint32_t nodes;
} KnobsState;

static HaylenString knobsText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

static HaylenVariant knobsNumber(double number) {
    HaylenVariant value;
    memset(&value, 0, sizeof value);
    value.kind = HAYLEN_VARIANT_NUMBER;
    value.value.number = number;
    return value;
}

static HaylenResult knobsRead(void* self, HaylenInstance target, uint32_t property, HaylenVariant* result, HaylenError* error) {
    (void)self;
    (void)property;
    (void)error;
    *result = knobsNumber(((const Knob*)target.pointer)->value);
    return HAYLEN_RESULT_OK;
}

static HaylenResult knobsWrite(void* self, HaylenInstance target, uint32_t property, HaylenVariant value, HaylenError* error) {
    (void)self;
    (void)property;
    (void)error;
    ((Knob*)target.pointer)->value = value.value.number;
    return HAYLEN_RESULT_OK;
}

static HaylenResult knobsInvoke(void* self, HaylenInstance target, uint32_t method, const HaylenVariant* arguments, size_t argumentsCount, HaylenVariant* result, HaylenError* error) {
    (void)self;
    (void)target;
    (void)method;
    (void)arguments;
    (void)argumentsCount;
    (void)result;
    (void)error;
    return HAYLEN_RESULT_UNSUPPORTED;
}

static bool knobsIsValid(void* self, HaylenInstance target) {
    (void)self;
    return target.pointer != NULL;
}

static HaylenResult knobsCreate(void* self, const HaylenUiComponentKindNode* options, HaylenInstance* result, HaylenError* error) {
    KnobsState* state = (KnobsState*)self;
    Knob* knob = (Knob*)calloc(1, sizeof *knob);
    (void)options;
    (void)error;
    if (knob == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    ++state->nodes;
    state->last = knob;
    result->type = state->type;
    result->pointer = knob;
    return HAYLEN_RESULT_OK;
}

static void knobsDestroy(void* self, HaylenInstance node) {
    KnobsState* state = (KnobsState*)self;
    --state->nodes;
    if (state->last == node.pointer) {
        state->last = NULL;
    }

    free(node.pointer);
}

static HaylenResult knobsArrange(void* self, HaylenInstance node, HaylenRect bounds, HaylenObject children, HaylenError* error) {
    (void)self;
    (void)children;
    (void)error;
    ((Knob*)node.pointer)->bounds = bounds;
    return HAYLEN_RESULT_OK;
}

// The bar of the value grows from the left, so a change of the value shows in what the node paints.
static HaylenResult knobsPaint(void* self, HaylenInstance node, HaylenObject painter, HaylenRect bounds, HaylenError* error) {
    const HaylenUiPainterTable* table = (const HaylenUiPainterTable*)painter.table;
    const HaylenColor color = {0.2F, 0.6F, 0.9F, 1.0F};
    (void)self;
    (void)error;
    bounds.width *= (float)((const Knob*)node.pointer)->value;
    table->fillRect(painter.self, bounds, 0.0F, color);
    return HAYLEN_RESULT_OK;
}

static HaylenResult knobsTell(const KnobsState* state, Knob* knob, HaylenString event, const char* field, HaylenError* error) {
    const HaylenUiComponentKindsTable* kinds = (const HaylenUiComponentKindsTable*)state->kinds.table;
    const HaylenString key = knobsText(field);
    const HaylenVariant value = knobsNumber(knob->value);
    HaylenInstance node;
    HaylenVariant fields;
    memset(&node, 0, sizeof node);
    node.type = state->type;
    node.pointer = knob;
    memset(&fields, 0, sizeof fields);
    fields.kind = HAYLEN_VARIANT_MAP;
    fields.value.map.keys = &key;
    fields.value.map.values = &value;
    fields.value.map.count = 1;
    return kinds->emit(state->kinds.self, node, event, fields, error);
}

static HaylenResult knobsTurn(const KnobsState* state, Knob* knob, double value, HaylenError* error) {
    const double kept = value < 0.0 ? 0.0 : (value > 1.0 ? 1.0 : value);
    if (kept == knob->value) {
        return HAYLEN_RESULT_OK;
    }

    knob->value = kept;
    return knobsTell(state, knob, knobsText("change"), "value", error);
}

static HaylenResult knobsHandlePointer(void* self, HaylenInstance node, const HaylenUiLayerPointer* event, HaylenError* error) {
    const KnobsState* state = (const KnobsState*)self;
    Knob* knob = (Knob*)node.pointer;
    const bool goesDown = event->phase == HAYLEN_PLATFORM_POINTER_PHASE_DOWN;
    const bool ends = event->phase == HAYLEN_PLATFORM_POINTER_PHASE_UP || event->phase == HAYLEN_PLATFORM_POINTER_PHASE_CANCEL;
    if (ends && knob->turning) {
        knob->turning = false;
        return knobsTell(state, knob, knobsText("settle"), "value", error);
    }

    knob->turning = knob->turning || goesDown;
    if (!knob->turning) {
        return HAYLEN_RESULT_OK;
    }

    return knobsTurn(state, knob, (double)((event->position.x - knob->bounds.x) / knob->bounds.width), error);
}

static HaylenResult knobsHandleAction(void* self, HaylenInstance node, const HaylenUiLayerAction* event, bool* result, HaylenError* error) {
    const KnobsState* state = (const KnobsState*)self;
    Knob* knob = (Knob*)node.pointer;
    const bool steps = event->action == HAYLEN_UI_LAYER_NAVIGATION_ACTION_LEFT || event->action == HAYLEN_UI_LAYER_NAVIGATION_ACTION_RIGHT;
    *result = steps;
    if (!steps || !event->down) {
        return HAYLEN_RESULT_OK;
    }

    return knobsTurn(state, knob, knob->value + (event->action == HAYLEN_UI_LAYER_NAVIGATION_ACTION_RIGHT ? 0.25 : -0.25), error);
}

static HaylenResult knobsEmit(void* self, const char* event, const char* field, HaylenError* error) {
    static Knob none;
    const KnobsState* state = (const KnobsState*)self;
    return knobsTell(state, state->last != NULL ? state->last : &none, knobsText(event), field, error);
}

static uint32_t knobsCountNodes(void* self) {
    return ((const KnobsState*)self)->nodes;
}

static HaylenResult knobsAddType(KnobsState* state, HaylenError* error) {
    static const HaylenCoreTypeAccessorsTable accessorsTable = {knobsRead, knobsWrite, knobsInvoke, knobsIsValid};
    const HaylenCoreTypesTable* types = (const HaylenCoreTypesTable*)state->types.table;
    const HaylenObject accessors = {&accessorsTable, state};
    HaylenCoreTypesProperty value;
    HaylenCoreTypesDefinition definition;
    memset(&value, 0, sizeof value);
    value.header.type = HAYLEN_CORE_TYPES_PROPERTY_TYPE;
    value.name = knobsText("value");
    value.kind = HAYLEN_CORE_TYPES_KIND_NUMBER;
    memset(&definition, 0, sizeof definition);
    definition.header.type = HAYLEN_CORE_TYPES_DEFINITION_TYPE;
    definition.name = knobsText("c-knobs.Knob");
    definition.properties = &value;
    definition.propertiesCount = 1;
    return types->add(state->types.self, &definition, accessors, &state->type, error);
}

static HaylenResult knobsStart(void* self, const HaylenKernel* kernel, HaylenError* error) {
    static const HaylenUiComponentKindTable kindTable = {.create = knobsCreate, .destroy = knobsDestroy, .arrange = knobsArrange, .paint = knobsPaint};
    static const HaylenUiComponentControlTable controlTable = {.handlePointer = knobsHandlePointer, .handleAction = knobsHandleAction};
    KnobsState* state = (KnobsState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    const HaylenUiComponentKindsTable* kinds = (const HaylenUiComponentKindsTable*)state->kinds.table;
    const HaylenString events[2] = {knobsText("change"), knobsText("settle")};
    const HaylenString turned = knobsText("value");
    const HaylenObject kind = {&kindTable, state};
    HaylenUiComponentKindsDescription description;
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

    result = knobsAddType(state, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    memset(&description, 0, sizeof description);
    description.header.type = HAYLEN_UI_COMPONENT_KINDS_DESCRIPTION_TYPE;
    description.type = state->type;
    description.focusable = true;
    description.control.table = &controlTable;
    description.control.self = state;
    description.events = events;
    description.eventsCount = 2;
    description.playerProperties = &turned;
    description.playerPropertiesCount = 1;
    return kinds->add(state->kinds.self, knobsText("knob"), &description, kind, state->owner, &added, error);
}

// Ends the owner, which takes the kind with it, also after a start that failed.
static void knobsStop(void* self) {
    KnobsState* state = (KnobsState*)self;
    if (state->owner != 0) {
        const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
        lifetimes->end(state->lifetimes.self, state->owner);
        state->owner = 0;
    }
}

static void knobsRelease(void* self) {
    knobsStop(self);
    free(self);
}

HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_knobs(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static const TestKnobsTable table = {knobsEmit, knobsCountNodes};
    KnobsState* state = (KnobsState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->provisions[0].service = knobsText(TEST_KNOBS_SERVICE);
    state->provisions[0].object.table = &table;
    state->provisions[0].object.self = state;

    state->requirements[0].service = knobsText(HAYLEN_CORE_LIFETIMES_SERVICE);
    state->requirements[0].resolved = &state->lifetimes;
    state->requirements[1].service = knobsText(HAYLEN_CORE_TYPES_SERVICE);
    state->requirements[1].resolved = &state->types;
    state->requirements[2].service = knobsText(HAYLEN_UI_COMPONENT_KINDS_SERVICE);
    state->requirements[2].resolved = &state->kinds;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = knobsText("c-knobs");
    definition->name = knobsText("Knobs of C");
    definition->version = knobsText("1.0.0");
    definition->provisions = state->provisions;
    definition->provisionCount = 1;
    definition->requirements = state->requirements;
    definition->requirementCount = KNOBS_REQUIREMENTS;
    definition->self = state;
    definition->start = knobsStart;
    definition->stop = knobsStop;
    definition->release = knobsRelease;
    return HAYLEN_RESULT_OK;
}
