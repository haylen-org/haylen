// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `d1224720147de2bdec65112b01f7fc078d3ee17ec42a47e4cac42cb2dceb0dc3`.
#pragma once

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The network of the app, which the built-in plugin `haylen.net` provides: the WebSockets, the TCP connections and the UDP sockets that it opens on the event loop of the engine, whose events it delivers at the start of every frame and whose connections it reports on the event bus, the peers of the sessions of players, which every transport implements, and the transports, matchmakers and authenticators that plugins add by name.

// Why a call, a connection or a session of the network failed. The errors of the calls of a peer carry the same names as their code.
enum HaylenNetFailureCode { HAYLEN_NET_FAILURE_CODE_FAILED = 0, HAYLEN_NET_FAILURE_CODE_TIMEOUT = 1, HAYLEN_NET_FAILURE_CODE_NOT_OPEN = 2, HAYLEN_NET_FAILURE_CODE_TOO_LARGE = 3, HAYLEN_NET_FAILURE_CODE_BUSY = 4, HAYLEN_NET_FAILURE_CODE_BAD_DATA = 5, HAYLEN_NET_FAILURE_CODE_SERVER_FULL = 6, HAYLEN_NET_FAILURE_CODE_VERSION_MISMATCH = 7, HAYLEN_NET_FAILURE_CODE_SESSION_EXPIRED = 8, HAYLEN_NET_FAILURE_CODE_SERVER_MISMATCH = 9, HAYLEN_NET_FAILURE_CODE_TOKEN_REQUIRED = 10, HAYLEN_NET_FAILURE_CODE_TOKEN_INVALID = 11, HAYLEN_NET_FAILURE_CODE_TOKEN_EXPIRED = 12, HAYLEN_NET_FAILURE_CODE_TOKEN_USED = 13, HAYLEN_NET_FAILURE_CODE_NOT_FOUND = 14, HAYLEN_NET_FAILURE_CODE_LOBBY_FULL = 15, HAYLEN_NET_FAILURE_CODE_LOBBY_LOCKED = 16, HAYLEN_NET_FAILURE_CODE_REMOVED = 17, HAYLEN_NET_FAILURE_CODE_CANCELLED = 18, HAYLEN_NET_FAILURE_CODE_REFUSED = 19, HAYLEN_NET_FAILURE_CODE_OFFLINE = 20, HAYLEN_NET_FAILURE_CODE_UNSUPPORTED = 21 };

// A secret key with its public key.
typedef struct HaylenNetKeyPair {
    HaylenStruct header;
    HaylenBytes secretKey;
    HaylenBytes publicKey;
} HaylenNetKeyPair;

// The id of the type of `HaylenNetKeyPair`, the hash of `haylen.net.KeyPair`.
static const uint64_t HAYLEN_NET_KEY_PAIR_TYPE = 0xF8ACC12AA01522DCULL;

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
    bool mayReturn;
    bool returned;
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
enum HaylenNetSessionEventKind { HAYLEN_NET_SESSION_EVENT_KIND_SIGNAL = 0, HAYLEN_NET_SESSION_EVENT_KIND_FAILED = 1, HAYLEN_NET_SESSION_EVENT_KIND_CLOSED = 2, HAYLEN_NET_SESSION_EVENT_KIND_RECONNECTING = 3, HAYLEN_NET_SESSION_EVENT_KIND_FALLBACK = 4 };

// What happened to the session, which stays valid while the sink runs.
typedef struct HaylenNetSessionEvent {
    HaylenStruct header;
    uint32_t kind;
    uint32_t player;
    uint32_t code;
    HaylenString message;
    HaylenString text;
} HaylenNetSessionEvent;

// The id of the type of `HaylenNetSessionEvent`, the hash of `haylen.net.Session.Event`.
static const uint64_t HAYLEN_NET_SESSION_EVENT_TYPE = 0x21D66176C28A8275ULL;

// Where the WebSocket is.
enum HaylenNetWebSocketState { HAYLEN_NET_WEB_SOCKET_STATE_CONNECTING = 0, HAYLEN_NET_WEB_SOCKET_STATE_OPEN = 1, HAYLEN_NET_WEB_SOCKET_STATE_CLOSING = 2, HAYLEN_NET_WEB_SOCKET_STATE_CLOSED = 3, HAYLEN_NET_WEB_SOCKET_STATE_RECONNECTING = 4 };

// The kind of a message.
enum HaylenNetWebSocketMessageKind { HAYLEN_NET_WEB_SOCKET_MESSAGE_KIND_TEXT = 0, HAYLEN_NET_WEB_SOCKET_MESSAGE_KIND_BINARY = 1 };

// What happened to the WebSocket.
enum HaylenNetWebSocketEventKind { HAYLEN_NET_WEB_SOCKET_EVENT_KIND_OPENED = 0, HAYLEN_NET_WEB_SOCKET_EVENT_KIND_RECEIVED = 1, HAYLEN_NET_WEB_SOCKET_EVENT_KIND_FAILED = 2, HAYLEN_NET_WEB_SOCKET_EVENT_KIND_PONGED = 3, HAYLEN_NET_WEB_SOCKET_EVENT_KIND_DISCONNECTED = 4, HAYLEN_NET_WEB_SOCKET_EVENT_KIND_RECONNECTING = 5, HAYLEN_NET_WEB_SOCKET_EVENT_KIND_CLOSED = 6 };

