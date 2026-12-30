#include "DepotPlugin.h"

#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenNet.h"

// What the plugin keeps for the process, which its definition points to: the services that it requires, the lifetimes of the process, the registries of the engine that runs and the owner of what it added to them.
typedef struct DepotState {
    HaylenServiceRequirement requirements[4];
    HaylenObject lifetimes;
    HaylenObject transports;
    HaylenObject matchmakers;
    HaylenObject authenticators;
    HaylenOwner owner;
} DepotState;

static HaylenString depotText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

static HaylenResult depotRefuse(HaylenError* error) {
    if (error != NULL) {
        error->write(error->user, depotText("The depot has no store behind it."), depotText(""));
    }

    return HAYLEN_RESULT_UNSUPPORTED;
}

static void depotLetGo(HaylenCallback callback) {
    if (callback.release != NULL) {
        callback.release(callback.user);
    }
}

static HaylenResult depotOpen(void* self, uint32_t role, HaylenVariant options, HaylenObject* result, HaylenError* error) {
    (void)self;
    (void)role;
    (void)options;
    (void)result;
    return depotRefuse(error);
}

static HaylenResult depotHostLobby(void* self, HaylenCallback events, const HaylenNetMatchmakerLobbyOptions* options, HaylenObject* result, HaylenError* error) {
    (void)self;
    (void)options;
    (void)result;
    depotLetGo(events);
    return depotRefuse(error);
}

static HaylenResult depotJoinLobby(void* self, HaylenString lobby, HaylenCallback events, const HaylenNetMatchmakerJoinOptions* options, HaylenObject* result, HaylenError* error) {
    (void)self;
    (void)lobby;
    (void)options;
    (void)result;
    depotLetGo(events);
    return depotRefuse(error);
}

static HaylenResult depotJoinOrHostLobby(void* self, HaylenVariant filter, HaylenCallback events, const HaylenNetMatchmakerLobbyOptions* options, HaylenObject* result, HaylenError* error) {
    (void)self;
    (void)filter;
    (void)options;
    (void)result;
    depotLetGo(events);
    return depotRefuse(error);
}

static HaylenResult depotFindLobbies(void* self, const HaylenNetMatchmakerSearchOptions* options, HaylenCallback done, HaylenError* error) {
    (void)self;
    (void)options;
    depotLetGo(done);
    return depotRefuse(error);
}

static HaylenResult depotSignIn(void* self, HaylenVariant options, HaylenCallback done, HaylenError* error) {
    (void)self;
    (void)options;
    depotLetGo(done);
    return depotRefuse(error);
}

static HaylenResult depotSignOut(void* self, HaylenError* error) {
    (void)self;
    return depotRefuse(error);
}

static void depotStop(void* self) {
    DepotState* state = (DepotState*)self;
    ((const HaylenCoreLifetimesTable*)state->lifetimes.table)->end(state->lifetimes.self, state->owner);
    state->owner = 0;
}

// Each engine has registries of its own, so what the depot adds ends with an owner of that engine.
static HaylenResult depotStart(void* self, const HaylenKernel* kernel, HaylenError* error) {
    static const HaylenNetTransportTable transport = {.open = depotOpen};
    static const HaylenNetMatchmakerTable matchmaker = {.hostLobby = depotHostLobby, .joinLobby = depotJoinLobby, .joinOrHostLobby = depotJoinOrHostLobby, .findLobbies = depotFindLobbies};
    static const HaylenNetAuthenticatorTable authenticator = {.signIn = depotSignIn, .signOut = depotSignOut};
    DepotState* state = (DepotState*)self;
    const HaylenObject transportObject = {&transport, state};
    const HaylenObject matchmakerObject = {&matchmaker, state};
    const HaylenObject authenticatorObject = {&authenticator, state};
    HaylenCoreLifetimesOptions options;
    HaylenHandle handle = 0;
    HaylenResult result = HAYLEN_RESULT_OK;
    (void)kernel;

    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    result = ((const HaylenCoreLifetimesTable*)state->lifetimes.table)->create(state->lifetimes.self, &options, &state->owner, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    result = ((const HaylenNetTransportsTable*)state->transports.table)->add(state->transports.self, depotText(TEST_DEPOT_NAME), transportObject, state->owner, &handle, error);
    if (result == HAYLEN_RESULT_OK) {
        result = ((const HaylenNetMatchmakersTable*)state->matchmakers.table)->add(state->matchmakers.self, depotText(TEST_DEPOT_NAME), matchmakerObject, state->owner, &handle, error);
    }

    if (result == HAYLEN_RESULT_OK) {
        result = ((const HaylenNetAuthenticatorsTable*)state->authenticators.table)->add(state->authenticators.self, depotText(TEST_DEPOT_NAME), authenticatorObject, state->owner, &handle, error);
    }

    if (result != HAYLEN_RESULT_OK) {
        depotStop(state);
    }

    return result;
}

static void depotRelease(void* self) {
    free(self);
}

// The state of each definition holds everything that the definition points to, which `depotRelease` frees.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_depot_process(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    DepotState* state = (DepotState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->requirements[0].service = depotText(HAYLEN_CORE_LIFETIMES_SERVICE);
    state->requirements[0].resolved = &state->lifetimes;
    state->requirements[1].service = depotText(HAYLEN_NET_TRANSPORTS_SERVICE);
    state->requirements[1].flags = HAYLEN_REQUIREMENT_ENGINE;
    state->requirements[1].resolved = &state->transports;
    state->requirements[2].service = depotText(HAYLEN_NET_MATCHMAKERS_SERVICE);
    state->requirements[2].flags = HAYLEN_REQUIREMENT_ENGINE;
    state->requirements[2].resolved = &state->matchmakers;
    state->requirements[3].service = depotText(HAYLEN_NET_AUTHENTICATORS_SERVICE);
    state->requirements[3].flags = HAYLEN_REQUIREMENT_ENGINE;
    state->requirements[3].resolved = &state->authenticators;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_PROCESS;
    definition->id = depotText("c-depot");
    definition->name = depotText("Depot of C");
    definition->version = depotText("1.0.0");
    definition->requirements = state->requirements;
    definition->requirementCount = 4;
    definition->self = state;
    definition->start = depotStart;
    definition->stop = depotStop;
    definition->release = depotRelease;
    return HAYLEN_RESULT_OK;
}
