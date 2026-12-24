#include "PartiesPlugin.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenNet.h"

// The services that the plugin requires, and the ID of the server of every session.
enum { PARTIES_REQUIREMENTS = 3, PARTIES_SERVER = 1 };

// One side of the party: its session, its peer and what the last round of its peer told.
typedef struct PartiesSide {
    HaylenObject session;
    HaylenObject peer;
    uint32_t joined;
    uint32_t sender;
    bool heard;
} PartiesSide;

// What the plugin keeps for one engine, which its definition points to: the service that it provides, the ones that it requires and the party.
typedef struct PartiesState {
    HaylenServiceProvision provisions[1];
    HaylenServiceRequirement requirements[PARTIES_REQUIREMENTS];
    HaylenObject sessions;
    HaylenObject peers;
    HaylenObject lifetimes;
    PartiesSide server;
    PartiesSide client;
    HaylenOwner owner;
    bool webSocket;
    bool answered;
} PartiesState;

static HaylenString partiesText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

static HaylenResult partiesOpen(const PartiesState* state, uint32_t role, uint32_t port, HaylenObject* session, HaylenError* error) {
    const HaylenNetSessionsTable* sessions = (const HaylenNetSessionsTable*)state->sessions.table;
    char url[64];
    HaylenNetSessionsUdpOptions udp;
    HaylenNetSessionsWebSocketOptions webSocket;
    if (state->webSocket) {
        (void)snprintf(url, sizeof url, "ws://127.0.0.1:%u", (unsigned)port);
        memset(&webSocket, 0, sizeof webSocket);
        webSocket.header.type = HAYLEN_NET_SESSIONS_WEB_SOCKET_OPTIONS_TYPE;
        webSocket.role = role;
        webSocket.url = partiesText(url);
        webSocket.host = partiesText("127.0.0.1");
        return sessions->openWebSocket(state->sessions.self, &webSocket, session, error);
    }

    memset(&udp, 0, sizeof udp);
    udp.header.type = HAYLEN_NET_SESSIONS_UDP_OPTIONS_TYPE;
    udp.role = role;
    udp.host = partiesText("127.0.0.1");
    udp.port = port;
    return sessions->openUdp(state->sessions.self, &udp, session, error);
}

static HaylenResult partiesEnter(PartiesState* state, PartiesSide* side, uint32_t role, uint32_t port, HaylenError* error) {
    const HaylenNetSessionTable* session = NULL;
    const HaylenResult opened = partiesOpen(state, role, port, &side->session, error);
    if (opened != HAYLEN_RESULT_OK) {
        return opened;
    }

    session = (const HaylenNetSessionTable*)side->session.table;
    return session->addPeer(side->session.self, &side->peer, error);
}

// The owner of the shared peer, which ends as the party leaves.
static HaylenResult partiesMakeOwner(PartiesState* state, HaylenError* error) {
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    HaylenCoreLifetimesOptions options;
    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    return lifetimes->create(state->lifetimes.self, &options, &state->owner, error);
}

static HaylenResult partiesHost(void* self, bool webSocket, HaylenError* error) {
    PartiesState* state = (PartiesState*)self;
    const HaylenNetPeersTable* peers = (const HaylenNetPeersTable*)state->peers.table;
    HaylenHandle shared = 0;
    HaylenResult result = HAYLEN_RESULT_OK;
    state->webSocket = webSocket;
    result = partiesEnter(state, &state->server, HAYLEN_NET_PEER_ROLE_SERVER, 0, error);
    if (result == HAYLEN_RESULT_OK) {
        result = partiesMakeOwner(state, error);
    }

    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    return peers->add(state->peers.self, partiesText(TEST_PARTIES_HOST), state->server.peer, state->owner, &shared, error);
}

// Keeps who joined and who sent something, since the event lasts only for the call.
static void partiesHear(void* user, const void* item) {
    PartiesSide* side = (PartiesSide*)user;
    const HaylenNetPeerEvent* event = (const HaylenNetPeerEvent*)item;
    if (event->kind == HAYLEN_NET_PEER_EVENT_KIND_JOINED) {
        side->joined = event->player;
    } else if (event->kind == HAYLEN_NET_PEER_EVENT_KIND_RECEIVED) {
        side->sender = event->player;
        side->heard = true;
    }
}