// What happened to the WebSocket, with what it carries, which stays valid while the callback runs.
typedef struct HaylenNetWebSocketEvent {
    HaylenStruct header;
    uint32_t kind;
    HaylenBytes data;
    uint32_t messageKind;
    uint32_t code;
    HaylenString message;
    int32_t closeCode;
    HaylenString protocol;
    int32_t attempt;
    float delay;
} HaylenNetWebSocketEvent;

// The id of the type of `HaylenNetWebSocketEvent`, the hash of `haylen.net.WebSocket.Event`.
static const uint64_t HAYLEN_NET_WEB_SOCKET_EVENT_TYPE = 0x1AD05EBBF74BC532ULL;

// Where the connection is.
enum HaylenNetSocketState { HAYLEN_NET_SOCKET_STATE_CONNECTING = 0, HAYLEN_NET_SOCKET_STATE_OPEN = 1, HAYLEN_NET_SOCKET_STATE_CLOSED = 2 };

// How the connection protects its bytes.
enum HaylenNetSocketSecurity { HAYLEN_NET_SOCKET_SECURITY_PLAIN = 0, HAYLEN_NET_SOCKET_SECURITY_TLS = 1, HAYLEN_NET_SOCKET_SECURITY_TLS_UNVERIFIED = 2 };

// What happened to the connection.
enum HaylenNetSocketEventKind { HAYLEN_NET_SOCKET_EVENT_KIND_OPENED = 0, HAYLEN_NET_SOCKET_EVENT_KIND_RECEIVED = 1, HAYLEN_NET_SOCKET_EVENT_KIND_ENDED = 2, HAYLEN_NET_SOCKET_EVENT_KIND_FAILED = 3, HAYLEN_NET_SOCKET_EVENT_KIND_CLOSED = 4 };

// What happened to the connection, with what it carries, which stays valid while the callback runs.
typedef struct HaylenNetSocketEvent {
    HaylenStruct header;
    uint32_t kind;
    HaylenBytes data;
    uint32_t code;
    HaylenString message;
} HaylenNetSocketEvent;

// The id of the type of `HaylenNetSocketEvent`, the hash of `haylen.net.Socket.Event`.
static const uint64_t HAYLEN_NET_SOCKET_EVENT_TYPE = 0x2AA998FAF6C95146ULL;

// Where the socket is.
enum HaylenNetUdpSocketState { HAYLEN_NET_UDP_SOCKET_STATE_BINDING = 0, HAYLEN_NET_UDP_SOCKET_STATE_OPEN = 1, HAYLEN_NET_UDP_SOCKET_STATE_CLOSED = 2 };

// What happened to the socket.
enum HaylenNetUdpSocketEventKind { HAYLEN_NET_UDP_SOCKET_EVENT_KIND_OPENED = 0, HAYLEN_NET_UDP_SOCKET_EVENT_KIND_RECEIVED = 1, HAYLEN_NET_UDP_SOCKET_EVENT_KIND_FAILED = 2, HAYLEN_NET_UDP_SOCKET_EVENT_KIND_CLOSED = 3 };

// What happened to the socket, with what it carries, which stays valid while the callback runs.
typedef struct HaylenNetUdpSocketEvent {
    HaylenStruct header;
    uint32_t kind;
    HaylenBytes data;
    HaylenString host;
    uint32_t port;
    uint32_t code;
    HaylenString message;
} HaylenNetUdpSocketEvent;

// The id of the type of `HaylenNetUdpSocketEvent`, the hash of `haylen.net.UdpSocket.Event`.
static const uint64_t HAYLEN_NET_UDP_SOCKET_EVENT_TYPE = 0x49E366D00342B327ULL;

// What happened to the lobby.
enum HaylenNetLobbyEventKind { HAYLEN_NET_LOBBY_EVENT_KIND_ENTERED = 0, HAYLEN_NET_LOBBY_EVENT_KIND_FAILED = 1, HAYLEN_NET_LOBBY_EVENT_KIND_JOINED = 2, HAYLEN_NET_LOBBY_EVENT_KIND_LEFT = 3, HAYLEN_NET_LOBBY_EVENT_KIND_DATA_CHANGED = 4, HAYLEN_NET_LOBBY_EVENT_KIND_OWNER_CHANGED = 5, HAYLEN_NET_LOBBY_EVENT_KIND_CLOSED = 6, HAYLEN_NET_LOBBY_EVENT_KIND_CONNECTION_CHANGED = 7, HAYLEN_NET_LOBBY_EVENT_KIND_MEMBER_DATA_CHANGED = 8, HAYLEN_NET_LOBBY_EVENT_KIND_LOCK_CHANGED = 9 };

// What happened to the lobby, with what it carries, which stays valid while the callback runs.
typedef struct HaylenNetLobbyEvent {
    HaylenStruct header;
    uint32_t kind;
    HaylenString lobby;
    HaylenString inviteCode;
    HaylenString member;
    HaylenString name;
    uint32_t maxMembers;
    HaylenVariant data;
    uint32_t code;
    HaylenString message;
    bool connected;
    HaylenVariant memberData;
    bool locked;
} HaylenNetLobbyEvent;

// The id of the type of `HaylenNetLobbyEvent`, the hash of `haylen.net.Lobby.Event`.
static const uint64_t HAYLEN_NET_LOBBY_EVENT_TYPE = 0x0FB8A3EB091AF069ULL;

