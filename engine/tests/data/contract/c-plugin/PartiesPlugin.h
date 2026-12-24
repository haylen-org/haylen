#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The qualified name of the service that the parties of C provide.
static const char TEST_PARTIES_SERVICE[] = "test.Parties";

// The name under which the parties of C share the peer of their server.
static const char TEST_PARTIES_HOST[] = "c-parties.Host";

// The parties of C: a server over WebSockets or over UDP on this machine, whose peer the plugin shares, a round of the party that joins a client once the server listens and passes a greeting and its answer, whether the client heard the answer, a greeting to a player over a peer that the app shares, and the end of the party.
typedef struct TestPartiesTable {
    HaylenResult (*host)(void* self, bool webSocket, HaylenError* error);
    HaylenResult (*play)(void* self, HaylenError* error);
    bool (*isAnswered)(void* self);
    HaylenResult (*greet)(void* self, HaylenString peer, uint32_t player, HaylenError* error);
    void (*leave)(void* self);
} TestPartiesTable;

// The entry of the plugin `c-parties`, a plugin of the engine written in C11 that opens sessions of players through the contract alone.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_parties(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
