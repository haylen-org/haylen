#include "FlagPlugin.h"

#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenGraphics2D.h"
#include "haylen/contract/c/HaylenNodes.h"

// The services that the plugin requires.
enum { FLAGS_REQUIREMENTS = 5 };

// The values of one component: the length of its flag and the list that shows it.
typedef struct Flag {
    double length;
    HaylenHandle list;
} Flag;

// What the plugin keeps for one engine, which its definition points to: the service that it provides, the ones that it requires, the type of the values of its components, the flag made last and its record.
typedef struct FlagsState {
    HaylenServiceProvision provisions[1];
    HaylenServiceRequirement requirements[FLAGS_REQUIREMENTS];
    HaylenObject lifetimes;
    HaylenObject types;
    HaylenObject componentTypes;
    HaylenObject lists;
    HaylenObject drawables;
    HaylenOwner owner;
    uint32_t type;
    Flag* last;
    TestFlagsRecord record;
} FlagsState;

static HaylenString flagsText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

static HaylenResult flagsRead(void* self, HaylenInstance target, uint32_t property, HaylenVariant* result, HaylenError* error) {
    (void)self;
    (void)property;
    (void)error;
    memset(result, 0, sizeof *result);
    result->kind = HAYLEN_VARIANT_NUMBER;
    result->value.number = ((const Flag*)target.pointer)->length;
    return HAYLEN_RESULT_OK;
}