// Where the connection is.
enum HaylenNetLobbyConnectionState { HAYLEN_NET_LOBBY_CONNECTION_STATE_CONNECTING = 0, HAYLEN_NET_LOBBY_CONNECTION_STATE_OPEN = 1, HAYLEN_NET_LOBBY_CONNECTION_STATE_CLOSED = 2, HAYLEN_NET_LOBBY_CONNECTION_STATE_RECONNECTING = 3 };

// Why a connection closed.
typedef struct HaylenNetLobbyConnectionFailure {
    HaylenStruct header;
    uint32_t code;
    HaylenString message;
} HaylenNetLobbyConnectionFailure;

// The id of the type of `HaylenNetLobbyConnectionFailure`, the hash of `haylen.net.LobbyConnection.Failure`.
static const uint64_t HAYLEN_NET_LOBBY_CONNECTION_FAILURE_TYPE = 0x2B6F0BC2EE38AE23ULL;

// How busy the server is.
typedef struct HaylenNetLobbyServerStats {
    HaylenStruct header;
    uint32_t players;
    uint32_t lobbies;
    uint32_t members;
    uint64_t relayedBytes;
} HaylenNetLobbyServerStats;

// The id of the type of `HaylenNetLobbyServerStats`, the hash of `haylen.net.LobbyServer.Stats`.
static const uint64_t HAYLEN_NET_LOBBY_SERVER_STATS_TYPE = 0x5FCDAAF324F7D1DDULL;

// Who finds a lobby.
enum HaylenNetMatchmakerVisibility { HAYLEN_NET_MATCHMAKER_VISIBILITY_PUBLIC = 0, HAYLEN_NET_MATCHMAKER_VISIBILITY_FRIENDS = 1, HAYLEN_NET_MATCHMAKER_VISIBILITY_PRIVATE = 2 };

// The lobby that a player hosts.
typedef struct HaylenNetMatchmakerLobbyOptions {
    HaylenStruct header;
    uint32_t maxMembers;
    uint32_t visibility;
    HaylenVariant data;
    HaylenVariant memberData;
    HaylenString appVersion;
} HaylenNetMatchmakerLobbyOptions;

// The id of the type of `HaylenNetMatchmakerLobbyOptions`, the hash of `haylen.net.Matchmaker.LobbyOptions`.
static const uint64_t HAYLEN_NET_MATCHMAKER_LOBBY_OPTIONS_TYPE = 0xE8AFAB823776F20EULL;

// How a player joins a lobby.
typedef struct HaylenNetMatchmakerJoinOptions {
    HaylenStruct header;
    HaylenVariant memberData;
    HaylenString appVersion;
} HaylenNetMatchmakerJoinOptions;

// The id of the type of `HaylenNetMatchmakerJoinOptions`, the hash of `haylen.net.Matchmaker.JoinOptions`.
static const uint64_t HAYLEN_NET_MATCHMAKER_JOIN_OPTIONS_TYPE = 0xB3903701ED75A796ULL;

// What a search looks for.
typedef struct HaylenNetMatchmakerSearchOptions {
    HaylenStruct header;
    HaylenVariant filter;
    HaylenString appVersion;
} HaylenNetMatchmakerSearchOptions;

// The id of the type of `HaylenNetMatchmakerSearchOptions`, the hash of `haylen.net.Matchmaker.SearchOptions`.
static const uint64_t HAYLEN_NET_MATCHMAKER_SEARCH_OPTIONS_TYPE = 0xDF477FDE5CEC123AULL;

// A lobby that a search found.
typedef struct HaylenNetMatchmakerLobbyInfo {
    HaylenStruct header;
    HaylenString id;
    uint32_t memberCount;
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
    HaylenString code;
    HaylenString message;
} HaylenNetMatchmakerFound;

// The id of the type of `HaylenNetMatchmakerFound`, the hash of `haylen.net.Matchmaker.Found`.
static const uint64_t HAYLEN_NET_MATCHMAKER_FOUND_TYPE = 0xE237CE9EFD2D74ACULL;

// How a sign-in ended, with the account, which stays valid while the callback runs.
typedef struct HaylenNetAuthenticatorSignIn {
    HaylenStruct header;
    HaylenString id;
    HaylenString name;
    HaylenBytes ticket;
    HaylenString code;
    HaylenString message;
} HaylenNetAuthenticatorSignIn;

// The id of the type of `HaylenNetAuthenticatorSignIn`, the hash of `haylen.net.Authenticator.SignIn`.
static const uint64_t HAYLEN_NET_AUTHENTICATOR_SIGN_IN_TYPE = 0x7FE7EF4F09905C48ULL;

// Whether and how a WebSocket connects again after its connection dropped or an attempt failed, until the plugin closes it.
typedef struct HaylenNetSocketsReconnect {
    HaylenStruct header;
    bool enabled;
    float initialDelay;
    float maxDelay;
    float multiplier;
    float jitter;
    int32_t maxAttempts;
} HaylenNetSocketsReconnect;

// The id of the type of `HaylenNetSocketsReconnect`, the hash of `haylen.net.Sockets.Reconnect`.
static const uint64_t HAYLEN_NET_SOCKETS_RECONNECT_TYPE = 0x6A6C3C1215452726ULL;

// How a WebSocket connects.
typedef struct HaylenNetSocketsWebSocketOptions {
    HaylenStruct header;
    const HaylenString* protocols;
    size_t protocolsCount;
    uint64_t maxMessageSize;
    float connectTimeout;
    HaylenNetSocketsReconnect reconnect;
} HaylenNetSocketsWebSocketOptions;

