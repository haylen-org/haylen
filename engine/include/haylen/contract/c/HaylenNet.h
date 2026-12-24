// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `15f86424be8b8807777d7d6ef88de41ec94f0c1dd361af646fcff89c7df9b269`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContractVersion.h"

#ifdef __cplusplus
extern "C" {
#endif

// The network of the app, which the built-in plugin `haylen.net` provides: the WebSockets and the TCP sockets that it opens on the event loop of the engine, whose events it delivers at the start of every frame and whose connections it reports on the event bus, the peers of the sessions of players, which every transport implements, and the transports, matchmakers and authenticators that plugins add by name.

// Why a call, a connection or a session of the network failed. The errors of the calls of a peer carry the same names as their code.
enum HaylenNetFailureCode { HAYLEN_NET_FAILURE_CODE_FAILED = 0, HAYLEN_NET_FAILURE_CODE_TIMEOUT = 1, HAYLEN_NET_FAILURE_CODE_NOT_OPEN = 2, HAYLEN_NET_FAILURE_CODE_TOO_LARGE = 3, HAYLEN_NET_FAILURE_CODE_BUSY = 4, HAYLEN_NET_FAILURE_CODE_BAD_DATA = 5, HAYLEN_NET_FAILURE_CODE_SERVER_FULL = 6, HAYLEN_NET_FAILURE_CODE_VERSION_MISMATCH = 7, HAYLEN_NET_FAILURE_CODE_SESSION_EXPIRED = 8, HAYLEN_NET_FAILURE_CODE_SERVER_MISMATCH = 9, HAYLEN_NET_FAILURE_CODE_TOKEN_REQUIRED = 10, HAYLEN_NET_FAILURE_CODE_TOKEN_INVALID = 11, HAYLEN_NET_FAILURE_CODE_TOKEN_EXPIRED = 12, HAYLEN_NET_FAILURE_CODE_TOKEN_USED = 13 };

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
    HaylenString address;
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
    bool relayed;
} HaylenNetPeerStats;

// The id of the type of `HaylenNetPeerStats`, the hash of `haylen.net.Peer.Stats`.
static const uint64_t HAYLEN_NET_PEER_STATS_TYPE = 0xF1574A5DFF6AE4A0ULL;

// What the session tells besides the events of its peer.
enum HaylenNetSessionEventKind { HAYLEN_NET_SESSION_EVENT_KIND_SIGNAL = 0, HAYLEN_NET_SESSION_EVENT_KIND_FAILED = 1, HAYLEN_NET_SESSION_EVENT_KIND_CLOSED = 2, HAYLEN_NET_SESSION_EVENT_KIND_FALLBACK = 3 };

// What happened to the session, which stays valid while the sink runs.
typedef struct HaylenNetSessionEvent {
    HaylenStruct header;
    uint32_t kind;
    uint32_t player;
    uint32_t code;
    HaylenString text;
} HaylenNetSessionEvent;

// The id of the type of `HaylenNetSessionEvent`, the hash of `haylen.net.Session.Event`.
static const uint64_t HAYLEN_NET_SESSION_EVENT_TYPE = 0x21D66176C28A8275ULL;

// What happened to the lobby.
enum HaylenNetLobbyEventKind { HAYLEN_NET_LOBBY_EVENT_KIND_ENTERED = 0, HAYLEN_NET_LOBBY_EVENT_KIND_FAILED = 1, HAYLEN_NET_LOBBY_EVENT_KIND_JOINED = 2, HAYLEN_NET_LOBBY_EVENT_KIND_LEFT = 3, HAYLEN_NET_LOBBY_EVENT_KIND_DATA_CHANGED = 4, HAYLEN_NET_LOBBY_EVENT_KIND_OWNER_CHANGED = 5, HAYLEN_NET_LOBBY_EVENT_KIND_CLOSED = 6 };

// What happened to the lobby, with what it carries, which stays valid while the callback runs.
typedef struct HaylenNetLobbyEvent {
    HaylenStruct header;
    uint32_t kind;
    HaylenString lobby;
    HaylenString code;
    HaylenString member;
    HaylenString name;
    uint32_t maxMembers;
    HaylenVariant data;
    HaylenString message;
} HaylenNetLobbyEvent;

