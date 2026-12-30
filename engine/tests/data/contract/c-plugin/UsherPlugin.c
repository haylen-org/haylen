#include "UsherPlugin.h"

#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenUi.h"

// The services that the plugin requires and the room of its log.
enum { USHER_REQUIREMENTS = 5, USHER_LOG_SIZE = 2048 };

// What the plugin keeps for one engine: the services that it requires, the owner of its listeners, the types of the two events of screens, its log and the GUI that it heard last.
typedef struct UsherState {
    HaylenServiceProvision provisions[1];
    HaylenServiceRequirement requirements[USHER_REQUIREMENTS];
    HaylenObject lifetimes;
    HaylenObject types;
    HaylenObject events;
    HaylenObject guis;
    HaylenObject navigation;
    HaylenOwner owner;
    uint32_t appeared;
    uint32_t disappeared;
    HaylenHandle gui;
    char log[USHER_LOG_SIZE];
    size_t logSize;
} UsherState;

static HaylenString usherText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

static void usherWrite(UsherState* state, HaylenString text) {
    if (text.size > 0 && state->logSize + text.size < USHER_LOG_SIZE) {
        memcpy(state->log + state->logSize, text.data, text.size);
        state->logSize += text.size;
        state->log[state->logSize] = '\0';
    }
}

static HaylenResult usherWriteField(UsherState* state, HaylenInstance event, const char* field, HaylenError* error) {
    const HaylenCoreTypesTable* types = (const HaylenCoreTypesTable*)state->types.table;
    uint32_t property = 0;
    HaylenResult result = types->findProperty(state->types.self, event.type, usherText(field), &property, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    HaylenVariant value;
    result = types->read(state->types.self, event, property, &value, error);
    if (result == HAYLEN_RESULT_OK) {
        usherWrite(state, value.value.string);
    }

    return result;
}

static HaylenResult usherHearScreen(void* user, const HaylenStruct* arguments, HaylenError* error) {
    UsherState* state = (UsherState*)user;
    const HaylenInstance event = ((const HaylenCoreEventsDelivery*)arguments)->event;
    HaylenResult result = HAYLEN_RESULT_OK;
    usherWrite(state, usherText(event.type == state->appeared ? "+" : "-"));
    result = usherWriteField(state, event, "name", error);
    usherWrite(state, usherText(" "));
    result = result == HAYLEN_RESULT_OK ? usherWriteField(state, event, "location", error) : result;
    usherWrite(state, usherText("\n"));
    return result;
}

static HaylenResult usherHearNode(void* user, const HaylenStruct* arguments, HaylenError* error) {
    UsherState* state = (UsherState*)user;
    const HaylenUiGuisEvent* event = (const HaylenUiGuisEvent*)arguments;
    (void)error;
    if (event->name.size != 5 || memcmp(event->name.data, "click", 5) != 0) {
        return HAYLEN_RESULT_OK;
    }

    state->gui = event->gui;
    usherWrite(state, usherText("click "));
    usherWrite(state, event->node);
    usherWrite(state, usherText("\n"));
    return HAYLEN_RESULT_OK;
}

static HaylenResult usherListen(UsherState* state, const char* event, uint32_t* type, HaylenError* error) {
    const HaylenCoreTypesTable* types = (const HaylenCoreTypesTable*)state->types.table;
    const HaylenCoreEventsTable* events = (const HaylenCoreEventsTable*)state->events.table;
    const HaylenCallback listener = {usherHearScreen, state, NULL};
    HaylenCoreEventsListenOptions options;
    const HaylenResult result = types->find(state->types.self, usherText(event), type, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_CORE_EVENTS_LISTEN_OPTIONS_TYPE;
    options.owner = state->owner;
    return events->listen(state->events.self, *type, listener, &options, error);
}

static const char* usherGetLog(void* self) {
    return ((const UsherState*)self)->log;
}

static HaylenResult usherHideLast(void* self, HaylenError* error) {
    const UsherState* state = (const UsherState*)self;
    return ((const HaylenUiGuisTable*)state->guis.table)->hide(state->guis.self, state->gui, error);
}

static HaylenResult usherStart(void* self, const HaylenKernel* kernel, HaylenError* error) {
    UsherState* state = (UsherState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    const HaylenUiGuisTable* guis = (const HaylenUiGuisTable*)state->guis.table;
    const HaylenCallback listener = {usherHearNode, state, NULL};
    HaylenCoreLifetimesOptions options;
    HaylenHandle heard = 0;
    HaylenResult result = HAYLEN_RESULT_OK;
    (void)kernel;
    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    result = lifetimes->create(state->lifetimes.self, &options, &state->owner, error);
    result = result == HAYLEN_RESULT_OK ? usherListen(state, "ScreenAppeared", &state->appeared, error) : result;
    result = result == HAYLEN_RESULT_OK ? usherListen(state, "ScreenDisappeared", &state->disappeared, error) : result;
    return result == HAYLEN_RESULT_OK ? guis->listenAll(state->guis.self, listener, state->owner, &heard, error) : result;
}

static void usherStop(void* self) {
    UsherState* state = (UsherState*)self;
    if (state->owner != 0) {
        ((const HaylenCoreLifetimesTable*)state->lifetimes.table)->end(state->lifetimes.self, state->owner);
        state->owner = 0;
    }
}

static void usherRelease(void* self) {
    usherStop(self);
    free(self);
}

HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_usher(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static const TestUsherTable table = {usherGetLog, usherHideLast};
    UsherState* state = (UsherState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->provisions[0].service = usherText(TEST_USHER_SERVICE);
    state->provisions[0].object.table = &table;
    state->provisions[0].object.self = state;
    state->requirements[0].service = usherText(HAYLEN_CORE_LIFETIMES_SERVICE);
    state->requirements[0].resolved = &state->lifetimes;
    state->requirements[1].service = usherText(HAYLEN_CORE_TYPES_SERVICE);
    state->requirements[1].resolved = &state->types;
    state->requirements[2].service = usherText(HAYLEN_CORE_EVENTS_SERVICE);
    state->requirements[2].resolved = &state->events;
    state->requirements[3].service = usherText(HAYLEN_UI_GUIS_SERVICE);
    state->requirements[3].resolved = &state->guis;
    state->requirements[4].service = usherText(HAYLEN_UI_NAVIGATION_SERVICE);
    state->requirements[4].resolved = &state->navigation;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = usherText("c-usher");
    definition->name = usherText("Usher of C");
    definition->version = usherText("1.0.0");
    definition->provisions = state->provisions;
    definition->provisionCount = 1;
    definition->requirements = state->requirements;
    definition->requirementCount = USHER_REQUIREMENTS;
    definition->self = state;
    definition->start = usherStart;
    definition->stop = usherStop;
    definition->release = usherRelease;
    return HAYLEN_RESULT_OK;
}