// The id of the type of `HaylenNetSocketsWebSocketOptions`, the hash of `haylen.net.Sockets.WebSocketOptions`.
static const uint64_t HAYLEN_NET_SOCKETS_WEB_SOCKET_OPTIONS_TYPE = 0x77E2FF991A488C4EULL;

// How a TCP connection opens.
typedef struct HaylenNetSocketsSocketOptions {
    HaylenStruct header;
    uint32_t security;
    float connectTimeout;
    bool noDelay;
} HaylenNetSocketsSocketOptions;

// The id of the type of `HaylenNetSocketsSocketOptions`, the hash of `haylen.net.Sockets.SocketOptions`.
static const uint64_t HAYLEN_NET_SOCKETS_SOCKET_OPTIONS_TYPE = 0xEB3FE30599752012ULL;

// Where a UDP socket receives.
typedef struct HaylenNetSocketsUdpSocketOptions {
    HaylenStruct header;
    HaylenString host;
    uint32_t port;
    bool broadcast;
    uint32_t receiveBuffer;
} HaylenNetSocketsUdpSocketOptions;

// The id of the type of `HaylenNetSocketsUdpSocketOptions`, the hash of `haylen.net.Sockets.UdpSocketOptions`.
static const uint64_t HAYLEN_NET_SOCKETS_UDP_SOCKET_OPTIONS_TYPE = 0xED2E6A6A9104B555ULL;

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
    uint32_t maxConnections;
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
    uint32_t maxConnections;
    HaylenString certificateFile;
    HaylenString keyFile;
    float keepAlive;
    double resumeWindow;
    HaylenNetSocketsReconnect reconnect;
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
    double signalTimeout;
} HaylenNetSessionsWebRtcOptions;

// The id of the type of `HaylenNetSessionsWebRtcOptions`, the hash of `haylen.net.Sessions.WebRtcOptions`.
static const uint64_t HAYLEN_NET_SESSIONS_WEB_RTC_OPTIONS_TYPE = 0x23D963888748903FULL;

// A session over UDP whose players reach each other directly once the caller carries their signals, on every platform but a page of a browser.
typedef struct HaylenNetSessionsDirectOptions {
    HaylenStruct header;
    uint32_t role;
    uint32_t player;
    const HaylenNetSessionsIceServer* iceServers;
    size_t iceServersCount;
    bool localAddresses;
    uint64_t maxMessageSize;
    double timeout;
    double signalTimeout;
    double maxPacketsPerSecond;
} HaylenNetSessionsDirectOptions;

// The id of the type of `HaylenNetSessionsDirectOptions`, the hash of `haylen.net.Sessions.DirectOptions`.
static const uint64_t HAYLEN_NET_SESSIONS_DIRECT_OPTIONS_TYPE = 0xEC2AC7F59E3BDC4FULL;

// A session over WebTransport, whose clients also run on a page of a browser with messages that may be lost.
typedef struct HaylenNetSessionsWebTransportOptions {
    HaylenStruct header;
    uint32_t role;
    HaylenString url;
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
    double resumeWindow;
    HaylenNetSocketsReconnect reconnect;
} HaylenNetSessionsWebTransportOptions;

// The id of the type of `HaylenNetSessionsWebTransportOptions`, the hash of `haylen.net.Sessions.WebTransportOptions`.
static const uint64_t HAYLEN_NET_SESSIONS_WEB_TRANSPORT_OPTIONS_TYPE = 0xDD5B1AB9AFF43121ULL;

// What a token says.
typedef struct HaylenNetConnectTokensTokenOptions {
    HaylenStruct header;
    HaylenString server;
    double expiresIn;
    HaylenBytes data;
} HaylenNetConnectTokensTokenOptions;

// The id of the type of `HaylenNetConnectTokensTokenOptions`, the hash of `haylen.net.ConnectTokens.TokenOptions`.
static const uint64_t HAYLEN_NET_CONNECT_TOKENS_TOKEN_OPTIONS_TYPE = 0x537AE9749D2B1BB2ULL;

// What a token says once its signature is checked.
typedef struct HaylenNetConnectTokensClaims {
    HaylenStruct header;
    HaylenString server;
    int64_t expiresAt;
    HaylenBytes data;
} HaylenNetConnectTokensClaims;

// The id of the type of `HaylenNetConnectTokensClaims`, the hash of `haylen.net.ConnectTokens.Claims`.
static const uint64_t HAYLEN_NET_CONNECT_TOKENS_CLAIMS_TYPE = 0x9DBDFCC267408E4EULL;

// How a player meets the others of the server.
typedef struct HaylenNetLobbiesConnectOptions {
    HaylenStruct header;
    HaylenString playerName;
    bool relayedOnly;
    const HaylenNetSessionsIceServer* iceServers;
    size_t iceServersCount;
    bool localAddresses;
    double connectTimeout;
} HaylenNetLobbiesConnectOptions;

// The id of the type of `HaylenNetLobbiesConnectOptions`, the hash of `haylen.net.Lobbies.ConnectOptions`.
static const uint64_t HAYLEN_NET_LOBBIES_CONNECT_OPTIONS_TYPE = 0xC16904959D7F3A93ULL;

// What a server takes. A field of 0 takes the default that it names.
typedef struct HaylenNetLobbiesServerOptions {
    HaylenStruct header;
    uint32_t maxLobbies;
    uint32_t maxMembers;
    uint32_t maxLobbiesPerPlayer;
    double maxRequestsPerSecond;
    double maxBytesPerSecond;
    double maxFailedJoinsPerMinute;
    double maxAddressFailedJoinsPerMinute;
    double greetingTimeout;
    double resumeWindow;
} HaylenNetLobbiesServerOptions;

