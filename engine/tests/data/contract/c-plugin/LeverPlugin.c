#include "LeverPlugin.h"

#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenNodes.h"

// The services that the plugin requires, and the fields of its event.
enum { LEVERS_REQUIREMENTS = 3, LEVERS_FIELDS = 2 };

// The values of one component: the force of its pull, whether it already told that pull and how many it told.
typedef struct Lever {
    double force;
    bool pulled;
    int64_t pulls;
} Lever;

// What the plugin keeps for one engine, which its definition points to: the services that it requires, the owner of its component type and the type of its values.
typedef struct LeversState {
    HaylenServiceRequirement requirements[LEVERS_REQUIREMENTS];
    HaylenObject lifetimes;
    HaylenObject types;
    HaylenObject componentTypes;
    HaylenOwner owner;
    uint32_t type;
} LeversState;

static HaylenString leversText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

static HaylenVariant leversNumber(double number) {
    HaylenVariant value;
    memset(&value, 0, sizeof value);
    value.kind = HAYLEN_VARIANT_NUMBER;
    value.value.number = number;
    return value;
}

static HaylenResult leversRead(void* self, HaylenInstance target, uint32_t property, HaylenVariant* result, HaylenError* error) {
    (void)self;
    (void)property;
    (void)error;
    *result = leversNumber(((const Lever*)target.pointer)->force);
    return HAYLEN_RESULT_OK;
}

static HaylenResult leversWrite(void* self, HaylenInstance target, uint32_t property, HaylenVariant value, HaylenError* error) {
    (void)self;
    (void)property;
    (void)error;
    ((Lever*)target.pointer)->force = value.value.number;
    return HAYLEN_RESULT_OK;
}

static HaylenResult leversInvoke(void* self, HaylenInstance target, uint32_t method, const HaylenVariant* arguments, size_t argumentsCount, HaylenVariant* result, HaylenError* error) {
    (void)self;
    (void)target;
    (void)method;
    (void)arguments;
    (void)argumentsCount;
    (void)result;
    (void)error;
    return HAYLEN_RESULT_UNSUPPORTED;
}

static bool leversIsValid(void* self, HaylenInstance target) {
    (void)self;
    return target.pointer != NULL;
}