// The id of the type of `HaylenNetLobbyEvent`, the hash of `haylen.net.Lobby.Event`.
static const uint64_t HAYLEN_NET_LOBBY_EVENT_TYPE = 0x0FB8A3EB091AF069ULL;

// Who finds a lobby.
enum HaylenNetMatchmakerVisibility { HAYLEN_NET_MATCHMAKER_VISIBILITY_PUBLIC = 0, HAYLEN_NET_MATCHMAKER_VISIBILITY_FRIENDS = 1, HAYLEN_NET_MATCHMAKER_VISIBILITY_PRIVATE = 2 };

// The lobby that a player hosts.
typedef struct HaylenNetMatchmakerLobbyOptions {
    HaylenStruct header;
    uint32_t maxMembers;
    uint32_t visibility;
    HaylenVariant data;
} HaylenNetMatchmakerLobbyOptions;

// The id of the type of `HaylenNetMatchmakerLobbyOptions`, the hash of `haylen.net.Matchmaker.LobbyOptions`.
static const uint64_t HAYLEN_NET_MATCHMAKER_LOBBY_OPTIONS_TYPE = 0xE8AFAB823776F20EULL;

// A lobby that a search found.
typedef struct HaylenNetMatchmakerLobbyInfo {
    HaylenStruct header;
    HaylenString lobby;
    uint32_t members;
    uint32_t maxMembers;
    HaylenVariant data;
} HaylenNetMatchmakerLobbyInfo;

// The id of the type of `HaylenNetMatchmakerLobbyInfo`, the hash of `haylen.net.Matchmaker.LobbyInfo`.
static const uint64_t HAYLEN_NET_MATCHMAKER_LOBBY_INFO_TYPE = 0xA3BC74D12C25E4CCULL;

// The answer of a search for lobbies, which stays valid while the callback runs.
typedef struct HaylenNetMatchmakerFound {
    HaylenStruct header;
    const HaylenNetMatchmakerLobbyInfo* lobbies;
    size_t lobbiesCount;
    HaylenString message;
} HaylenNetMatchmakerFound;

// The id of the type of `HaylenNetMatchmakerFound`, the hash of `haylen.net.Matchmaker.Found`.
static const uint64_t HAYLEN_NET_MATCHMAKER_FOUND_TYPE = 0xE237CE9EFD2D74ACULL;

// How a sign-in ended.
enum HaylenNetAuthenticatorOutcome { HAYLEN_NET_AUTHENTICATOR_OUTCOME_SIGNED_IN = 0, HAYLEN_NET_AUTHENTICATOR_OUTCOME_CANCELLED = 1, HAYLEN_NET_AUTHENTICATOR_OUTCOME_FAILED = 2 };

// How a sign-in ended, with the account, which stays valid while the callback runs.
typedef struct HaylenNetAuthenticatorSignIn {
    HaylenStruct header;
    uint32_t outcome;
    HaylenString account;
    HaylenString name;
    HaylenBytes ticket;
    HaylenString message;
} HaylenNetAuthenticatorSignIn;

// The id of the type of `HaylenNetAuthenticatorSignIn`, the hash of `haylen.net.Authenticator.SignIn`.
static const uint64_t HAYLEN_NET_AUTHENTICATOR_SIGN_IN_TYPE = 0x7FE7EF4F09905C48ULL;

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

// A session over UDP of native apps and dedicated servers.
typedef struct HaylenNetSessionsUdpOptions {
    HaylenStruct header;
    uint32_t role;
    HaylenString host;
    uint32_t port;
    uint64_t maxMessageSize;
    uint32_t maxClients;
    double timeout;
    double resumeWindow;
    HaylenBytes secretKey;
    HaylenBytes serverKey;
    HaylenBytes tokenKey;
    HaylenString serverName;
    HaylenBytes token;
    double maxHandshakesPerSecond;
    double maxPacketsPerSecond;
    bool ignoresStun;
} HaylenNetSessionsUdpOptions;

// The id of the type of `HaylenNetSessionsUdpOptions`, the hash of `haylen.net.Sessions.UdpOptions`.
static const uint64_t HAYLEN_NET_SESSIONS_UDP_OPTIONS_TYPE = 0x2C0F0F7423DC5D69ULL;

