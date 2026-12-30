#include "KeysPlugin.h"

#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenNet.h"

// The services that the plugin requires.
enum { KEYS_REQUIREMENTS = 3 };

// What the plugin keeps for one engine, which its definition points to: the service that it provides, the lifetimes, the HTTP client and its interceptors, the owner of its interceptor, the address of the key, the time of a hold and the request that it holds.
typedef struct KeysState {
    HaylenServiceProvision provisions[1];
    HaylenServiceRequirement requirements[KEYS_REQUIREMENTS];
    HaylenObject lifetimes;
    HaylenObject http;
    HaylenObject interceptors;
    char address[256];
    double seconds;
    HaylenOwner owner;
    HaylenHandle interceptor;
    HaylenHandle request;
    HaylenHandle hold;
} KeysState;

static HaylenString keysText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

static HaylenResult keysRelease(void* self, HaylenError* error) {
    const KeysState* state = (const KeysState*)self;
    return ((const HaylenNetHttpTable*)state->http.table)->releaseHold(state->http.self, state->hold, error);
}

static HaylenResult keysChange(void* self, HaylenError* error) {
    const KeysState* state = (const KeysState*)self;
    return ((const HaylenNetHttpTable*)state->http.table)->setHeader(state->http.self, state->request, keysText("Range"), keysText("bytes=0-0"), error);
}

// The new key goes into the request that waits for it, which then leaves.
static HaylenResult keysHear(void* user, const HaylenStruct* arguments, HaylenError* error) {
    KeysState* state = (KeysState*)user;
    const HaylenNetHttpTable* http = (const HaylenNetHttpTable*)state->http.table;
    const HaylenNetHttpAnswer* answer = (const HaylenNetHttpAnswer*)arguments;
    const HaylenString key = {(const char*)answer->response.body.data, answer->response.body.size};
    const HaylenResult result = http->setHeader(state->http.self, state->request, keysText("Range"), key, error);
    return result == HAYLEN_RESULT_OK ? keysRelease(state, error) : result;
}

static void keysForget(void* user) {
    (void)user;
}

// The request of the key is confidential, so it passes no interceptor and waits for none.
static HaylenResult keysRenew(KeysState* state, HaylenError* error) {
    const HaylenNetHttpTable* http = (const HaylenNetHttpTable*)state->http.table;
    const HaylenCallback done = {.invoke = keysHear, .user = state, .release = keysForget};
    HaylenNetHttpRequest request;
    HaylenNetHttpSendOptions options;
    HaylenHandle sent = 0;
    memset(&request, 0, sizeof request);
    request.header.type = HAYLEN_NET_HTTP_REQUEST_TYPE;
    request.url = keysText(state->address);
    request.timeout = 10.0F;
    request.maxResponseBytes = 64;
    request.confidential = true;
    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_NET_HTTP_SEND_OPTIONS_TYPE;
    return http->send(state->http.self, &request, &options, done, &sent, error);
}

static HaylenResult keysPrepare(void* self, HaylenHandle request, const HaylenNetHttpRequest* info, HaylenError* error) {
    KeysState* state = (KeysState*)self;
    const HaylenNetHttpTable* http = (const HaylenNetHttpTable*)state->http.table;
    HaylenNetHttpHoldOptions options;
    HaylenResult result = HAYLEN_RESULT_OK;
    (void)info;
    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_NET_HTTP_HOLD_OPTIONS_TYPE;
    options.seconds = state->seconds;
    options.reason = keysText("a new key of the player");
    state->request = request;
    result = http->hold(state->http.self, request, &options, &state->hold, error);
    return result == HAYLEN_RESULT_OK && state->address[0] != '\0' ? keysRenew(state, error) : result;
}

static bool keysHearsContent(void* self) {
    (void)self;
    return false;
}

static HaylenResult keysComplete(void* self, const HaylenNetHttpRequest* info, const HaylenNetHttpAnswer* answer, HaylenError* error) {
    (void)self;
    (void)info;
    (void)answer;
    (void)error;
    return HAYLEN_RESULT_OK;
}

static HaylenResult keysStart(void* self, HaylenString address, double seconds, HaylenError* error) {
    static const HaylenNetHttpInterceptorTable table = {.prepare = keysPrepare, .hearsContent = keysHearsContent, .complete = keysComplete};
    KeysState* state = (KeysState*)self;
    const HaylenObject interceptor = {&table, state};
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    HaylenCoreLifetimesOptions owner;
    HaylenResult result = HAYLEN_RESULT_OK;
    if (address.size >= sizeof state->address) {
        return HAYLEN_RESULT_INVALID;
    }

    if (address.size > 0) {
        memcpy(state->address, address.data, address.size);
    }

    state->address[address.size] = '\0';
    state->seconds = seconds;
    memset(&owner, 0, sizeof owner);
    owner.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    result = lifetimes->create(state->lifetimes.self, &owner, &state->owner, error);
    return result != HAYLEN_RESULT_OK ? result : ((const HaylenNetHttpInterceptorsTable*)state->interceptors.table)->add(state->interceptors.self, keysText("c-keys.Renewal"), interceptor, state->owner, &state->interceptor, error);
}

static void keysStop(void* self) {
    KeysState* state = (KeysState*)self;
    if (state->owner != 0) {
        ((const HaylenCoreLifetimesTable*)state->lifetimes.table)->end(state->lifetimes.self, state->owner);
        state->owner = 0;
    }
}

static void keysFree(void* self) {
    free(self);
}

// The state of each definition holds everything that the definition points to, which `keysFree` frees.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_keys(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static const TestKeysTable table = {keysStart, keysRelease, keysChange};
    KeysState* state = (KeysState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->provisions[0].service = keysText(TEST_KEYS_SERVICE);
    state->provisions[0].object.table = &table;
    state->provisions[0].object.self = state;
    state->requirements[0].service = keysText(HAYLEN_NET_HTTP_SERVICE);
    state->requirements[0].resolved = &state->http;
    state->requirements[1].service = keysText(HAYLEN_NET_HTTP_INTERCEPTORS_SERVICE);
    state->requirements[1].resolved = &state->interceptors;
    state->requirements[2].service = keysText(HAYLEN_CORE_LIFETIMES_SERVICE);
    state->requirements[2].resolved = &state->lifetimes;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = keysText("c-keys");
    definition->name = keysText("Keys of C");
    definition->version = keysText("1.0.0");
    definition->provisions = state->provisions;
    definition->provisionCount = 1;
    definition->requirements = state->requirements;
    definition->requirementCount = KEYS_REQUIREMENTS;
    definition->self = state;
    definition->stop = keysStop;
    definition->release = keysFree;
    return HAYLEN_RESULT_OK;
}