static HaylenResult leversCreate(void* self, const HaylenNodesComponentTypeComponent* options, HaylenInstance* result, HaylenError* error) {
    const LeversState* state = (const LeversState*)self;
    Lever* lever = (Lever*)calloc(1, sizeof *lever);
    (void)options;
    (void)error;
    if (lever == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    result->type = state->type;
    result->pointer = lever;
    return HAYLEN_RESULT_OK;
}

static void leversDestroy(void* self, HaylenInstance component) {
    (void)self;
    free(component.pointer);
}

// Reads a key of a node, which its type offers as a whole number.
static HaylenResult leversReadKey(const LeversState* state, HaylenInstance node, const char* name, uint64_t* key, HaylenError* error) {
    const HaylenCoreTypesTable* types = (const HaylenCoreTypesTable*)state->types.table;
    HaylenVariant value;
    uint32_t property = 0;
    HaylenResult result = types->findProperty(state->types.self, node.type, leversText(name), &property, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    result = types->read(state->types.self, node, property, &value, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    *key = (uint64_t)value.value.integer;
    return HAYLEN_RESULT_OK;
}

static HaylenResult leversTell(const LeversState* state, HaylenInstance node, const Lever* lever, HaylenError* error) {
    const HaylenNodesComponentTypesTable* componentTypes = (const HaylenNodesComponentTypesTable*)state->componentTypes.table;
    const HaylenString keys[LEVERS_FIELDS] = {leversText("force"), leversText("pulls")};
    HaylenVariant values[LEVERS_FIELDS];
    HaylenVariant fields;
    uint64_t tree = 0;
    uint64_t key = 0;
    HaylenResult result = leversReadKey(state, node, "tree", &tree, error);
    if (result == HAYLEN_RESULT_OK) {
        result = leversReadKey(state, node, "key", &key, error);
    }

    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    memset(values, 0, sizeof values);
    values[0] = leversNumber(lever->force);
    values[1].kind = HAYLEN_VARIANT_INTEGER;
    values[1].value.integer = lever->pulls;
    memset(&fields, 0, sizeof fields);
    fields.kind = HAYLEN_VARIANT_MAP;
    fields.value.map.keys = keys;
    fields.value.map.values = values;
    fields.value.map.count = LEVERS_FIELDS;
    return componentTypes->emit(state->componentTypes.self, tree, key, leversText("lever"), leversText("pulled"), fields, error);
}

static HaylenResult leversRun(void* self, uint32_t phase, const HaylenNodesComponentTypeBatch* batch, HaylenError* error) {
    const LeversState* state = (const LeversState*)self;
    (void)phase;
    for (size_t index = 0; index < batch->componentsCount; ++index) {
        Lever* lever = (Lever*)batch->components[index].pointer;
        const bool pulled = lever->force >= 1.0;
        const bool tells = pulled && !lever->pulled;
        lever->pulled = pulled;
        if (tells) {
            HaylenResult result = HAYLEN_RESULT_OK;
            ++lever->pulls;
            result = leversTell(state, batch->nodes[index], lever, error);
            if (result != HAYLEN_RESULT_OK) {
                return result;
            }
        }
    }

    return HAYLEN_RESULT_OK;
}

static bool leversIsAnimating(void* self, const HaylenInstance* components, size_t componentsCount) {
    (void)self;
    (void)components;
    (void)componentsCount;
    return false;
}

static HaylenResult leversAddValues(LeversState* state, HaylenError* error) {
    static const HaylenCoreTypeAccessorsTable accessorsTable = {leversRead, leversWrite, leversInvoke, leversIsValid};
    static const uint32_t marks[] = {HAYLEN_CORE_TYPES_MARK_SERIALIZE};
    const HaylenCoreTypesTable* types = (const HaylenCoreTypesTable*)state->types.table;
    const HaylenObject accessors = {&accessorsTable, state};
    HaylenCoreTypesProperty force;
    HaylenCoreTypesDefinition values;
    memset(&force, 0, sizeof force);
    force.header.type = HAYLEN_CORE_TYPES_PROPERTY_TYPE;
    force.name = leversText("force");
    force.kind = HAYLEN_CORE_TYPES_KIND_NUMBER;
    force.access = HAYLEN_CORE_TYPES_ACCESS_READ_WRITE;
    force.marks = marks;
    force.marksCount = 1;
    force.range.header.type = HAYLEN_CORE_TYPES_RANGE_TYPE;

    memset(&values, 0, sizeof values);
    values.header.type = HAYLEN_CORE_TYPES_DEFINITION_TYPE;
    values.name = leversText("c-levers.Lever");
    values.category = HAYLEN_CORE_TYPES_CATEGORY_OBJECT;
    values.properties = &force;
    values.propertiesCount = 1;
    return types->add(state->types.self, &values, accessors, &state->type, error);
}

static HaylenResult leversStart(void* self, const HaylenKernel* kernel, HaylenError* error) {
    static const HaylenNodesComponentTypeTable leverTable = {leversCreate, leversDestroy, leversRun, leversIsAnimating};
    static const uint32_t dimensions[] = {2, 3};
    static const uint32_t phases[] = {HAYLEN_NODES_PHASE_UPDATE};
    LeversState* state = (LeversState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    const HaylenNodesComponentTypesTable* componentTypes = (const HaylenNodesComponentTypesTable*)state->componentTypes.table;
    const HaylenObject lever = {&leverTable, state};
    const HaylenString events[] = {leversText("pulled")};
    HaylenNodesComponentTypesDescription description;
    HaylenCoreLifetimesOptions owner;
    HaylenHandle added = 0;
    HaylenResult result = HAYLEN_RESULT_OK;
    (void)kernel;

    memset(&owner, 0, sizeof owner);
    owner.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    result = lifetimes->create(state->lifetimes.self, &owner, &state->owner, error);
    if (result == HAYLEN_RESULT_OK) {
        result = leversAddValues(state, error);
    }

    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    memset(&description, 0, sizeof description);
    description.header.type = HAYLEN_NODES_COMPONENT_TYPES_DESCRIPTION_TYPE;
    description.type = state->type;
    description.dimensions = dimensions;
    description.dimensionsCount = 2;
    description.phases = phases;
    description.phasesCount = 1;
    description.events = events;
    description.eventsCount = 1;
    return componentTypes->add(state->componentTypes.self, leversText("lever"), &description, lever, state->owner, &added, error);
}

static void leversStop(void* self) {
    const LeversState* state = (const LeversState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    lifetimes->end(state->lifetimes.self, state->owner);
}

static void leversRelease(void* self) {
    free(self);
}

// The state of each definition holds everything that the definition points to, which `leversRelease` frees.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_levers(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    LeversState* state = (LeversState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->requirements[0].service = leversText(HAYLEN_CORE_LIFETIMES_SERVICE);
    state->requirements[0].resolved = &state->lifetimes;
    state->requirements[1].service = leversText(HAYLEN_CORE_TYPES_SERVICE);
    state->requirements[1].resolved = &state->types;
    state->requirements[2].service = leversText(HAYLEN_NODES_COMPONENT_TYPES_SERVICE);
    state->requirements[2].resolved = &state->componentTypes;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = leversText("c-levers");
    definition->name = leversText("Levers of C");
    definition->version = leversText("1.0.0");
    definition->requirements = state->requirements;
    definition->requirementCount = LEVERS_REQUIREMENTS;
    definition->self = state;
    definition->start = leversStart;
    definition->stop = leversStop;
    definition->release = leversRelease;
    return HAYLEN_RESULT_OK;
}
