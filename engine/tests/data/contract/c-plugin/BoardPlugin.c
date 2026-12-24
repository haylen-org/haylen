#include "BoardPlugin.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/contract/c/HaylenUi.h"

enum { BOARD_REQUIREMENTS = 6 };

// What the plugin keeps for one engine, which its definition points to: the output that it opened last, the one that holds its GUI and the score.
typedef struct BoardState {
    HaylenServiceRequirement requirements[BOARD_REQUIREMENTS];
    HaylenObject lifetimes;
    HaylenObject types;
    HaylenObject events;
    HaylenObject outputs;
    HaylenObject surfaces;
    HaylenObject guis;
    HaylenOwner owner;
    uint32_t displayProperty;
    uint32_t outputProperty;
    uint32_t output;
    uint32_t mounted;
    int score;
} BoardState;

static HaylenString boardText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

static HaylenVariant boardString(const char* text) {
    HaylenVariant value;
    memset(&value, 0, sizeof value);
    value.kind = HAYLEN_VARIANT_STRING;
    value.value.string = boardText(text);
    return value;
}

static HaylenVariant boardMap(const HaylenString* keys, const HaylenVariant* values, size_t count) {
    HaylenVariant value;
    memset(&value, 0, sizeof value);
    value.kind = HAYLEN_VARIANT_MAP;
    value.value.map.keys = keys;
    value.value.map.values = values;
    value.value.map.count = count;
    return value;
}

static HaylenResult boardAdd(void* user, const HaylenStruct* arguments, HaylenError* error) {
    BoardState* state = (BoardState*)user;
    const HaylenUiGuisTable* guis = (const HaylenUiGuisTable*)state->guis.table;
    const HaylenUiGuisEvent* event = (const HaylenUiGuisEvent*)arguments;
    const HaylenString keys[1] = {boardText("text")};
    HaylenVariant values[1];
    char score[16];
    ++state->score;
    snprintf(score, sizeof score, "%d", state->score);
    values[0] = boardString(score);
    return guis->set(state->guis.self, event->gui, boardText("score"), boardMap(keys, values, 1), error);
}

static HaylenResult boardMount(BoardState* state, HaylenError* error) {
    const HaylenUiSurfacesTable* surfaces = (const HaylenUiSurfacesTable*)state->surfaces.table;
    const HaylenUiGuisTable* guis = (const HaylenUiGuisTable*)state->guis.table;
    const HaylenCallback add = {boardAdd, state, NULL};
    const HaylenString scoreKeys[3] = {boardText("id"), boardText("kind"), boardText("text")};
    const HaylenVariant scoreValues[3] = {boardString("score"), boardString("label"), boardString("0")};
    const HaylenVariant addValues[3] = {boardString("add"), boardString("button"), boardString("Add a point")};
    const HaylenVariant children[2] = {boardMap(scoreKeys, scoreValues, 3), boardMap(scoreKeys, addValues, 3)};
    const HaylenString rootKeys[2] = {boardText("children"), boardText("kind")};
    HaylenVariant rootValues[2] = {boardString(""), boardString("column")};
    HaylenUiSurfacesOutputOptions look;
    HaylenUiGuisMount options;
    HaylenHandle gui = 0;
    HaylenHandle heard = 0;
    HaylenResult result = HAYLEN_RESULT_OK;
    rootValues[0].kind = HAYLEN_VARIANT_LIST;
    rootValues[0].value.list.items = children;
    rootValues[0].value.list.count = 2;

    memset(&look, 0, sizeof look);
    look.header.type = HAYLEN_UI_SURFACES_OUTPUT_OPTIONS_TYPE;
    look.name = boardText("scoreboard");
    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_UI_GUIS_MOUNT_TYPE;
    options.placement = HAYLEN_UI_PLACEMENT_SAFE;
    options.owner = state->owner;
    result = surfaces->createOnOutput(state->surfaces.self, state->owner, state->output, &look, &options.surface, error);
    if (result == HAYLEN_RESULT_OK) {
        result = guis->mount(state->guis.self, boardMap(rootKeys, rootValues, 2), &options, &gui, error);
    }

    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    state->mounted = state->output;
    return guis->listen(state->guis.self, gui, boardText("add"), boardText("click"), add, state->owner, &heard, error);
}