// A session over WebSockets, whose clients run on every platform.
typedef struct HaylenNetSessionsWebSocketOptions {
    HaylenStruct header;
    uint32_t role;
    HaylenString url;
    float connectTimeout;
    HaylenString host;
    uint32_t port;
    uint64_t maxMessageSize;
    HaylenString certificateFile;
    HaylenString keyFile;
} HaylenNetSessionsWebSocketOptions;

// The id of the type of `HaylenNetSessionsWebSocketOptions`, the hash of `haylen.net.Sessions.WebSocketOptions`.
static const uint64_t HAYLEN_NET_SESSIONS_WEB_SOCKET_OPTIONS_TYPE = 0x6B7E4EB4D8E3F51DULL;

// A STUN or TURN server, which finds the way between the networks of two players or carries their bytes where no direct way exists.
typedef struct HaylenNetSessionsIceServer {
    HaylenStruct header;
    const HaylenString* urls;
    size_t urlsCount;
    HaylenString username;
    HaylenString credential;
} HaylenNetSessionsIceServer;

// The id of the type of `HaylenNetSessionsIceServer`, the hash of `haylen.net.Sessions.IceServer`.
static const uint64_t HAYLEN_NET_SESSIONS_ICE_SERVER_TYPE = 0x810FC7EF094461C6ULL;

// A session over the data channels of WebRTC, whose players reach each other directly, on a page of a browser too, once the caller carries their signals.
typedef struct HaylenNetSessionsWebRtcOptions {
    HaylenStruct header;
    uint32_t role;
    uint32_t player;
    const HaylenNetSessionsIceServer* iceServers;
    size_t iceServersCount;
    bool localAddresses;
} HaylenNetSessionsWebRtcOptions;

// The id of the type of `HaylenNetSessionsWebRtcOptions`, the hash of `haylen.net.Sessions.WebRtcOptions`.
static const uint64_t HAYLEN_NET_SESSIONS_WEB_RTC_OPTIONS_TYPE = 0x23D963888748903FULL;

// A session over UDP whose players reach each other directly once the caller carries their signals, on every platform but a page of a browser.
typedef struct HaylenNetSessionsDirectOptions {
    HaylenStruct header;
    uint32_t role;
    uint32_t player;
    const HaylenString* stunServers;
    size_t stunServersCount;
    bool localAddresses;
    uint64_t maxMessageSize;
    double timeout;
    double maxPacketsPerSecond;
} HaylenNetSessionsDirectOptions;

// The id of the type of `HaylenNetSessionsDirectOptions`, the hash of `haylen.net.Sessions.DirectOptions`.
static const uint64_t HAYLEN_NET_SESSIONS_DIRECT_OPTIONS_TYPE = 0xEC2AC7F59E3BDC4FULL;

// A session over WebTransport, whose clients also run on a page of a browser with messages that may be lost.
typedef struct HaylenNetSessionsWebTransportOptions {
    HaylenStruct header;
    uint32_t role;
    HaylenString url;
    uint32_t player;
    uint32_t serverPlayer;
    const HaylenString* serverCertificateHashes;
    size_t serverCertificateHashesCount;
    HaylenString fallbackUrl;
    HaylenString host;
    uint32_t port;
    uint64_t maxMessageSize;
    uint32_t maxConnections;
    HaylenString certificateFile;
    HaylenString keyFile;
    bool developmentCertificate;
    float keepAlive;
} HaylenNetSessionsWebTransportOptions;

// The id of the type of `HaylenNetSessionsWebTransportOptions`, the hash of `haylen.net.Sessions.WebTransportOptions`.
static const uint64_t HAYLEN_NET_SESSIONS_WEB_TRANSPORT_OPTIONS_TYPE = 0xDD5B1AB9AFF43121ULL;

