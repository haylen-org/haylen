#include "PilotPlugin.h"

#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenInput.h"

// What the plugin keeps for one engine: the service that it provides, the services that it requires, the owner of what it makes, its map, its recording and its playback, and what it heard.
typedef struct PilotState {
    HaylenServiceProvision provisions[1];
    HaylenServiceRequirement requirements[4];
    HaylenObject lifetimes;
    HaylenObject actions;
    HaylenObject recordings;
    HaylenObject playbacks;
    HaylenOwner owner;
    HaylenHandle map;
    HaylenHandle recording;
    HaylenHandle playback;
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

static HaylenResult pilotReadFire(const PilotState* state, HaylenInputActionMapsState* fire, HaylenError* error) {
    const HaylenInputActionMapsTable* actions = (const HaylenInputActionMapsTable*)state->actions.table;
    return actions->getAction(state->actions.self, state->map, pilotText("fire"), fire, error);
}

static HaylenResult pilotIsFiring(void* self, bool* firing, HaylenError* error) {
    HaylenInputActionMapsState fire;
    const HaylenResult result = pilotReadFire((const PilotState*)self, &fire, error);
    if (result == HAYLEN_RESULT_OK) {
        *firing = fire.down;
    }

    return result;
}

static HaylenResult pilotIsFiringInStep(void* self, bool* firing, HaylenError* error) {
    HaylenInputActionMapsState fire;
    const HaylenResult result = pilotReadFire((const PilotState*)self, &fire, error);
    if (result == HAYLEN_RESULT_OK) {
        *firing = fire.stepDown;
    }

    return result;
}

// Records the buttons of the current step, without a hash of the state.
static HaylenResult pilotRecord(void* self, HaylenError* error) {
    const PilotState* state = (const PilotState*)self;
    const HaylenInputActionMapsTable* actions = (const HaylenInputActionMapsTable*)state->actions.table;
    const HaylenInputRecordingsTable* recordings = (const HaylenInputRecordingsTable*)state->recordings.table;
    const HaylenString fire = pilotText("fire");
    HaylenInputRecordingsStep step;
    uint32_t buttons = 0;
    HaylenResult result = actions->readStepButtons(state->actions.self, state->map, &fire, 1, &buttons, error);
    if (result == HAYLEN_RESULT_OK) {
        result = recordings->write(state->recordings.self, state->recording, 1, buttons, error);
    }

    memset(&step, 0, sizeof step);
    step.header.type = HAYLEN_INPUT_RECORDINGS_STEP_TYPE;
    return result == HAYLEN_RESULT_OK ? recordings->advance(state->recordings.self, state->recording, &step, error) : result;
}

// Brings the recording back from its bytes, as a replay from a file does, and plays its one player into the map.
static HaylenResult pilotReplay(void* self, HaylenError* error) {
    PilotState* state = (PilotState*)self;
    const HaylenInputActionMapsTable* actions = (const HaylenInputActionMapsTable*)state->actions.table;
    const HaylenInputRecordingsTable* recordings = (const HaylenInputRecordingsTable*)state->recordings.table;
    const HaylenInputPlaybacksTable* playbacks = (const HaylenInputPlaybacksTable*)state->playbacks.table;
    HaylenInputPlaybacksOptions options;
    HaylenBytes bytes = {0};
    HaylenHandle loaded = 0;
    HaylenResult result = recordings->encode(state->recordings.self, state->recording, &bytes, error);
    if (result == HAYLEN_RESULT_OK) {
        result = recordings->decode(state->recordings.self, bytes, state->owner, &loaded, error);
    }

    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_INPUT_PLAYBACKS_OPTIONS_TYPE;
    if (result == HAYLEN_RESULT_OK) {
        result = playbacks->create(state->playbacks.self, loaded, state->owner, &options, &state->playback, error);
    }

    return result == HAYLEN_RESULT_OK ? actions->play(state->actions.self, state->map, state->playback, 1, error) : result;
}

static HaylenResult pilotAdvance(void* self, bool* finished, HaylenError* error) {
    const PilotState* state = (const PilotState*)self;
    const HaylenInputPlaybacksTable* playbacks = (const HaylenInputPlaybacksTable*)state->playbacks.table;
    HaylenInputPlaybacksState reached;
    HaylenResult result = playbacks->advance(state->playbacks.self, state->playback, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    result = playbacks->getState(state->playbacks.self, state->playback, &reached, error);
    if (result == HAYLEN_RESULT_OK) {
        *finished = reached.finished;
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

// Makes the recording of the one player with the button "fire".
static HaylenResult pilotPrepareRecording(PilotState* state, HaylenError* error) {
    const HaylenInputRecordingsTable* recordings = (const HaylenInputRecordingsTable*)state->recordings.table;
    const HaylenString fire = pilotText("fire");
    HaylenInputRecordingsOptions options;
    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_INPUT_RECORDINGS_OPTIONS_TYPE;
    options.buttons = &fire;
    options.buttonsCount = 1;
    options.players = 1;
    options.data = pilotText("");
    return recordings->create(state->recordings.self, state->owner, &options, &state->recording, error);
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

    if (result == HAYLEN_RESULT_OK) {
        result = pilotPrepareRecording(state, error);
    }

    heard.invoke = pilotHear;
    heard.user = state;
    heard.release = NULL;
    if (result == HAYLEN_RESULT_OK) {
        result = actions->listen(state->actions.self, state->map, HAYLEN_INPUT_ACTION_EVENT_PRESSED, heard, state->owner, error);
    }

    return result == HAYLEN_RESULT_OK ? actions->listen(state->actions.self, state->map, HAYLEN_INPUT_ACTION_EVENT_RELEASED, heard, state->owner, error) : result;
}

// Ends the owner, which lets go of the map with its listeners, the recording and the playback. An owner that ended already changes nothing.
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
    static const TestPilotTable table = {pilotGetPresses, pilotGetReleases, pilotIsFiring, pilotIsFiringInStep, pilotRecord, pilotReplay, pilotAdvance, pilotLand};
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
    state->requirements[2].service = pilotText(HAYLEN_INPUT_RECORDINGS_SERVICE);
    state->requirements[2].resolved = &state->recordings;
    state->requirements[3].service = pilotText(HAYLEN_INPUT_PLAYBACKS_SERVICE);
    state->requirements[3].resolved = &state->playbacks;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = pilotText("c-pilot");
    definition->name = pilotText("Pilot of C");
    definition->version = pilotText("1.0.0");
    definition->provisions = state->provisions;
    definition->provisionCount = 1;
    definition->requirements = state->requirements;
    definition->requirementCount = 4;
    definition->self = state;
    definition->start = pilotStart;
    definition->stop = pilotStop;
    definition->release = pilotRelease;
    return HAYLEN_RESULT_OK;
}