// The id of the type of `HaylenNetLobbiesServerOptions`, the hash of `haylen.net.Lobbies.ServerOptions`.
static const uint64_t HAYLEN_NET_LOBBIES_SERVER_OPTIONS_TYPE = 0xCDB99C61D5D3848EULL;

// Why a request ended without its whole response.
enum HaylenNetHttpFailure { HAYLEN_NET_HTTP_FAILURE_NONE = 0, HAYLEN_NET_HTTP_FAILURE_INVALID = 1, HAYLEN_NET_HTTP_FAILURE_UNAVAILABLE = 2, HAYLEN_NET_HTTP_FAILURE_OFFLINE = 3, HAYLEN_NET_HTTP_FAILURE_INTERRUPTED = 4, HAYLEN_NET_HTTP_FAILURE_TLS = 5, HAYLEN_NET_HTTP_FAILURE_TIMEOUT = 6, HAYLEN_NET_HTTP_FAILURE_CANCELLED = 7, HAYLEN_NET_HTTP_FAILURE_TOO_LARGE = 8, HAYLEN_NET_HTTP_FAILURE_REDIRECT = 9, HAYLEN_NET_HTTP_FAILURE_CALLBACK = 10 };

// How a request is sent.
typedef struct HaylenNetHttpSendOptions {
    HaylenStruct header;
    HaylenOwner owner;
} HaylenNetHttpSendOptions;

// The id of the type of `HaylenNetHttpSendOptions`, the hash of `haylen.net.Http.SendOptions`.
static const uint64_t HAYLEN_NET_HTTP_SEND_OPTIONS_TYPE = 0x23D888C7C5167133ULL;

// How an interceptor holds a request.
typedef struct HaylenNetHttpHoldOptions {
    HaylenStruct header;
    HaylenOwner owner;
    double seconds;
    HaylenString reason;
} HaylenNetHttpHoldOptions;

// The id of the type of `HaylenNetHttpHoldOptions`, the hash of `haylen.net.Http.HoldOptions`.
static const uint64_t HAYLEN_NET_HTTP_HOLD_OPTIONS_TYPE = 0x7678D62598129F4EULL;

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

// One WebSocket that `Sockets` opened: it sends and receives whole messages, answers the pings of the server and connects again by itself when its options ask for it. The one who opened it lets it go once with `release`, which ends the connection without reporting anything more, and no call reaches it after that.
typedef struct HaylenNetWebSocketTable {
    // Returns where the WebSocket is.
    uint32_t (*getState)(void* self);
    // Sends a message, which fails with the code `notOpen` while the WebSocket is not open.
    HaylenResult (*send)(void* self, HaylenBytes data, uint32_t kind, HaylenError* error);
    // Sends a ping, which the server answers with a pong of the same payload. It fails with `unsupported` where the platform sends none, such as the page of a browser, with the code `tooLarge` for a payload of more than 125 bytes and with the code `notOpen` while the WebSocket is not open.
    HaylenResult (*ping)(void* self, HaylenBytes payload, HaylenError* error);
    // Returns the seconds between the last ping and its pong.
    double (*getRoundTrip)(void* self);
    // Returns the bytes of the messages that still waited to be written to the network at the start of the frame, plus the bytes sent since, which a plugin that sends a lot watches to send no faster than the connection carries.
    uint64_t (*getBufferedAmount)(void* self);
    // Starts the closing handshake, or ends the wait for the next attempt, and reports `closed` once it is done. It fails with `invalid` for a code that a client may not close with and with the code `tooLarge` for a reason of more than 123 bytes.
    HaylenResult (*close)(void* self, int32_t closeCode, HaylenString reason, HaylenError* error);
    // Closes the WebSocket without reporting anything more and lets the object go.
    void (*release)(void* self);
} HaylenNetWebSocketTable;

// One TCP connection that `Sockets` opened, with TLS when its options ask for it, which carries bytes in order both ways. The one who opened it lets it go once with `release`, which ends the connection without reporting anything more, and no call reaches it after that.
typedef struct HaylenNetSocketTable {
    // Returns where the connection is.
    uint32_t (*getState)(void* self);
    // Sends bytes, which fails with the code `notOpen` while the connection is not open and once its sending side ended.
    HaylenResult (*send)(void* self, HaylenBytes data, HaylenError* error);
    // Ends the sending side once the bytes sent before are written, while the connection goes on receiving until the server ends its side. It fails with the code `notOpen` while the connection is not open.
    HaylenResult (*shutdownSend)(void* self, HaylenError* error);
    // Returns the bytes sent that still waited to be written to the network at the start of the frame, plus the bytes sent since, which a plugin that sends a lot watches to send no faster than the connection carries.
    uint64_t (*getBufferedAmount)(void* self);
    // Ends the connection at once, without waiting for the bytes that were not written yet, and reports `closed`.
    void (*close)(void* self);
    // Ends the connection without reporting anything more and lets the object go.
    void (*release)(void* self);
} HaylenNetSocketTable;