// An output shows again after its display held it back, while its GUI is still there.
static HaylenResult boardShow(void* user, const HaylenStruct* arguments, HaylenError* error) {
    BoardState* state = (BoardState*)user;
    const HaylenCoreTypesTable* types = (const HaylenCoreTypesTable*)state->types.table;
    const HaylenCoreEventsDelivery* delivery = (const HaylenCoreEventsDelivery*)arguments;
    HaylenVariant output;
    const HaylenResult result = types->read(state->types.self, delivery->event, state->outputProperty, &output, error);
    if (result != HAYLEN_RESULT_OK || output.value.integer != (int64_t)state->output || state->mounted == state->output) {
        return result;
    }

    return boardMount(state, error);
}

static HaylenResult boardConnect(void* user, const HaylenStruct* arguments, HaylenError* error) {
    BoardState* state = (BoardState*)user;
    const HaylenCoreTypesTable* types = (const HaylenCoreTypesTable*)state->types.table;
    const HaylenPlatformAppOutputsTable* outputs = (const HaylenPlatformAppOutputsTable*)state->outputs.table;
    const HaylenCoreEventsDelivery* delivery = (const HaylenCoreEventsDelivery*)arguments;
    HaylenPlatformOutputsOptions options;
    HaylenVariant display;
    const HaylenResult result = types->read(state->types.self, delivery->event, state->displayProperty, &display, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_PLATFORM_OUTPUTS_OPTIONS_TYPE;
    options.fullscreen = true;
    options.size.x = 1280.0F;
    options.size.y = 720.0F;
    options.title = boardText("Scoreboard");
    return outputs->open(state->outputs.self, display.value.string, &options, state->owner, &state->output, error);
}

// Listens to an event of the engine by its name and finds the property that the listener reads.
static HaylenResult boardListen(BoardState* state, const char* event, const char* property, uint32_t* propertyId, HaylenCallback listener, HaylenError* error) {
    const HaylenCoreTypesTable* types = (const HaylenCoreTypesTable*)state->types.table;
    const HaylenCoreEventsTable* events = (const HaylenCoreEventsTable*)state->events.table;
    HaylenCoreEventsListenOptions options;
    uint32_t type = 0;
    HaylenResult result = types->find(state->types.self, boardText(event), &type, error);
    if (result == HAYLEN_RESULT_OK) {
        result = types->findProperty(state->types.self, type, boardText(property), propertyId, error);
    }

    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_CORE_EVENTS_LISTEN_OPTIONS_TYPE;
    options.owner = state->owner;
    options.channel = boardText("");
    return events->listen(state->events.self, type, listener, &options, error);
}

static HaylenResult boardStart(void* self, const HaylenKernel* kernel, HaylenError* error) {
    BoardState* state = (BoardState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    const HaylenCallback connect = {boardConnect, state, NULL};
    const HaylenCallback show = {boardShow, state, NULL};
    HaylenCoreLifetimesOptions options;
    HaylenResult result = HAYLEN_RESULT_OK;
    (void)kernel;
    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    result = lifetimes->create(state->lifetimes.self, &options, &state->owner, error);
    if (result == HAYLEN_RESULT_OK) {
        result = boardListen(state, "DisplayConnected", "display", &state->displayProperty, connect, error);
    }

    return result == HAYLEN_RESULT_OK ? boardListen(state, "OutputShown", "output", &state->outputProperty, show, error) : result;
}

static void boardStop(void* self) {
    BoardState* state = (BoardState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    lifetimes->end(state->lifetimes.self, state->owner);
}

HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_board(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    BoardState* state = (BoardState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->requirements[0].service = boardText(HAYLEN_CORE_LIFETIMES_SERVICE);
    state->requirements[0].resolved = &state->lifetimes;
    state->requirements[1].service = boardText(HAYLEN_CORE_TYPES_SERVICE);
    state->requirements[1].resolved = &state->types;
    state->requirements[2].service = boardText(HAYLEN_CORE_EVENTS_SERVICE);
    state->requirements[2].resolved = &state->events;
    state->requirements[3].service = boardText(HAYLEN_PLATFORM_APP_OUTPUTS_SERVICE);
    state->requirements[3].resolved = &state->outputs;
    state->requirements[4].service = boardText(HAYLEN_UI_SURFACES_SERVICE);
    state->requirements[4].resolved = &state->surfaces;
    state->requirements[5].service = boardText(HAYLEN_UI_GUIS_SERVICE);
    state->requirements[5].resolved = &state->guis;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = boardText("c-board");
    definition->name = boardText("Scoreboard of C");
    definition->version = boardText("1.0.0");
    definition->requirements = state->requirements;
    definition->requirementCount = BOARD_REQUIREMENTS;
    definition->self = state;
    definition->start = boardStart;
    definition->stop = boardStop;
    definition->release = free;
    return HAYLEN_RESULT_OK;
}
