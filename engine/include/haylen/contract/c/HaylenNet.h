// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `76963798704c3ca9530b4a950c02545c9c3cad5f04b7b66543109e5147324066`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContractVersion.h"

#ifdef __cplusplus
extern "C" {
#endif

// The network of the app, which the built-in plugin `haylen.net` provides: the WebSockets and the TCP sockets that it opens on the event loop of the engine, whose events it delivers at the start of every frame and whose connections it reports on the event bus, and the peers of the sessions of players, which every transport implements.

// The place of a peer in its session.
enum HaylenNetPeerRole { HAYLEN_NET_PEER_ROLE_SERVER = 0, HAYLEN_NET_PEER_ROLE_CLIENT = 1, HAYLEN_NET_PEER_ROLE_MEMBER = 2 };

// How a channel delivers its messages.
enum HaylenNetPeerChannel { HAYLEN_NET_PEER_CHANNEL_RELIABLE_ORDERED = 0, HAYLEN_NET_PEER_CHANNEL_RELIABLE_UNORDERED = 1, HAYLEN_NET_PEER_CHANNEL_UNRELIABLE = 2 };

// What happened in the session.
enum HaylenNetPeerEventKind { HAYLEN_NET_PEER_EVENT_KIND_JOINED = 0, HAYLEN_NET_PEER_EVENT_KIND_LEFT = 1, HAYLEN_NET_PEER_EVENT_KIND_RECEIVED = 2 };

// What happened in the session, with what it carries.
typedef struct HaylenNetPeerEvent {
    HaylenStruct header;
    uint32_t kind;
    uint32_t player;
    uint32_t channel;
    HaylenBytes data;
} HaylenNetPeerEvent;

// The id of the type of `HaylenNetPeerEvent`, the hash of `haylen.net.Peer.Event`.
static const uint64_t HAYLEN_NET_PEER_EVENT_TYPE = 0x20227961DCE7B4EBULL;

// How the connection to a player performs.
typedef struct HaylenNetPeerStats {
    HaylenStruct header;
    double roundTrip;
    float loss;
    uint64_t sentBytes;
    uint64_t receivedBytes;
} HaylenNetPeerStats;

// The id of the type of `HaylenNetPeerStats`, the hash of `haylen.net.Peer.Stats`.
static const uint64_t HAYLEN_NET_PEER_STATS_TYPE = 0xF1574A5DFF6AE4A0ULL;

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

// The connection of one player to a session of players, which matchmaking and the network models use without knowing what carries the bytes: a server with its clients, or members that all reach each other. Every transport of the engine and of plugins implements it on the frame thread. The one who holds the peer lets it go once with `release`, which leaves the session, and no call reaches it after that.
typedef struct HaylenNetPeerTable {
    // Answers the ID of the player of this peer, which is above 0 and unique in its session.
    uint32_t (*getLocalPlayer)(void* self);
    // Answers the place of this peer in its session.
    uint32_t (*getRole)(void* self);
    // Answers the largest message that one send carries on a channel.
    uint64_t (*getMaxMessageSize)(void* self, uint32_t channel);
    // Sends a message to a player that the peer reaches. It fails for a player that the peer does not reach and for a message larger than the largest one of its channel.
    HaylenResult (*send)(void* self, uint32_t player, uint32_t channel, HaylenBytes data, HaylenError* error);
    // Writes every event that arrived since the last call, in the order they arrived.
    void (*receive)(void* self, HaylenSink events);
    // Answers how the connection to a player that the peer reaches performs.
    HaylenResult (*getStats)(void* self, uint32_t player, HaylenNetPeerStats* result, HaylenError* error);
    // Ends the connection to a player that the peer reaches, which then leaves: a server drops a client, and a client leaves its session by naming the server.
    HaylenResult (*disconnect)(void* self, uint32_t player, HaylenError* error);
    // Leaves the session without reporting anything more and lets the object go.
    void (*release)(void* self);
} HaylenNetPeerTable;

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