// One UDP socket that `Sockets` opened, which sends datagrams to any host and receives those that reach its port. The one who opened it lets it go once with `release`, which ends the socket without reporting anything more, once the datagrams sent before left, and no call reaches it after that.
typedef struct HaylenNetUdpSocketTable {
    // Returns where the socket is.
    uint32_t (*getState)(void* self);
    // Returns the port that the socket bound, which the system picked for the port 0.
    uint32_t (*getPort)(void* self);
    // Sends one datagram, which may arrive late, twice or never. It fails with `invalid` for a host or a port that it cannot send to, with the code `notOpen` while the socket is not open and with the code `tooLarge` for more than 65507 bytes.
    HaylenResult (*send)(void* self, HaylenString host, uint32_t port, HaylenBytes data, HaylenError* error);
    // Returns the bytes of the datagrams that still waited to be written to the network at the start of the frame, plus the bytes sent since, which a plugin that sends a lot watches to send no faster than the connection carries.
    uint64_t (*getBufferedAmount)(void* self);
    // Ends the socket once the datagrams sent before left, and reports `closed`.
    void (*close)(void* self);
    // Ends the socket without reporting anything more and lets the object go.
    void (*release)(void* self);
} HaylenNetUdpSocketTable;

// A way to open the peers of sessions of players that a plugin adds to `Transports` under a name, such as the network of a store or the relay of a cloud service, so the code of a game opens its peer by the name of a transport and runs on whichever one the app picks.
typedef struct HaylenNetTransportTable {
    // Opens a peer with a role and the options of the transport and answers it at once. The peer then reports the players it reaches through `receive`, such as a client that hears its server join once it connected, or leave when it could not. It fails with `unsupported` for a role that the transport does not serve and with `invalid` for options that it does not take.
    HaylenResult (*open)(void* self, uint32_t role, HaylenVariant options, HaylenObject* result, HaylenError* error);
} HaylenNetTransportTable;

// The place of one player in a lobby of a matchmaker, where players meet before a match, which reports what happens to the lobby through the callback that `hostLobby` or `joinLobby` of its matchmaker took, on the frame thread. Once it entered, a lobby reports `ownerChanged` with its owner and `joined` with every member, its own player among them, before anything else. The one who opened it lets it go once with `release`, which leaves the lobby without reporting anything more, and no call reaches it after that.
typedef struct HaylenNetLobbyTable {
    // Replaces the data of the lobby, a map of texts, numbers and booleans that searches filter by, which only its owner changes. Every member hears `dataChanged` once the matchmaker took it.
    HaylenResult (*replaceData)(void* self, HaylenVariant data, HaylenError* error);
    // Replaces the data of the player in the lobby, a map of texts, numbers and booleans, such as its team or that it is ready. Every member hears `memberDataChanged` once the matchmaker took it.
    HaylenResult (*replaceMemberData)(void* self, HaylenVariant data, HaylenError* error);
    // Takes another member out of the lobby, which only its owner does. The member hears `closed` with the code `removed` and the others hear it leave. It may join again by the invite code unless the lobby is locked.
    HaylenResult (*removeMember)(void* self, HaylenString member, HaylenError* error);
    // Makes another member the owner of the lobby, which only its owner does. Every member hears `ownerChanged` once the matchmaker took it.
    HaylenResult (*transferOwnership)(void* self, HaylenString member, HaylenError* error);
    // Locks the lobby or unlocks it, which only its owner does. No search finds a locked lobby and nobody joins it, by its ID and its invite code either, while a member that lost its connection still comes back. Every member hears `lockChanged` once the matchmaker took it.
    HaylenResult (*setLocked)(void* self, bool locked, HaylenError* error);
    // Leaves the lobby without reporting anything more and lets the object go.
    void (*release)(void* self);
} HaylenNetLobbyTable;

// The connection of the player to a lobby server, which `Lobbies` opened. While it lasts, its name in `Matchmakers` hosts, joins and finds the lobbies of the server, and the same name in `Transports` opens the peers of a lobby. The one who opened it lets it go once with `release`, which leaves every lobby and ends the connection to the server.
typedef struct HaylenNetLobbyConnectionTable {
    // Returns where the connection is.
    uint32_t (*getState)(void* self);
    // Returns why the connection closed by itself.
    void (*getFailure)(void* self, HaylenNetLobbyConnectionFailure* result);
    // Leaves every lobby, whose holders hear that it closed, ends the connection to the server and lets the object go.
    void (*release)(void* self);
} HaylenNetLobbyConnectionTable;

// A lobby server that `Lobbies` opened: the meeting place of the players of a game over the server peers that it is given, such as those of a WebSocket session for pages and of a UDP session for native apps. The network plugin serves it in every frame. The one who opened it lets it go once with `release`, which ends every lobby and the connections of its players.
typedef struct HaylenNetLobbyServerTable {
    // Serves the lobbies to the clients of a peer too. It fails with `invalid` for a peer that is not the server of its session or whose messages are smaller than those of the other peers.
    HaylenResult (*addPeer)(void* self, HaylenObject peer, HaylenError* error);
    // Returns how busy the server is.
    void (*getStats)(void* self, HaylenNetLobbyServerStats* result);
    // Ends every lobby and the connections of its players and lets the object go.
    void (*release)(void* self);
} HaylenNetLobbyServerTable;

