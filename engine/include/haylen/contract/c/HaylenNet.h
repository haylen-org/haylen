// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `8e7d48f87f7cb1b0af901cf92d0c82c4686e79fd18021270bb09c9e43a9bc9f0`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContractVersion.h"

#ifdef __cplusplus
extern "C" {
#endif

// The network of the app, which the built-in plugin `haylen.net` provides: the WebSockets and the TCP sockets that it opens on the event loop of the engine, whose events it delivers at the start of every frame and whose connections it reports on the event bus.

// A WebSocket connected, at its first connection or after it reconnected.
typedef struct HaylenNetSocketsWebSocketConnected {
    HaylenStruct header;
    HaylenString url;
    HaylenString protocol;
} HaylenNetSocketsWebSocketConnected;

// The id of the type of `HaylenNetSocketsWebSocketConnected`, the hash of `haylen.net.Sockets.WebSocketConnected`.
static const uint64_t HAYLEN_NET_SOCKETS_WEB_SOCKET_CONNECTED_TYPE = 0x924D5F67BAEC01E7ULL;

// The name of the type of `HaylenNetSocketsWebSocketConnected` in the type registry, by which plugins hear the event and scripts hear it with a lowercase first letter.
static const char HAYLEN_NET_SOCKETS_WEB_SOCKET_CONNECTED_NAME[] = "WebSocketConnected";

// A WebSocket lost its connection, because either side closed it or the network failed.
typedef struct HaylenNetSocketsWebSocketDisconnected {
    HaylenStruct header;
    HaylenString url;
    int32_t code;
    HaylenString reason;
} HaylenNetSocketsWebSocketDisconnected;

// The id of the type of `HaylenNetSocketsWebSocketDisconnected`, the hash of `haylen.net.Sockets.WebSocketDisconnected`.
static const uint64_t HAYLEN_NET_SOCKETS_WEB_SOCKET_DISCONNECTED_TYPE = 0x46C119E14FB8943BULL;

// The name of the type of `HaylenNetSocketsWebSocketDisconnected` in the type registry, by which plugins hear the event and scripts hear it with a lowercase first letter.
static const char HAYLEN_NET_SOCKETS_WEB_SOCKET_DISCONNECTED_NAME[] = "WebSocketDisconnected";

// A WebSocket that reconnects waits before its next attempt.
typedef struct HaylenNetSocketsWebSocketReconnecting {
    HaylenStruct header;
    HaylenString url;
    int32_t attempt;
    float delay;
} HaylenNetSocketsWebSocketReconnecting;

// The id of the type of `HaylenNetSocketsWebSocketReconnecting`, the hash of `haylen.net.Sockets.WebSocketReconnecting`.
static const uint64_t HAYLEN_NET_SOCKETS_WEB_SOCKET_RECONNECTING_TYPE = 0x76AD7994F479A493ULL;

// The name of the type of `HaylenNetSocketsWebSocketReconnecting` in the type registry, by which plugins hear the event and scripts hear it with a lowercase first letter.
static const char HAYLEN_NET_SOCKETS_WEB_SOCKET_RECONNECTING_NAME[] = "WebSocketReconnecting";

// The qualified name by which plugins provide and require the service whose table is `HaylenNetSocketsTable`.
static const char HAYLEN_NET_SOCKETS_SERVICE[] = "haylen.net.Sockets";

// The sockets of one engine, which the plugin keeps alive until they close and closes when the app stops.
typedef struct HaylenNetSocketsTable {
    // Counts the WebSockets and the TCP sockets that have not closed yet.
    uint64_t (*getOpenSocketCount)(void* self);
} HaylenNetSocketsTable;

#ifdef __cplusplus
}
#endif