// The flag waves to the right of its node, ten units high.
static HaylenResult flagsRecord(FlagsState* state, const Flag* flag, HaylenError* error) {
    const HaylenGraphics2DDrawLists2DTable* lists = (const HaylenGraphics2DDrawLists2DTable*)state->lists.table;
    const HaylenColor red = {0.9F, 0.1F, 0.1F, 1.0F};
    const float length = (float)flag->length;
    const HaylenVec2 corners[4] = {{0.0F, 0.0F}, {length, 0.0F}, {length, 10.0F}, {0.0F, 10.0F}};
    HaylenResult result = lists->clear(state->lists.self, flag->list, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    ++state->record.recordings;
    return lists->addPolygon(state->lists.self, flag->list, corners, 4, red, error);
}

// A new length shows in the next draw, since the component keeps the list that this records again.
static HaylenResult flagsWrite(void* self, HaylenInstance target, uint32_t property, HaylenVariant value, HaylenError* error) {
    Flag* flag = (Flag*)target.pointer;
    (void)property;
    flag->length = value.value.number;
    return flagsRecord((FlagsState*)self, flag, error);
}

static HaylenResult flagsInvoke(void* self, HaylenInstance target, uint32_t method, const HaylenVariant* arguments, size_t argumentsCount, HaylenVariant* result, HaylenError* error) {
    (void)self;
    (void)target;
    (void)method;
    (void)arguments;
    (void)argumentsCount;
    (void)result;
    (void)error;
    return HAYLEN_RESULT_UNSUPPORTED;
}

static bool flagsIsValid(void* self, HaylenInstance target) {
    (void)self;
    return target.pointer != NULL;
}

static HaylenResult flagsGiveDrawing(FlagsState* state, HaylenInstance component, HaylenHandle list, HaylenError* error) {
    const HaylenGraphics2DDrawables2DTable* drawables = (const HaylenGraphics2DDrawables2DTable*)state->drawables.table;
    const HaylenRect content = {0.0F, 0.0F, 40.0F, 10.0F};
    HaylenGraphics2DDrawables2DDrawing drawing;
    drawables->getDefaultDrawing(state->drawables.self, &drawing);
    drawing.list = list;
    drawing.content = content;
    ++state->record.drawings;
    return drawables->setDrawing(state->drawables.self, component, &drawing, error);
}

// The engine makes the values of every component that comes to life here, so the flag takes its drawing before its node shows.
static HaylenResult flagsCreate(void* self, const HaylenNodesComponentTypeComponent* options, HaylenInstance* result, HaylenError* error) {
    FlagsState* state = (FlagsState*)self;
    const HaylenGraphics2DDrawLists2DTable* lists = (const HaylenGraphics2DDrawLists2DTable*)state->lists.table;
    HaylenGraphics2DDrawLists2DOptions room;
    HaylenResult made = HAYLEN_RESULT_OK;
    Flag* flag = (Flag*)calloc(1, sizeof *flag);
    (void)options;
    if (flag == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    flag->length = 40.0;
    memset(&room, 0, sizeof room);
    room.header.type = HAYLEN_GRAPHICS2D_DRAW_LISTS2D_OPTIONS_TYPE;
    result->type = state->type;
    result->pointer = flag;
    made = lists->create(state->lists.self, state->owner, &room, &flag->list, error);
    made = made == HAYLEN_RESULT_OK ? flagsRecord(state, flag, error) : made;
    made = made == HAYLEN_RESULT_OK ? flagsGiveDrawing(state, *result, flag->list, error) : made;
    if (made != HAYLEN_RESULT_OK) {
        free(flag);
        return made;
    }

    state->last = flag;
    return HAYLEN_RESULT_OK;
}

static void flagsDestroy(void* self, HaylenInstance component) {
    FlagsState* state = (FlagsState*)self;
    const Flag* flag = (const Flag*)component.pointer;
    const HaylenGraphics2DDrawLists2DTable* lists = (const HaylenGraphics2DDrawLists2DTable*)state->lists.table;
    (void)lists->release(state->lists.self, flag->list, NULL);
    if (state->last == flag) {
        state->last = NULL;
    }

    free(component.pointer);
}

// The tree draws the lists by itself, so a phase has nothing to do for a flag that hangs still.
static HaylenResult flagsRun(void* self, uint32_t phase, const HaylenNodesComponentTypeBatch* batch, HaylenError* error) {
    (void)phase;
    (void)batch;
    (void)error;
    ++((FlagsState*)self)->record.runs;
    return HAYLEN_RESULT_OK;
}

static bool flagsIsAnimating(void* self, const HaylenInstance* components, size_t componentsCount) {
    (void)self;
    (void)components;
    (void)componentsCount;
    return false;
}

static const TestFlagsRecord* flagsTell(void* self) {
    return &((const FlagsState*)self)->record;
}

static HaylenResult flagsLower(void* self, HaylenError* error) {
    FlagsState* state = (FlagsState*)self;
    HaylenInstance component;
    memset(&component, 0, sizeof component);
    component.type = state->type;
    component.pointer = state->last;
    return flagsGiveDrawing(state, component, 0, error);
}

static HaylenResult flagsLowerNone(void* self, HaylenError* error) {
    FlagsState* state = (FlagsState*)self;
    HaylenInstance component;
    memset(&component, 0, sizeof component);
    component.type = state->type;
    component.pointer = state;
    return flagsGiveDrawing(state, component, 0, error);
}

static HaylenResult flagsAddType(FlagsState* state, HaylenError* error) {
    static const HaylenCoreTypeAccessorsTable accessorsTable = {flagsRead, flagsWrite, flagsInvoke, flagsIsValid};
    const HaylenCoreTypesTable* types = (const HaylenCoreTypesTable*)state->types.table;
    const HaylenObject accessors = {&accessorsTable, state};
    static const uint32_t marks[1] = {HAYLEN_CORE_TYPES_MARK_SERIALIZE};
    HaylenCoreTypesProperty length;
    HaylenCoreTypesDefinition definition;
    memset(&length, 0, sizeof length);
    length.header.type = HAYLEN_CORE_TYPES_PROPERTY_TYPE;
    length.name = flagsText("length");
    length.kind = HAYLEN_CORE_TYPES_KIND_NUMBER;
    length.marks = marks;
    length.marksCount = 1;
    memset(&definition, 0, sizeof definition);
    definition.header.type = HAYLEN_CORE_TYPES_DEFINITION_TYPE;
    definition.name = flagsText("c-flags.Flag");
    definition.properties = &length;
    definition.propertiesCount = 1;
    return types->add(state->types.self, &definition, accessors, &state->type, error);
}

static HaylenResult flagsStart(void* self, const HaylenKernel* kernel, HaylenError* error) {
    static const HaylenNodesComponentTypeTable componentTable = {flagsCreate, flagsDestroy, flagsRun, flagsIsAnimating};
    static const uint32_t dimensions[1] = {2};
    static const uint32_t phases[1] = {HAYLEN_NODES_PHASE_UPDATE};
    FlagsState* state = (FlagsState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    const HaylenNodesComponentTypesTable* componentTypes = (const HaylenNodesComponentTypesTable*)state->componentTypes.table;
    const HaylenObject component = {&componentTable, state};
    HaylenCoreLifetimesOptions options;
    HaylenNodesComponentTypesDescription description;
    HaylenHandle added = 0;
    HaylenResult result = HAYLEN_RESULT_OK;
    (void)kernel;
    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    result = lifetimes->create(state->lifetimes.self, &options, &state->owner, error);
    result = result == HAYLEN_RESULT_OK ? flagsAddType(state, error) : result;
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    memset(&description, 0, sizeof description);
    description.header.type = HAYLEN_NODES_COMPONENT_TYPES_DESCRIPTION_TYPE;
    description.type = state->type;
    description.dimensions = dimensions;
    description.dimensionsCount = 1;
    description.phases = phases;
    description.phasesCount = 1;
    description.group = flagsText("drawable2d");
    return componentTypes->add(state->componentTypes.self, flagsText("flag"), &description, component, state->owner, &added, error);
}

// Ends the owner, which takes the component type and the lists with it, also after a start that failed.
static void flagsStop(void* self) {
    FlagsState* state = (FlagsState*)self;
    if (state->owner != 0) {
        const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
        lifetimes->end(state->lifetimes.self, state->owner);
        state->owner = 0;
    }
}

static void flagsRelease(void* self) {
    flagsStop(self);
    free(self);
}

HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_flags(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static const TestFlagsTable table = {flagsTell, flagsLower, flagsLowerNone};
    FlagsState* state = (FlagsState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->provisions[0].service = flagsText(TEST_FLAGS_SERVICE);
    state->provisions[0].object.table = &table;
    state->provisions[0].object.self = state;

    state->requirements[0].service = flagsText(HAYLEN_CORE_LIFETIMES_SERVICE);
    state->requirements[0].resolved = &state->lifetimes;
    state->requirements[1].service = flagsText(HAYLEN_CORE_TYPES_SERVICE);
    state->requirements[1].resolved = &state->types;
    state->requirements[2].service = flagsText(HAYLEN_NODES_COMPONENT_TYPES_SERVICE);
    state->requirements[2].resolved = &state->componentTypes;
    state->requirements[3].service = flagsText(HAYLEN_GRAPHICS2D_DRAW_LISTS2D_SERVICE);
    state->requirements[3].resolved = &state->lists;
    state->requirements[4].service = flagsText(HAYLEN_GRAPHICS2D_DRAWABLES2D_SERVICE);
    state->requirements[4].resolved = &state->drawables;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = flagsText("c-flags");
    definition->name = flagsText("Flags of C");
    definition->version = flagsText("1.0.0");
    definition->provisions = state->provisions;
    definition->provisionCount = 1;
    definition->requirements = state->requirements;
    definition->requirementCount = FLAGS_REQUIREMENTS;
    definition->self = state;
    definition->start = flagsStart;
    definition->stop = flagsStop;
    definition->release = flagsRelease;
    return HAYLEN_RESULT_OK;
}