static void partiesListen(PartiesSide* side) {
    const HaylenNetPeerTable* peer = (const HaylenNetPeerTable*)side->peer.table;
    const HaylenSink sink = {.write = partiesHear, .user = side};
    side->joined = 0;
    side->heard = false;
    peer->receive(side->peer.self, sink);
}

static HaylenResult partiesSay(HaylenObject object, uint32_t player, const char* text, HaylenError* error) {
    const HaylenNetPeerTable* peer = (const HaylenNetPeerTable*)object.table;
    const HaylenBytes data = {text, strlen(text)};
    return peer->send(object.self, player, HAYLEN_NET_PEER_CHANNEL_RELIABLE_ORDERED, data, error);
}

// The client joins once the server knows its port, greets the server as it joins it, and the server answers whoever greeted it.
static HaylenResult partiesPlay(void* self, HaylenError* error) {
    PartiesState* state = (PartiesState*)self;
    const HaylenNetSessionTable* server = (const HaylenNetSessionTable*)state->server.session.table;
    HaylenResult result = HAYLEN_RESULT_OK;
    if (state->client.session.table == NULL) {
        const uint32_t port = server->getPort(state->server.session.self);
        return port == 0 ? HAYLEN_RESULT_OK : partiesEnter(state, &state->client, HAYLEN_NET_PEER_ROLE_CLIENT, port, error);
    }

    partiesListen(&state->client);
    state->answered = state->answered || state->client.heard;
    if (state->client.joined == PARTIES_SERVER) {
        result = partiesSay(state->client.peer, PARTIES_SERVER, "Hello.", error);
    }

    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    partiesListen(&state->server);
    return state->server.heard ? partiesSay(state->server.peer, state->server.sender, "Welcome.", error) : HAYLEN_RESULT_OK;
}

static bool partiesIsAnswered(void* self) {
    return ((const PartiesState*)self)->answered;
}

static HaylenResult partiesGreet(void* self, HaylenString peer, uint32_t player, HaylenError* error) {
    const PartiesState* state = (const PartiesState*)self;
    const HaylenNetPeersTable* peers = (const HaylenNetPeersTable*)state->peers.table;
    HaylenObject found;
    const HaylenResult result = peers->find(state->peers.self, peer, &found, error);
    return result == HAYLEN_RESULT_OK ? partiesSay(found, player, "Hello.", error) : result;
}

static void partiesPart(PartiesSide* side) {
    if (side->peer.table != NULL) {
        ((const HaylenNetPeerTable*)side->peer.table)->release(side->peer.self);
    }

    if (side->session.table != NULL) {
        ((const HaylenNetSessionTable*)side->session.table)->release(side->session.self);
    }

    memset(side, 0, sizeof *side);
}

// The shared peer leaves before its release.
static void partiesLeave(void* self) {
    PartiesState* state = (PartiesState*)self;
    if (state->owner != 0) {
        ((const HaylenCoreLifetimesTable*)state->lifetimes.table)->end(state->lifetimes.self, state->owner);
        state->owner = 0;
    }

    partiesPart(&state->client);
    partiesPart(&state->server);
    state->answered = false;
}

static void partiesRelease(void* self) {
    free(self);
}

// The state of each definition holds everything that the definition points to, which `partiesRelease` frees.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_parties(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static const TestPartiesTable table = {partiesHost, partiesPlay, partiesIsAnswered, partiesGreet, partiesLeave};
    PartiesState* state = (PartiesState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->provisions[0].service = partiesText(TEST_PARTIES_SERVICE);
    state->provisions[0].object.table = &table;
    state->provisions[0].object.self = state;

    state->requirements[0].service = partiesText(HAYLEN_NET_SESSIONS_SERVICE);
    state->requirements[0].resolved = &state->sessions;
    state->requirements[1].service = partiesText(HAYLEN_NET_PEERS_SERVICE);
    state->requirements[1].resolved = &state->peers;
    state->requirements[2].service = partiesText(HAYLEN_CORE_LIFETIMES_SERVICE);
    state->requirements[2].resolved = &state->lifetimes;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = partiesText("c-parties");
    definition->name = partiesText("Parties of C");
    definition->version = partiesText("1.0.0");
    definition->provisions = state->provisions;
    definition->provisionCount = 1;
    definition->requirements = state->requirements;
    definition->requirementCount = PARTIES_REQUIREMENTS;
    definition->self = state;
    definition->stop = partiesLeave;
    definition->release = partiesRelease;
    return HAYLEN_RESULT_OK;
}
