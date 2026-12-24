#include "PilotPlugin.h"

#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenInput.h"

// What the plugin keeps for one engine: the service that it provides, the services that it requires, the owner of its map and what it heard.
typedef struct PilotState {
    HaylenServiceProvision provisions[1];
    HaylenServiceRequirement requirements[2];
    HaylenObject lifetimes;
    HaylenObject actions;
    HaylenOwner owner;
    HaylenHandle map;
    uint32_t presses;
    uint32_t releases;
} PilotState;

static HaylenString pilotText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

static HaylenVariant pilotString(const char* text) {
    HaylenVariant value;
    memset(&value, 0, sizeof value);
    value.kind = HAYLEN_VARIANT_STRING;
    value.value.string = pilotText(text);
    return value;
}

static uint32_t pilotGetPresses(void* self) {
    const PilotState* state = (const PilotState*)self;
    return state->presses;
}

static uint32_t pilotGetReleases(void* self) {
    const PilotState* state = (const PilotState*)self;
    return state->releases;
}

static HaylenResult pilotIsFiring(void* self, bool* firing, HaylenError* error) {
    const PilotState* state = (const PilotState*)self;
    const HaylenInputActionMapsTable* actions = (const HaylenInputActionMapsTable*)state->actions.table;
    HaylenInputActionMapsState fire;
    const HaylenResult result = actions->getAction(state->actions.self, state->map, pilotText("fire"), &fire, error);
    if (result == HAYLEN_RESULT_OK) {
        *firing = fire.down;
    }

    return result;
}

static HaylenResult pilotLand(void* self, HaylenError* error) {
    const PilotState* state = (const PilotState*)self;
    const HaylenInputActionMapsTable* actions = (const HaylenInputActionMapsTable*)state->actions.table;
    return actions->release(state->actions.self, state->map, error);
}

static HaylenResult pilotHear(void* user, const HaylenStruct* arguments, HaylenError* error) {
    PilotState* state = (PilotState*)user;
    const HaylenInputActionMapsEdge* edge = (const HaylenInputActionMapsEdge*)(const void*)arguments;
    (void)error;
    if (edge->event == HAYLEN_INPUT_ACTION_EVENT_PRESSED) {
        ++state->presses;
    } else {
        ++state->releases;
    }

    return HAYLEN_RESULT_OK;
}

// Defines the action "fire", a button on the key F, as a document of an action map holds it.
static HaylenResult pilotDefine(const PilotState* state, HaylenError* error) {
    const HaylenInputActionMapsTable* actions = (const HaylenInputActionMapsTable*)state->actions.table;
    const HaylenString keys[3] = {pilotText("name"), pilotText("type"), pilotText("bindings")};
    const HaylenVariant binding = pilotString("key:f");
    HaylenVariant values[3];
    HaylenVariant fire;
    values[0] = pilotString("fire");
    values[1] = pilotString("button");
    memset(&values[2], 0, sizeof values[2]);
    values[2].kind = HAYLEN_VARIANT_LIST;
    values[2].value.list.items = &binding;
    values[2].value.list.count = 1;

    memset(&fire, 0, sizeof fire);
    fire.kind = HAYLEN_VARIANT_MAP;
    fire.value.map.keys = keys;
    fire.value.map.values = values;
    fire.value.map.count = 3;
    return actions->define(state->actions.self, state->map, fire, error);
}

static HaylenResult pilotStart(void* self, const HaylenKernel* kernel, HaylenError* error) {
    PilotState* state = (PilotState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    const HaylenInputActionMapsTable* actions = (const HaylenInputActionMapsTable*)state->actions.table;
    HaylenCallback heard;
    HaylenCoreLifetimesOptions owner;
    HaylenInputActionMapsDevices devices;
    HaylenResult result = HAYLEN_RESULT_OK;
    (void)kernel;

    memset(&owner, 0, sizeof owner);
    owner.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    result = lifetimes->create(state->lifetimes.self, &owner, &state->owner, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    memset(&devices, 0, sizeof devices);
    devices.header.type = HAYLEN_INPUT_ACTION_MAPS_DEVICES_TYPE;
    devices.keyboard = true;
    devices.gamepads = HAYLEN_INPUT_ACTION_MAPS_GAMEPADS_NONE;
    result = actions->create(state->actions.self, state->owner, &devices, &state->map, error);
    if (result == HAYLEN_RESULT_OK) {
        result = pilotDefine(state, error);
    }

    heard.invoke = pilotHear;
    heard.user = state;
    heard.release = NULL;
    if (result == HAYLEN_RESULT_OK) {
        result = actions->listen(state->actions.self, state->map, HAYLEN_INPUT_ACTION_EVENT_PRESSED, heard, state->owner, error);
    }

    return result == HAYLEN_RESULT_OK ? actions->listen(state->actions.self, state->map, HAYLEN_INPUT_ACTION_EVENT_RELEASED, heard, state->owner, error) : result;
}

// Ends the owner, which lets go of the map and of its listeners. An owner that ended already changes nothing.
static void pilotStop(void* self) {
    PilotState* state = (PilotState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    if (state->owner != 0) {
        lifetimes->end(state->lifetimes.self, state->owner);
        state->owner = 0;
    }
}

// Frees the state, after it ended the owner that a failed start left.
static void pilotRelease(void* self) {
    pilotStop(self);
    free(self);
}

// The state of each definition holds everything that the definition points to, which `pilotRelease` frees.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_pilot(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static const TestPilotTable table = {pilotGetPresses, pilotGetReleases, pilotIsFiring, pilotLand};
    PilotState* state = (PilotState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->provisions[0].service = pilotText(TEST_PILOT_SERVICE);
    state->provisions[0].object.table = &table;
    state->provisions[0].object.self = state;
    state->requirements[0].service = pilotText(HAYLEN_CORE_LIFETIMES_SERVICE);
    state->requirements[0].resolved = &state->lifetimes;
    state->requirements[1].service = pilotText(HAYLEN_INPUT_ACTION_MAPS_SERVICE);
    state->requirements[1].resolved = &state->actions;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = pilotText("c-pilot");
    definition->name = pilotText("Pilot of C");
    definition->version = pilotText("1.0.0");
    definition->provisions = state->provisions;
    definition->provisionCount = 1;
    definition->requirements = state->requirements;
    definition->requirementCount = 2;
    definition->self = state;
    definition->start = pilotStart;
    definition->stop = pilotStop;
    definition->release = pilotRelease;
    return HAYLEN_RESULT_OK;
}
