#include "CourierPlugin.h"

#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenNet.h"

// What the courier carries, which the server answers as it is.
static const char COURIER_LETTER[] = "A letter of C.";

// What the plugin keeps for one engine, which its definition points to: the service that it provides, the sockets of the engine, the connection and the answer.
typedef struct CourierState {
    HaylenServiceProvision provisions[1];
    HaylenServiceRequirement requirements[1];
    HaylenObject sockets;
    HaylenObject socket;
    char answer[sizeof COURIER_LETTER];
    size_t size;
    bool done;
} CourierState;

static HaylenString courierText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

static void courierLeave(void* self) {
    CourierState* state = (CourierState*)self;
    const HaylenObject socket = state->socket;
    memset(&state->socket, 0, sizeof state->socket);
    if (socket.table != NULL) {
        ((const HaylenNetSocketTable*)socket.table)->release(socket.self);
    }
}

// The letter leaves once the connection opened, and its last piece ends the connection inside the callback.
static HaylenResult courierHear(void* user, const HaylenStruct* arguments, HaylenError* error) {
    CourierState* state = (CourierState*)user;
    const HaylenNetSocketEvent* event = (const HaylenNetSocketEvent*)arguments;
    if (event->kind == HAYLEN_NET_SOCKET_EVENT_KIND_OPENED) {
        const HaylenBytes letter = {COURIER_LETTER, strlen(COURIER_LETTER)};
        return ((const HaylenNetSocketTable*)state->socket.table)->send(state->socket.self, letter, error);
    }

    if (event->kind == HAYLEN_NET_SOCKET_EVENT_KIND_RECEIVED) {
        const size_t room = strlen(COURIER_LETTER) - state->size;
        const size_t count = event->data.size < room ? event->data.size : room;
        memcpy(state->answer + state->size, event->data.data, count);
        state->size += count;
        if (state->size == strlen(COURIER_LETTER)) {
            courierLeave(state);
        }
    }

    return HAYLEN_RESULT_OK;
}

static void courierReleaseCallback(void* user) {
    ((CourierState*)user)->done = true;
}

static HaylenResult courierCarry(void* self, uint32_t port, HaylenError* error) {
    CourierState* state = (CourierState*)self;
    const HaylenNetSocketsTable* sockets = (const HaylenNetSocketsTable*)state->sockets.table;
    const HaylenCallback events = {.invoke = courierHear, .user = state, .release = courierReleaseCallback};
    HaylenNetSocketsSocketOptions options;
    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_NET_SOCKETS_SOCKET_OPTIONS_TYPE;
    options.noDelay = true;
    state->size = 0;
    state->done = false;
    return sockets->connectSocket(state->sockets.self, courierText("127.0.0.1"), port, &options, events, &state->socket, error);
}

static HaylenString courierGetAnswer(void* self) {
    const CourierState* state = (const CourierState*)self;
    const HaylenString answer = {state->answer, state->size};
    return answer;
}

static bool courierIsDone(void* self) {
    return ((const CourierState*)self)->done;
}

static void courierRelease(void* self) {
    free(self);
}

// The state of each definition holds everything that the definition points to, which `courierRelease` frees.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_courier(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static const TestCourierTable table = {courierCarry, courierGetAnswer, courierIsDone};
    CourierState* state = (CourierState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->provisions[0].service = courierText(TEST_COURIER_SERVICE);
    state->provisions[0].object.table = &table;
    state->provisions[0].object.self = state;
    state->requirements[0].service = courierText(HAYLEN_NET_SOCKETS_SERVICE);
    state->requirements[0].resolved = &state->sockets;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = courierText("c-courier");
    definition->name = courierText("Courier of C");
    definition->version = courierText("1.0.0");
    definition->provisions = state->provisions;
    definition->provisionCount = 1;
    definition->requirements = state->requirements;
    definition->requirementCount = 1;
    definition->self = state;
    definition->stop = courierLeave;
    definition->release = courierRelease;
    return HAYLEN_RESULT_OK;
}