// A service where players meet before a match, which a plugin adds to `Matchmakers` under a name, such as the lobbies of a store or of a cloud service. A player hosts a lobby, finds lobbies or joins one by its ID or its invite code, and the members of a lobby then reach each other through a transport.
typedef struct HaylenNetMatchmakerTable {
    // Opens a new lobby that the player owns and answers its place at once, which reports `entered` once the matchmaker made the lobby, or `failed`.
    HaylenResult (*hostLobby)(void* self, HaylenCallback events, const HaylenNetMatchmakerLobbyOptions* options, HaylenObject* result, HaylenError* error);
    // Joins a lobby by its ID or its invite code and answers the place of the player at once, which reports `entered` once the player joined, or `failed`, such as for a lobby that is full, locked, gone or of another version of the app.
    HaylenResult (*joinLobby)(void* self, HaylenString lobby, HaylenCallback events, const HaylenNetMatchmakerJoinOptions* options, HaylenObject* result, HaylenError* error);
    // Joins a public lobby that a search with the filter finds, or opens the lobby of the options when none has room, and answers the place of the player at once, as `joinLobby` and `hostLobby` do. The matchmaker decides it as one step, so players who ask at the same time never fail because another one took the last place.
    HaylenResult (*joinOrHostLobby)(void* self, HaylenVariant filter, HaylenCallback events, const HaylenNetMatchmakerLobbyOptions* options, HaylenObject* result, HaylenError* error);
    // Searches the lobbies that the player may join and calls the callback once on the frame thread with what it found.
    HaylenResult (*findLobbies)(void* self, const HaylenNetMatchmakerSearchOptions* options, HaylenCallback done, HaylenError* error);
} HaylenNetMatchmakerTable;

// A way to sign the player in that a plugin adds to `Authenticators` under a name, such as the account of a store or of a cloud service. The ticket of a sign-in proves the account to the backend of the game, which then lets the player in, such as with a connect token for its servers.
typedef struct HaylenNetAuthenticatorTable {
    // Signs the player in, which may show the screens of the service, and calls the callback once on the frame thread with how it ended.
    HaylenResult (*signIn)(void* self, HaylenVariant options, HaylenCallback done, HaylenError* error);
    // Signs the player out.
    HaylenResult (*signOut)(void* self, HaylenError* error);
} HaylenNetAuthenticatorTable;

// A step that the HTTP requests of the app pass through, those of its scripts, its plugins and its files of the network, which a plugin adds to `HttpInterceptors`, such as one that signs requests in, answers them from a cache or writes them to a log. It prepares each request before it leaves, in the order the interceptors were added, and hears how each one ended. It runs on the frame thread, so a request made on another thread leaves once the next poll of the event loop prepared it.
typedef struct HaylenNetHttpInterceptorTable {
    // Reads a request before it leaves and changes it through `setHeader`, `removeHeader` and `setUrl` of `haylen.net.Http`, or answers it with `answer`, while the call runs. A request that an interceptor answered reaches no server and no later interceptor. An interceptor that needs more time, such as to renew a key, holds the request with `hold` before it returns and changes it until it releases the hold. The requests that it sends itself pass through it too, unless they are `confidential`, so it holds none that its own work waits for.
    HaylenResult (*prepare)(void* self, HaylenHandle request, const HaylenNetHttpRequest* info, HaylenError* error);
    // Returns whether the interceptor also takes the requests that download the protected content of the app, whose bytes it never hears. Without it, neither the address of the content server nor a request to it reaches the interceptor, so a sign-in of the app never travels there. The engine asks for each of these requests.
    bool (*hearsContent)(void* self);
    // Hears how a request ended, whether a server or an interceptor answered it. A request whose body its caller streams hands over its status and headers with an empty body.
    HaylenResult (*complete)(void* self, const HaylenNetHttpRequest* info, const HaylenNetHttpAnswer* answer, HaylenError* error);
} HaylenNetHttpInterceptorTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenNetSocketsTable`.
static const char HAYLEN_NET_SOCKETS_SERVICE[] = "haylen.net.Sockets";

// The sockets of one engine, which plugins open too: WebSockets, TCP connections and UDP sockets, whose events arrive at the start of a frame and which end when the app stops. They connect on the event loop of the engine, or through `haylen.platform.WebSockets` and `haylen.platform.Sockets` where a platform brings its own. The page of a browser has WebSockets alone, so every TCP connection and UDP socket fails there with a sentence that says so and closes. A field of the options that is 0 or empty takes the value that its documentation names.
typedef struct HaylenNetSocketsTable {
    // Opens a WebSocket to a server. It connects in the background, so a server that does not answer is a `failed` event and no failure of the call.
    HaylenResult (*connectWebSocket)(void* self, HaylenString url, const HaylenNetSocketsWebSocketOptions* options, HaylenCallback events, HaylenObject* result, HaylenError* error);
    // Opens a TCP connection to a server. It connects in the background, so a server that does not answer is a `failed` event and no failure of the call.
    HaylenResult (*connectSocket)(void* self, HaylenString host, uint32_t port, const HaylenNetSocketsSocketOptions* options, HaylenCallback events, HaylenObject* result, HaylenError* error);
    // Opens a UDP socket. It binds in the background, so a port that is taken is a `failed` event and no failure of the call.
    HaylenResult (*openUdpSocket)(void* self, const HaylenNetSocketsUdpSocketOptions* options, HaylenCallback events, HaylenObject* result, HaylenError* error);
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
    // Makes the static key pair of a UDP server from random bytes of the system. The server keeps the secret key as its `secretKey`, and its clients take the public key as their `serverKey`.
    HaylenResult (*makeKeyPair)(void* self, HaylenNetKeyPair* result, HaylenError* error);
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

// The qualified name by which plugins provide and require the service whose table is `HaylenNetConnectTokensTable`.
static const char HAYLEN_NET_CONNECT_TOKENS_SERVICE[] = "haylen.net.ConnectTokens";

// The connect tokens of UDP sessions, which the backend of a game signs with its Ed25519 key to let one player join one server for a short time, and which a server with a `tokenKey` asks its clients for. A backend that runs the engine makes them here, and one in any other language writes the same bytes.
typedef struct HaylenNetConnectTokensTable {
    // Makes the key pair of a backend from random bytes of the system. The backend keeps the secret key, and its servers take the public key as their `tokenKey`.
    HaylenResult (*makeKeyPair)(void* self, HaylenNetKeyPair* result, HaylenError* error);
    // Signs a token with a random nonce, which a server takes once.
    HaylenResult (*sign)(void* self, HaylenBytes secretKey, const HaylenNetConnectTokensTokenOptions* options, HaylenBytes* result, HaylenError* error);
    // Reads a token whose signature the public key verifies. It fails with the code `tokenInvalid` for bytes that break the form of a token or that another key signed, and with `invalid` for a key of another size. A server checks the tokens of its clients on its own.
    HaylenResult (*verify)(void* self, HaylenBytes token, HaylenBytes publicKey, HaylenNetConnectTokensClaims* result, HaylenError* error);
} HaylenNetConnectTokensTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenNetLobbiesTable`.
static const char HAYLEN_NET_LOBBIES_SERVICE[] = "haylen.net.Lobbies";