// Why a request ended without its whole response.
enum HaylenNetHttpFailure { HAYLEN_NET_HTTP_FAILURE_NONE = 0, HAYLEN_NET_HTTP_FAILURE_INVALID = 1, HAYLEN_NET_HTTP_FAILURE_UNAVAILABLE = 2, HAYLEN_NET_HTTP_FAILURE_OFFLINE = 3, HAYLEN_NET_HTTP_FAILURE_INTERRUPTED = 4, HAYLEN_NET_HTTP_FAILURE_TLS = 5, HAYLEN_NET_HTTP_FAILURE_TIMEOUT = 6, HAYLEN_NET_HTTP_FAILURE_CANCELLED = 7, HAYLEN_NET_HTTP_FAILURE_TOO_LARGE = 8, HAYLEN_NET_HTTP_FAILURE_REDIRECT = 9, HAYLEN_NET_HTTP_FAILURE_CALLBACK = 10 };

// A request to send.
typedef struct HaylenNetHttpRequest {
    HaylenStruct header;
    HaylenString method;
    HaylenString url;
    HaylenVariant headers;
    HaylenBytes body;
    float timeout;
    uint64_t maxResponseBytes;
    bool confidential;
} HaylenNetHttpRequest;

// The id of the type of `HaylenNetHttpRequest`, the hash of `haylen.net.Http.Request`.
static const uint64_t HAYLEN_NET_HTTP_REQUEST_TYPE = 0x2C97E2708CCE5AEAULL;

// The response of a server or of an interceptor.
typedef struct HaylenNetHttpResponse {
    HaylenStruct header;
    int32_t status;
    HaylenString url;
    HaylenVariant headers;
    HaylenBytes body;
} HaylenNetHttpResponse;

// The id of the type of `HaylenNetHttpResponse`, the hash of `haylen.net.Http.Response`.
static const uint64_t HAYLEN_NET_HTTP_RESPONSE_TYPE = 0xDE0D7580E4D380A6ULL;

// How a request ended, which stays valid while the callback runs.
typedef struct HaylenNetHttpAnswer {
    HaylenStruct header;
    uint32_t failure;
    HaylenString message;
    HaylenNetHttpResponse response;
} HaylenNetHttpAnswer;

// The id of the type of `HaylenNetHttpAnswer`, the hash of `haylen.net.Http.Answer`.
static const uint64_t HAYLEN_NET_HTTP_ANSWER_TYPE = 0x423B3779DDE9AEF7ULL;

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

// A session of players that `Sessions` opened. It carries nothing until `addPeer` made its peer, which sends and receives the messages, while the session tells what a peer does not: the port, the signals, the failures and the data of the connect tokens. The one who opened it lets it go once with `release`.
typedef struct HaylenNetSessionTable {
    // Opens the session and answers its peer, which reports the players it reaches through `receive`. A server listens and a client connects from here on, and both end as the peer is released, so a later call opens the session again. It fails with `invalid` for a player that the session cannot have, with `unsupported` where the platform accepts no connections, such as the page of a browser, and with `failed` where a server cannot listen and while the session holds a peer.
    HaylenResult (*addPeer)(void* self, HaylenObject* result, HaylenError* error);
    // Answers the port of a server that listens, which the system picked for the port 0. A UDP session binds in the background, so its port is 0 until it did.
    uint32_t (*getPort)(void* self);
    // Answers the SHA-256 hash in hexadecimal of the certificate that a WebTransport server shows, which a client of a server for development trusts.
    HaylenString (*getCertificateHash)(void* self);
    // Answers the data of the connect token that a client of a UDP server joined with.
    HaylenResult (*getTokenData)(void* self, uint32_t player, HaylenBytes* result, HaylenError* error);
    // Starts the connection to a player, whose signals then reach `receive`. It fails with `unsupported` for a session whose players meet at a server and with `invalid` for a player that it cannot connect to, such as one that it connects to already.
    HaylenResult (*connect)(void* self, uint32_t player, HaylenError* error);
    // Hands the session a signal that the session of another player sent. The first signal of a player that the session does not connect to yet starts a connection that answers it.
    HaylenResult (*signal)(void* self, uint32_t player, HaylenString text, HaylenError* error);
    // Writes every event of the session since the last call, in the order they happened.
    void (*receive)(void* self, HaylenSink events);
    // Lets the session go. A peer that the caller still holds goes on until its own `release`.
    void (*release)(void* self);
} HaylenNetSessionTable;