// The lobbies that a game serves itself: the connection of a player to the lobby server of the engine, and that server. The lobbies of a connection answer in `Matchmakers` and `Transports` under its name, as those of a store do.
typedef struct HaylenNetLobbiesTable {
    // Connects the player to a lobby server over a client peer and adds the connection to `Matchmakers` and `Transports` under a name. Both take requests at once, which wait for the server. It fails with `invalid` for a name without an id and a dot, a name that another matchmaker or transport holds, a peer that is not the client of its session and options out of their ranges.
    HaylenResult (*connect)(void* self, HaylenString name, HaylenObject peer, const HaylenNetLobbiesConnectOptions* options, HaylenObject* result, HaylenError* error);
    // Opens a lobby server, which serves the peers that `addPeer` gives it.
    HaylenResult (*openServer)(void* self, const HaylenNetLobbiesServerOptions* options, HaylenObject* result, HaylenError* error);
} HaylenNetLobbiesTable;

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
    HaylenResult (*send)(void* self, const HaylenNetHttpRequest* info, const HaylenNetHttpSendOptions* options, HaylenCallback done, HaylenHandle* result, HaylenError* error);
    // Cancels a request, which then answers with `cancelled`, while a request that already ended stays as it ended.
    void (*cancel)(void* self, HaylenHandle request);
    // Sets a header of the request that an interceptor prepares, in place of every header of the same name in any case.
    HaylenResult (*setHeader)(void* self, HaylenHandle request, HaylenString name, HaylenString value, HaylenError* error);
    // Removes every header of a name in any case from the request that an interceptor prepares.
    HaylenResult (*removeHeader)(void* self, HaylenHandle request, HaylenString name, HaylenError* error);
    // Sends the request that an interceptor prepares to another address.
    HaylenResult (*setUrl)(void* self, HaylenHandle request, HaylenString url, HaylenError* error);
    // Answers the request that an interceptor prepares with a response of its own, such as one from a cache, so the request reaches no server.
    HaylenResult (*answer)(void* self, HaylenHandle request, const HaylenNetHttpResponse* response, HaylenError* error);
    // Holds the request that an interceptor prepares, while its `prepare` runs, such as until a sign-in renewed a key that expired. Until the hold is released, `setHeader`, `removeHeader`, `setUrl` and `answer` go on working on the request, and the interceptors after the one that holds it wait, so they see what it changed. The request goes on once every hold of it is released, and it never leaves once the time of one passed. Its end, such as a cancellation, ends its holds.
    // The pointer may be null. A call then fails with `HAYLEN_RESULT_UNSUPPORTED`: "The client sends a request as soon as its interceptors prepared it."
    HaylenResult (*hold)(void* self, HaylenHandle request, const HaylenNetHttpHoldOptions* options, HaylenHandle* result, HaylenError* error);
    // Releases a hold, so its request goes on to the interceptors after the one that held it and to its server. It fails with `stale` for a hold that ended, such as one whose time passed or whose request was cancelled.
    // The pointer may be null. A call then fails with `HAYLEN_RESULT_UNSUPPORTED`: "The client sends a request as soon as its interceptors prepared it."
    HaylenResult (*releaseHold)(void* self, HaylenHandle hold, HaylenError* error);
} HaylenNetHttpTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenNetHttpInterceptorsTable`.
static const char HAYLEN_NET_HTTP_INTERCEPTORS_SERVICE[] = "haylen.net.HttpInterceptors";

// The interceptors that plugins add to the HTTP requests of the app that are not confidential, in the order they were added.
typedef struct HaylenNetHttpInterceptorsTable {
    // Adds an interceptor under a name and an owner, whose end removes it, after which it neither prepares a request nor hears how one ended.
    HaylenResult (*add)(void* self, HaylenString name, HaylenObject interceptor, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes an interceptor, which then neither prepares a request nor hears how one ended.
    HaylenResult (*remove)(void* self, HaylenHandle interceptor, HaylenError* error);
    // Finds the interceptor of a name.
    HaylenResult (*find)(void* self, HaylenString name, HaylenObject* result, HaylenError* error);
} HaylenNetHttpInterceptorsTable;

#ifdef __cplusplus
}
#endif