// A way to open the peers of sessions of players that a plugin adds to `Transports` under a name, such as the network of a store or the relay of a cloud service, so the code of a game opens its peer by the name of a transport and runs on whichever one the app picks.
typedef struct HaylenNetTransportTable {
    // Opens a peer with a role and the options of the transport and answers it at once. The peer then reports the players it reaches through `receive`, such as a client that hears its server join once it connected, or leave when it could not. It fails with `unsupported` for a role that the transport does not serve and with `invalid` for options that it does not take.
    HaylenResult (*open)(void* self, uint32_t role, HaylenVariant options, HaylenObject* result, HaylenError* error);
} HaylenNetTransportTable;

// The place of one player in a lobby of a matchmaker, where players meet before a match, which reports what happens to the lobby through the callback that `hostLobby` or `joinLobby` of its matchmaker took, on the frame thread. Once it entered, a lobby reports `ownerChanged` with its owner and `joined` with every member, its own player among them, before anything else. The one who opened it lets it go once with `release`, which leaves the lobby without reporting anything more, and no call reaches it after that.
typedef struct HaylenNetLobbyTable {
    // Replaces the data of the lobby, a map of texts, numbers and booleans that searches filter by, which only its owner changes. Every member hears `dataChanged` once the matchmaker took it.
    HaylenResult (*setData)(void* self, HaylenVariant data, HaylenError* error);
    // Leaves the lobby without reporting anything more and lets the object go.
    void (*release)(void* self);
} HaylenNetLobbyTable;

// A service where players meet before a match, which a plugin adds to `Matchmakers` under a name, such as the lobbies of a store or of a cloud service. A player hosts a lobby, finds lobbies or joins one by its ID or its invite code, and the members of a lobby then reach each other through a transport.
typedef struct HaylenNetMatchmakerTable {
    // Opens a new lobby that the player owns and answers its place at once, which reports `entered` once the matchmaker made the lobby, or `failed`.
    HaylenResult (*hostLobby)(void* self, HaylenCallback events, const HaylenNetMatchmakerLobbyOptions* options, HaylenObject* result, HaylenError* error);
    // Joins a lobby by its ID or its invite code and answers the place of the player at once, which reports `entered` once the player joined, or `failed`, such as for a lobby that is full or gone.
    HaylenResult (*joinLobby)(void* self, HaylenString lobby, HaylenCallback events, HaylenObject* result, HaylenError* error);
    // Searches the lobbies that the player may join and calls the callback once on the frame thread with what it found.
    HaylenResult (*findLobbies)(void* self, HaylenVariant filter, HaylenCallback done, HaylenError* error);
} HaylenNetMatchmakerTable;

// A way to sign the player in that a plugin adds to `Authenticators` under a name, such as the account of a store or of a cloud service. The ticket of a sign-in proves the account to the backend of the game, which then lets the player in, such as with a connect token for its servers.
typedef struct HaylenNetAuthenticatorTable {
    // Signs the player in, which may show the screens of the service, and calls the callback once on the frame thread with how it ended.
    HaylenResult (*signIn)(void* self, HaylenVariant options, HaylenCallback done, HaylenError* error);
    // Signs the player out.
    HaylenResult (*signOut)(void* self, HaylenError* error);
} HaylenNetAuthenticatorTable;

// A step that every HTTP request of the engine passes through, which a plugin adds to `HttpInterceptors`, such as one that signs requests in, answers them from a cache or writes them to a log. It prepares each request before it leaves, in the order the interceptors were added, and hears how each one ended. It runs on the frame thread, so a request made on another thread leaves once the next poll of the event loop prepared it.
typedef struct HaylenNetHttpInterceptorTable {
    // Reads a request before it leaves and changes it through `setHeader`, `removeHeader` and `setUrl` of `haylen.net.Http`, or answers it with `answer`, while the call runs. A request that an interceptor answered reaches no server and no later interceptor.
    HaylenResult (*prepare)(void* self, uint64_t request, const HaylenNetHttpRequest* info, HaylenError* error);
    // Hears how a request ended, whether a server or an interceptor answered it. A request whose body its caller streams hands over its status and headers with an empty body.
    HaylenResult (*complete)(void* self, const HaylenNetHttpRequest* info, const HaylenNetHttpAnswer* answer, HaylenError* error);
} HaylenNetHttpInterceptorTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenNetSocketsTable`.
static const char HAYLEN_NET_SOCKETS_SERVICE[] = "haylen.net.Sockets";

// The sockets of one engine, which the plugin keeps alive until they close and closes when the app stops.
typedef struct HaylenNetSocketsTable {
    // Counts the WebSockets and the TCP sockets that have not closed yet.
    uint64_t (*getOpenSocketCount)(void* self);
} HaylenNetSocketsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenNetTransportsTable`.
static const char HAYLEN_NET_TRANSPORTS_SERVICE[] = "haylen.net.Transports";

// The transports that plugins add by name, which open the peers of sessions of players next to the sessions of the engine.
typedef struct HaylenNetTransportsTable {
    // Adds a transport under a name and an owner, whose end removes it. As the transport leaves, every peer that it opened gets its `release` and no call after it.
    HaylenResult (*add)(void* self, HaylenString name, HaylenObject transport, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a transport, so `find` no longer answers it, while what it opened before stays with whoever holds it.
    HaylenResult (*remove)(void* self, HaylenHandle transport, HaylenError* error);
    // Finds the transport of a name.
    HaylenResult (*find)(void* self, HaylenString name, HaylenObject* result, HaylenError* error);
} HaylenNetTransportsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenNetSessionsTable`.
static const char HAYLEN_NET_SESSIONS_SERVICE[] = "haylen.net.Sessions";

// The sessions of players of the engine, which plugins open as a server, a client or a member. The network plugin reads and writes them in every frame, and the tools of the network measure their peers as those of the app. A field of the options that is 0 or empty takes the value that its documentation names, and each function fails with `invalid` for options out of their ranges and with `unsupported` where the platform lacks what the session needs.
typedef struct HaylenNetSessionsTable {
    // Makes a session over UDP. It fails with `unsupported` on a page of a browser, which opens no UDP socket.
    HaylenResult (*openUdp)(void* self, const HaylenNetSessionsUdpOptions* options, HaylenObject* result, HaylenError* error);
    // Makes a session over WebSockets. The `addPeer` of a server fails with `unsupported` on a page of a browser.
    HaylenResult (*openWebSocket)(void* self, const HaylenNetSessionsWebSocketOptions* options, HaylenObject* result, HaylenError* error);
    // Makes a session over WebRTC. It fails with `unsupported` where neither the platform nor a plugin of the app connects over WebRTC.
    HaylenResult (*openWebRtc)(void* self, const HaylenNetSessionsWebRtcOptions* options, HaylenObject* result, HaylenError* error);
    // Makes a session of direct connections over UDP. It fails with `unsupported` on a page of a browser.
    HaylenResult (*openDirect)(void* self, const HaylenNetSessionsDirectOptions* options, HaylenObject* result, HaylenError* error);
    // Makes a session over WebTransport. A client fails with `unsupported` on a platform without a WebTransport client where the options name no fallback address, and so does the `addPeer` of a server on a page of a browser.
    HaylenResult (*openWebTransport)(void* self, const HaylenNetSessionsWebTransportOptions* options, HaylenObject* result, HaylenError* error);
} HaylenNetSessionsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenNetPeersTable`.
static const char HAYLEN_NET_PEERS_SERVICE[] = "haylen.net.Peers";

// The peers that the app and its plugins share by name, so one of them opens the session and another one plays over it, such as a plugin that rolls a match back over the peer of the app, or an app over the peer of the network of a store. Whoever shares a peer keeps it. A message is read once, so one side alone calls `receive`, the one that the documentation of the plugin names.
typedef struct HaylenNetPeersTable {
    // Shares a peer under a name and an owner, whose end removes it.
    HaylenResult (*add)(void* self, HaylenString name, HaylenObject peer, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Ends the sharing of a peer, which its holder does before it releases the peer.
    HaylenResult (*remove)(void* self, HaylenHandle peer, HaylenError* error);
    // Finds the shared peer of a name. The peer may leave at any time between two frames, so find it again in each frame that uses it.
    HaylenResult (*find)(void* self, HaylenString name, HaylenObject* result, HaylenError* error);
} HaylenNetPeersTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenNetMatchmakersTable`.
static const char HAYLEN_NET_MATCHMAKERS_SERVICE[] = "haylen.net.Matchmakers";

// The matchmakers that plugins add by name, where players meet before a match.
typedef struct HaylenNetMatchmakersTable {
    // Adds a matchmaker under a name and an owner, whose end removes it.
    HaylenResult (*add)(void* self, HaylenString name, HaylenObject matchmaker, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a matchmaker, so `find` no longer answers it, while what it opened before stays with whoever holds it.
    HaylenResult (*remove)(void* self, HaylenHandle matchmaker, HaylenError* error);
    // Finds the matchmaker of a name.
    HaylenResult (*find)(void* self, HaylenString name, HaylenObject* result, HaylenError* error);
} HaylenNetMatchmakersTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenNetAuthenticatorsTable`.
static const char HAYLEN_NET_AUTHENTICATORS_SERVICE[] = "haylen.net.Authenticators";

// The authenticators that plugins add by name, which sign the player in.
typedef struct HaylenNetAuthenticatorsTable {
    // Adds an authenticator under a name and an owner, whose end removes it.
    HaylenResult (*add)(void* self, HaylenString name, HaylenObject authenticator, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes an authenticator, so `find` no longer answers it, while what it opened before stays with whoever holds it.
    HaylenResult (*remove)(void* self, HaylenHandle authenticator, HaylenError* error);
    // Finds the authenticator of a name.
    HaylenResult (*find)(void* self, HaylenString name, HaylenObject* result, HaylenError* error);
} HaylenNetAuthenticatorsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenNetHttpTable`.
static const char HAYLEN_NET_HTTP_SERVICE[] = "haylen.net.Http";

// The HTTP client of the engine, which sends requests on the event loop through the HTTP stack of each platform and passes each one that is not confidential through the interceptors of `HttpInterceptors`, as the files of the network and every request of plugins do.
typedef struct HaylenNetHttpTable {
    // Sends a request and answers once on the frame thread with its whole response, which the client holds in memory up to the most bytes of the request.
    HaylenResult (*send)(void* self, const HaylenNetHttpRequest* info, HaylenCallback done, uint64_t* result, HaylenError* error);
    // Cancels a request, which then answers with `cancelled`, while a request that already ended stays as it ended.
    void (*cancel)(void* self, uint64_t request);
    // Sets a header of the request that an interceptor prepares, in place of every header of the same name in any case.
    HaylenResult (*setHeader)(void* self, uint64_t request, HaylenString name, HaylenString value, HaylenError* error);
    // Removes every header of a name in any case from the request that an interceptor prepares.
    HaylenResult (*removeHeader)(void* self, uint64_t request, HaylenString name, HaylenError* error);
    // Sends the request that an interceptor prepares to another address.
    HaylenResult (*setUrl)(void* self, uint64_t request, HaylenString url, HaylenError* error);
    // Answers the request that an interceptor prepares with a response of its own, such as one from a cache, so the request reaches no server.
    HaylenResult (*answer)(void* self, uint64_t request, const HaylenNetHttpResponse* response, HaylenError* error);
} HaylenNetHttpTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenNetHttpInterceptorsTable`.
static const char HAYLEN_NET_HTTP_INTERCEPTORS_SERVICE[] = "haylen.net.HttpInterceptors";

// The interceptors that plugins add to every HTTP request of the engine that is not confidential, in the order they were added.
typedef struct HaylenNetHttpInterceptorsTable {
    // Adds an interceptor under a name and an owner, whose end removes it. Requests that already left keep the interceptors they passed.
    HaylenResult (*add)(void* self, HaylenString name, HaylenObject interceptor, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes an interceptor, which prepares no request after.
    HaylenResult (*remove)(void* self, HaylenHandle interceptor, HaylenError* error);
    // Finds the interceptor of a name.
    HaylenResult (*find)(void* self, HaylenString name, HaylenObject* result, HaylenError* error);
} HaylenNetHttpInterceptorsTable;

#ifdef __cplusplus
}
#endif
