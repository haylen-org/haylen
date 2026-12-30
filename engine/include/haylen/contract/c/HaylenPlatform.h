// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `a6d3ae4e3cfe1ea7d2418ee27db1f94d98b048b11b3cf32f554c9d790a0a671a`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenGpu.h"
#include "haylen/contract/c/HaylenIo.h"

#ifdef __cplusplus
extern "C" {
#endif

// The services of the platform of the engine, which the runtime of each platform provides for the capabilities it has and plugins extend: what the platform and the device are, the folders of the user data of apps, what the system reports while the app runs, such as the theme and the languages, the screen reader, the audio of apps in the background, the network of the app, the screen that asks the person to turn the device, the size of a window without a desktop, the links that later processes of the app forward, the fonts of the system, the decoder of video files, the displays of the device, the screen around the app, its safe area, the desktop, the clipboard, the gamepads, the text input, the outputs of the app on other displays, the audio output, the speakers of its route, the native parts of plugins with their calls, screens and answers, the reports of native crashes, the displays that plugins show the app on and the events of the window and of the player.

// What a pointer did over the UI or over the node of a native view.
enum HaylenPlatformPointerPhase { HAYLEN_PLATFORM_POINTER_PHASE_DOWN = 0, HAYLEN_PLATFORM_POINTER_PHASE_MOVE = 1, HAYLEN_PLATFORM_POINTER_PHASE_UP = 2, HAYLEN_PLATFORM_POINTER_PHASE_CANCEL = 3, HAYLEN_PLATFORM_POINTER_PHASE_WHEEL = 4, HAYLEN_PLATFORM_POINTER_PHASE_ENTER = 5, HAYLEN_PLATFORM_POINTER_PHASE_LEAVE = 6 };

// What a pointer is.
enum HaylenPlatformPointerDevice { HAYLEN_PLATFORM_POINTER_DEVICE_MOUSE = 0, HAYLEN_PLATFORM_POINTER_DEVICE_TOUCH = 1, HAYLEN_PLATFORM_POINTER_DEVICE_PEN = 2 };

// How a gamepad labels its face buttons, by their layout, which glyphs and prompts pick their pictures from, while bindings keep naming the buttons by their place.
enum HaylenPlatformGamepadLabels { HAYLEN_PLATFORM_GAMEPAD_LABELS_UNKNOWN = 0, HAYLEN_PLATFORM_GAMEPAD_LABELS_LETTERS = 1, HAYLEN_PLATFORM_GAMEPAD_LABELS_SWAPPED_LETTERS = 2, HAYLEN_PLATFORM_GAMEPAD_LABELS_SHAPES = 3 };

// How the system answered a call that it may refuse.
enum HaylenPlatformAnswerState { HAYLEN_PLATFORM_ANSWER_STATE_GRANTED = 0, HAYLEN_PLATFORM_ANSWER_STATE_PROMPT = 1, HAYLEN_PLATFORM_ANSWER_STATE_DENIED = 2, HAYLEN_PLATFORM_ANSWER_STATE_UNSUPPORTED = 3 };

// What the app lacks for a call, such as a feature of the permissions policy of a page.
typedef struct HaylenPlatformAnswerRequirement {
    HaylenStruct header;
    HaylenString kind;
    HaylenString name;
    HaylenString file;
    HaylenString snippet;
} HaylenPlatformAnswerRequirement;

// The id of the type of `HaylenPlatformAnswerRequirement`, the hash of `haylen.platform.AnswerRequirement`.
static const uint64_t HAYLEN_PLATFORM_ANSWER_REQUIREMENT_TYPE = 0x9E01FC56AADAF47AULL;

// The answer of a call that the system may refuse, which the engine hands the app as a state of one vocabulary on every platform.
typedef struct HaylenPlatformAnswer {
    HaylenStruct header;
    uint32_t state;
    const HaylenPlatformAnswerRequirement* missing;
    size_t missingCount;
    HaylenString message;
} HaylenPlatformAnswer;

// The id of the type of `HaylenPlatformAnswer`, the hash of `haylen.platform.Answer`.
static const uint64_t HAYLEN_PLATFORM_ANSWER_TYPE = 0x4FEA33044EA7A09FULL;

// Insets from the edges of the window, in framebuffer pixels.
typedef struct HaylenPlatformEdgeInsets {
    HaylenStruct header;
    float left;
    float top;
    float right;
    float bottom;
} HaylenPlatformEdgeInsets;

// The id of the type of `HaylenPlatformEdgeInsets`, the hash of `haylen.platform.EdgeInsets`.
static const uint64_t HAYLEN_PLATFORM_EDGE_INSETS_TYPE = 0x75A01F6968F561E6ULL;

// A surface that the GPU device of the app draws into, with the size of its drawable and of the window that shows it in pixels. The window is larger while the app caps its pixel density.
typedef struct HaylenPlatformGpuSurface {
    HaylenStruct header;
    uint32_t kind;
    uint64_t layer;
    uint64_t window;
    uint64_t display;
    HaylenString canvas;
    uint64_t gl;
    uint64_t transactions;
    int32_t width;
    int32_t height;
    int32_t windowWidth;
    int32_t windowHeight;
    int32_t sampleCount;
    bool vsync;
    bool transparent;
    bool detached;
    uint64_t pacingVm;
    uint64_t pacingActivity;
    uint64_t refreshNanoseconds;
} HaylenPlatformGpuSurface;

// The id of the type of `HaylenPlatformGpuSurface`, the hash of `haylen.platform.GpuSurface`.
static const uint64_t HAYLEN_PLATFORM_GPU_SURFACE_TYPE = 0xA61928966D150EECULL;

// A rumble of a gamepad or of another device.
typedef struct HaylenPlatformRumble {
    HaylenStruct header;
    float low;
    float high;
    float duration;
} HaylenPlatformRumble;

// The id of the type of `HaylenPlatformRumble`, the hash of `haylen.platform.Rumble`.
static const uint64_t HAYLEN_PLATFORM_RUMBLE_TYPE = 0x8803E53975EA5A54ULL;

// The kind of a message.
enum HaylenPlatformWebSocketConnectionMessageKind { HAYLEN_PLATFORM_WEB_SOCKET_CONNECTION_MESSAGE_KIND_TEXT = 0, HAYLEN_PLATFORM_WEB_SOCKET_CONNECTION_MESSAGE_KIND_BINARY = 1 };

// How a channel delivers its messages.
enum HaylenPlatformPeerConnectionChannel { HAYLEN_PLATFORM_PEER_CONNECTION_CHANNEL_RELIABLE_ORDERED = 0, HAYLEN_PLATFORM_PEER_CONNECTION_CHANNEL_RELIABLE_UNORDERED = 1, HAYLEN_PLATFORM_PEER_CONNECTION_CHANNEL_UNRELIABLE = 2 };

// A stream to open.
typedef struct HaylenPlatformWebTransportConnectionStreamOptions {
    HaylenStruct header;
    bool bidirectional;
} HaylenPlatformWebTransportConnectionStreamOptions;

// The id of the type of `HaylenPlatformWebTransportConnectionStreamOptions`, the hash of `haylen.platform.WebTransportConnection.StreamOptions`.
static const uint64_t HAYLEN_PLATFORM_WEB_TRANSPORT_CONNECTION_STREAM_OPTIONS_TYPE = 0xA41208FC73ECF872ULL;

// Where a view takes the focus of the keyboard as the focus of the GUI moves onto its node.
enum HaylenPlatformNativeViewFocusEntry { HAYLEN_PLATFORM_NATIVE_VIEW_FOCUS_ENTRY_FIRST = 0, HAYLEN_PLATFORM_NATIVE_VIEW_FOCUS_ENTRY_LAST = 1 };

// The modifier keys held down.
typedef struct HaylenPlatformNativeViewModifiers {
    HaylenStruct header;
    bool shift;
    bool control;
    bool alt;
    bool super;
} HaylenPlatformNativeViewModifiers;

// The id of the type of `HaylenPlatformNativeViewModifiers`, the hash of `haylen.platform.NativeView.Modifiers`.
static const uint64_t HAYLEN_PLATFORM_NATIVE_VIEW_MODIFIERS_TYPE = 0xB5C50330171B1E97ULL;

// A pointer over the node of a view, in framebuffer pixels from the top left of the view before the transform of its node.
typedef struct HaylenPlatformNativeViewPointer {
    HaylenStruct header;
    uint32_t phase;
    uint32_t device;
    uint64_t id;
    HaylenVec2 position;
    uint32_t button;
    HaylenVec2 scroll;
    bool precise;
    HaylenPlatformNativeViewModifiers modifiers;
} HaylenPlatformNativeViewPointer;

// The id of the type of `HaylenPlatformNativeViewPointer`, the hash of `haylen.platform.NativeView.Pointer`.
static const uint64_t HAYLEN_PLATFORM_NATIVE_VIEW_POINTER_TYPE = 0x99856098B7D0E384ULL;

// A key that went down, repeated or went up while the node of a view held the focus.
typedef struct HaylenPlatformNativeViewKey {
    HaylenStruct header;
    HaylenString key;
    bool down;
    bool repeat;
    HaylenPlatformNativeViewModifiers modifiers;
} HaylenPlatformNativeViewKey;

// The id of the type of `HaylenPlatformNativeViewKey`, the hash of `haylen.platform.NativeView.Key`.
static const uint64_t HAYLEN_PLATFORM_NATIVE_VIEW_KEY_TYPE = 0xD389ABB0C402410EULL;

// Where a view lies in one frame, in framebuffer pixels of the window that shows it.
typedef struct HaylenPlatformNativeViewFrame {
    HaylenStruct header;
    HaylenRect rect;
    HaylenVec4 linear;
    HaylenVec2 translation;
    HaylenRect clip;
    HaylenVec4 radii;
    float opacity;
    bool visible;
    uint32_t layer;
    const HaylenRect* touchRegions;
    size_t touchRegionsCount;
    bool dragsHorizontally;
    bool dragsVertically;
} HaylenPlatformNativeViewFrame;

// The id of the type of `HaylenPlatformNativeViewFrame`, the hash of `haylen.platform.NativeView.Frame`.
static const uint64_t HAYLEN_PLATFORM_NATIVE_VIEW_FRAME_TYPE = 0x62869DF28F68EE7CULL;

// Where an overlay lies in one frame.
typedef struct HaylenPlatformNativeOverlayFrame {
    HaylenStruct header;
    HaylenRect rect;
    uint32_t layer;
    bool visible;
} HaylenPlatformNativeOverlayFrame;

// The id of the type of `HaylenPlatformNativeOverlayFrame`, the hash of `haylen.platform.NativeOverlay.Frame`.
static const uint64_t HAYLEN_PLATFORM_NATIVE_OVERLAY_FRAME_TYPE = 0xB994BEF4A2B731E9ULL;

// The view that a node asks a maker for.
typedef struct HaylenPlatformNativeViewMakerRequest {
    HaylenStruct header;
    uint64_t id;
    HaylenString params;
    uint32_t mode;
    uint32_t interaction;
    bool focusable;
    uint64_t parent;
} HaylenPlatformNativeViewMakerRequest;

// The id of the type of `HaylenPlatformNativeViewMakerRequest`, the hash of `haylen.platform.NativeViewMaker.Request`.
static const uint64_t HAYLEN_PLATFORM_NATIVE_VIEW_MAKER_REQUEST_TYPE = 0x1E3EDE1E91E5D422ULL;

// What a read of a frame found.
enum HaylenPlatformVideoReaderRead { HAYLEN_PLATFORM_VIDEO_READER_READ_FRAME = 0, HAYLEN_PLATFORM_VIDEO_READER_READ_WAITING = 1, HAYLEN_PLATFORM_VIDEO_READER_READ_END = 2 };

// How far a stored picture turns clockwise until it shows upright.
enum HaylenPlatformVideoReaderTurn { HAYLEN_PLATFORM_VIDEO_READER_TURN_NONE = 0, HAYLEN_PLATFORM_VIDEO_READER_TURN_QUARTER = 1, HAYLEN_PLATFORM_VIDEO_READER_TURN_HALF = 2, HAYLEN_PLATFORM_VIDEO_READER_TURN_THREE_QUARTERS = 3 };

// What the reader knows of its video.
typedef struct HaylenPlatformVideoReaderInfo {
    HaylenStruct header;
    double duration;
    int32_t width;
    int32_t height;
    uint32_t sampleRate;
    uint32_t channels;
    bool clocked;
    uint32_t turn;
    bool mirrored;
} HaylenPlatformVideoReaderInfo;

// The id of the type of `HaylenPlatformVideoReaderInfo`, the hash of `haylen.platform.VideoReader.Info`.
static const uint64_t HAYLEN_PLATFORM_VIDEO_READER_INFO_TYPE = 0xE4C32B050F42BE3FULL;

// What a read of a frame found.
typedef struct HaylenPlatformVideoReaderFrame {
    HaylenStruct header;
    uint32_t read;
    HaylenBytes pixels;
    int32_t width;
    int32_t height;
    double time;
} HaylenPlatformVideoReaderFrame;

// The id of the type of `HaylenPlatformVideoReaderFrame`, the hash of `haylen.platform.VideoReader.Frame`.
static const uint64_t HAYLEN_PLATFORM_VIDEO_READER_FRAME_TYPE = 0x9B2639FA192B1260ULL;

// The audio that a read of audio decoded.
typedef struct HaylenPlatformVideoReaderAudio {
    HaylenStruct header;
    const float* samples;
    size_t samplesCount;
    bool ended;
} HaylenPlatformVideoReaderAudio;

// The id of the type of `HaylenPlatformVideoReaderAudio`, the hash of `haylen.platform.VideoReader.Audio`.
static const uint64_t HAYLEN_PLATFORM_VIDEO_READER_AUDIO_TYPE = 0x7FD4B98BA05E6AB7ULL;

// What the reload of a file did and why.
typedef struct HaylenPlatformReloadHandlerResult {
    HaylenStruct header;
    uint32_t change;
    HaylenString reason;
} HaylenPlatformReloadHandlerResult;

// The id of the type of `HaylenPlatformReloadHandlerResult`, the hash of `haylen.platform.ReloadHandler.Result`.
static const uint64_t HAYLEN_PLATFORM_RELOAD_HANDLER_RESULT_TYPE = 0xE76DA5A23E3184C3ULL;

// A frame of a buffer that the engine let go of, which `pushGpuFrame` reports.
typedef struct HaylenPlatformVideoStreamReleased {
    HaylenStruct header;
    double timestamp;
} HaylenPlatformVideoStreamReleased;

// The id of the type of `HaylenPlatformVideoStreamReleased`, the hash of `haylen.platform.VideoStream.Released`.
static const uint64_t HAYLEN_PLATFORM_VIDEO_STREAM_RELEASED_TYPE = 0x3B8C7CA2E6851769ULL;

// A frame of the stream in the pixel format of the stream.
typedef struct HaylenPlatformVideoStreamFrame {
    HaylenStruct header;
    HaylenBytes pixels;
    uint32_t width;
    uint32_t height;
    uint32_t stride;
    double timestamp;
} HaylenPlatformVideoStreamFrame;

// The id of the type of `HaylenPlatformVideoStreamFrame`, the hash of `haylen.platform.VideoStream.Frame`.
static const uint64_t HAYLEN_PLATFORM_VIDEO_STREAM_FRAME_TYPE = 0x3349AE067F80B63FULL;

// A message of the queue, as the `MSG` of Windows holds it.
typedef struct HaylenPlatformWindowsMessageHookMessage {
    HaylenStruct header;
    uint64_t window;
    uint32_t message;
    uint64_t wParam;
    int64_t lParam;
} HaylenPlatformWindowsMessageHookMessage;

// The id of the type of `HaylenPlatformWindowsMessageHookMessage`, the hash of `haylen.platform.WindowsMessageHook.Message`.
static const uint64_t HAYLEN_PLATFORM_WINDOWS_MESSAGE_HOOK_MESSAGE_TYPE = 0x7ECF5EBFCF86BACFULL;

// What an element is to a screen reader.
enum HaylenPlatformAccessibilityRole { HAYLEN_PLATFORM_ACCESSIBILITY_ROLE_GROUP = 0, HAYLEN_PLATFORM_ACCESSIBILITY_ROLE_TEXT = 1, HAYLEN_PLATFORM_ACCESSIBILITY_ROLE_HEADING = 2, HAYLEN_PLATFORM_ACCESSIBILITY_ROLE_IMAGE = 3, HAYLEN_PLATFORM_ACCESSIBILITY_ROLE_BUTTON = 4, HAYLEN_PLATFORM_ACCESSIBILITY_ROLE_CHECK_BOX = 5, HAYLEN_PLATFORM_ACCESSIBILITY_ROLE_SWITCH = 6, HAYLEN_PLATFORM_ACCESSIBILITY_ROLE_RADIO_GROUP = 7, HAYLEN_PLATFORM_ACCESSIBILITY_ROLE_RADIO_BUTTON = 8, HAYLEN_PLATFORM_ACCESSIBILITY_ROLE_TAB_LIST = 9, HAYLEN_PLATFORM_ACCESSIBILITY_ROLE_TAB = 10, HAYLEN_PLATFORM_ACCESSIBILITY_ROLE_SLIDER = 11, HAYLEN_PLATFORM_ACCESSIBILITY_ROLE_TEXT_FIELD = 12, HAYLEN_PLATFORM_ACCESSIBILITY_ROLE_COMBO_BOX = 13, HAYLEN_PLATFORM_ACCESSIBILITY_ROLE_PROGRESS_BAR = 14, HAYLEN_PLATFORM_ACCESSIBILITY_ROLE_LIST = 15, HAYLEN_PLATFORM_ACCESSIBILITY_ROLE_MENU = 16, HAYLEN_PLATFORM_ACCESSIBILITY_ROLE_MENU_ITEM = 17, HAYLEN_PLATFORM_ACCESSIBILITY_ROLE_SCROLL_AREA = 18, HAYLEN_PLATFORM_ACCESSIBILITY_ROLE_LINK = 19, HAYLEN_PLATFORM_ACCESSIBILITY_ROLE_DIALOG = 20, HAYLEN_PLATFORM_ACCESSIBILITY_ROLE_ALERT = 21, HAYLEN_PLATFORM_ACCESSIBILITY_ROLE_PLAY_AREA = 22 };

// A state of an element, which is the bit `1 << value` of the field `states` of the element.
enum HaylenPlatformAccessibilityState { HAYLEN_PLATFORM_ACCESSIBILITY_STATE_DISABLED = 0, HAYLEN_PLATFORM_ACCESSIBILITY_STATE_CHECKED = 1, HAYLEN_PLATFORM_ACCESSIBILITY_STATE_SELECTED = 2, HAYLEN_PLATFORM_ACCESSIBILITY_STATE_FOCUSED = 3, HAYLEN_PLATFORM_ACCESSIBILITY_STATE_EXPANDED = 4, HAYLEN_PLATFORM_ACCESSIBILITY_STATE_BUSY = 5, HAYLEN_PLATFORM_ACCESSIBILITY_STATE_MODAL = 6, HAYLEN_PLATFORM_ACCESSIBILITY_STATE_CLIPS_CHILDREN = 7, HAYLEN_PLATFORM_ACCESSIBILITY_STATE_SIDEWAYS = 8, HAYLEN_PLATFORM_ACCESSIBILITY_STATE_MIRRORED = 9 };

// An action that a screen reader can take on an element, which is the bit `1 << value` of the field `actions` of the element.
enum HaylenPlatformAccessibilityAction { HAYLEN_PLATFORM_ACCESSIBILITY_ACTION_FOCUS = 0, HAYLEN_PLATFORM_ACCESSIBILITY_ACTION_ACTIVATE = 1, HAYLEN_PLATFORM_ACCESSIBILITY_ACTION_INCREMENT = 2, HAYLEN_PLATFORM_ACCESSIBILITY_ACTION_DECREMENT = 3, HAYLEN_PLATFORM_ACCESSIBILITY_ACTION_SET_SELECTION = 4, HAYLEN_PLATFORM_ACCESSIBILITY_ACTION_REPLACE_TEXT = 5, HAYLEN_PLATFORM_ACCESSIBILITY_ACTION_LONG_PRESS = 6, HAYLEN_PLATFORM_ACCESSIBILITY_ACTION_SCROLL_INTO_VIEW = 7, HAYLEN_PLATFORM_ACCESSIBILITY_ACTION_SCROLL_FORWARD = 8, HAYLEN_PLATFORM_ACCESSIBILITY_ACTION_SCROLL_BACKWARD = 9, HAYLEN_PLATFORM_ACCESSIBILITY_ACTION_DISMISS = 10 };

// How a screen reader tells the person a change of an element or an announcement, as the live regions of the platforms do.
enum HaylenPlatformAccessibilityLive { HAYLEN_PLATFORM_ACCESSIBILITY_LIVE_OFF = 0, HAYLEN_PLATFORM_ACCESSIBILITY_LIVE_POLITE = 1, HAYLEN_PLATFORM_ACCESSIBILITY_LIVE_ASSERTIVE = 2 };

// An element of the interface as a screen reader sees it, which an update hands over whole.
typedef struct HaylenPlatformAccessibilityElement {
    HaylenStruct header;
    uint64_t id;
    uint64_t parent;
    uint32_t order;
    HaylenRect bounds;
    HaylenVec2 offset;
    uint32_t role;
    HaylenString roleDescription;
    HaylenString label;
    HaylenString value;
    HaylenString hint;
    HaylenString longPressName;
    uint32_t states;
    uint32_t actions;
    uint32_t live;
    uint64_t nativeView;
    const uint32_t* graphemes;
    size_t graphemesCount;
    const uint32_t* wordStarts;
    size_t wordStartsCount;
    const uint32_t* lineStarts;
    size_t lineStartsCount;
    uint32_t selectionStart;
    uint32_t selectionEnd;
    uint32_t itemCount;
    uint32_t itemPlace;
    HaylenString itemsShown;
    float scrollPosition;
    float scrollShown;
} HaylenPlatformAccessibilityElement;

// The id of the type of `HaylenPlatformAccessibilityElement`, the hash of `haylen.platform.Accessibility.Element`.
static const uint64_t HAYLEN_PLATFORM_ACCESSIBILITY_ELEMENT_TYPE = 0xA6756F718CDEF8F5ULL;

// The elements of the tree of the window of the app or of an output that changed since the last update of that tree.
typedef struct HaylenPlatformAccessibilityUpdate {
    HaylenStruct header;
    uint32_t output;
    const HaylenPlatformAccessibilityElement* elements;
    size_t elementsCount;
    const uint64_t* removed;
    size_t removedCount;
    bool replaces;
    uint64_t focused;
} HaylenPlatformAccessibilityUpdate;

// The id of the type of `HaylenPlatformAccessibilityUpdate`, the hash of `haylen.platform.Accessibility.Update`.
static const uint64_t HAYLEN_PLATFORM_ACCESSIBILITY_UPDATE_TYPE = 0x76284821FFEB12C2ULL;

// The mirror of the elements of the outputs in the window of the app.
typedef struct HaylenPlatformAccessibilityOutputMirror {
    HaylenStruct header;
    bool enabled;
    HaylenString label;
} HaylenPlatformAccessibilityOutputMirror;

// The id of the type of `HaylenPlatformAccessibilityOutputMirror`, the hash of `haylen.platform.Accessibility.OutputMirror`.
static const uint64_t HAYLEN_PLATFORM_ACCESSIBILITY_OUTPUT_MIRROR_TYPE = 0xA5197F091FE54D51ULL;

// What the expiry of a hold receives when the system ends the time in the background before the hold ends.
typedef struct HaylenPlatformBackgroundHoldsExpired {
    HaylenStruct header;
    HaylenString reason;
} HaylenPlatformBackgroundHoldsExpired;

// The id of the type of `HaylenPlatformBackgroundHoldsExpired`, the hash of `haylen.platform.BackgroundHolds.Expired`.
static const uint64_t HAYLEN_PLATFORM_BACKGROUND_HOLDS_EXPIRED_TYPE = 0xB26882BDA3D46392ULL;

// How a hold keeps the process running.
typedef struct HaylenPlatformBackgroundHoldsOptions {
    HaylenStruct header;
    HaylenOwner owner;
    HaylenString reason;
} HaylenPlatformBackgroundHoldsOptions;

// The id of the type of `HaylenPlatformBackgroundHoldsOptions`, the hash of `haylen.platform.BackgroundHolds.Options`.
static const uint64_t HAYLEN_PLATFORM_BACKGROUND_HOLDS_OPTIONS_TYPE = 0x34990D458B0BA885ULL;

// What happened to a connection.
enum HaylenPlatformWebSocketsEventKind { HAYLEN_PLATFORM_WEB_SOCKETS_EVENT_KIND_OPENED = 0, HAYLEN_PLATFORM_WEB_SOCKETS_EVENT_KIND_RECEIVED = 1, HAYLEN_PLATFORM_WEB_SOCKETS_EVENT_KIND_FAILED = 2, HAYLEN_PLATFORM_WEB_SOCKETS_EVENT_KIND_CLOSED = 3 };

// What happened to a connection, with what it carries.
typedef struct HaylenPlatformWebSocketsEvent {
    HaylenStruct header;
    uint32_t kind;
    HaylenBytes data;
    uint32_t messageKind;
    int32_t closeCode;
    HaylenString code;
    HaylenString message;
    HaylenString protocol;
} HaylenPlatformWebSocketsEvent;

// The id of the type of `HaylenPlatformWebSocketsEvent`, the hash of `haylen.platform.WebSockets.Event`.
static const uint64_t HAYLEN_PLATFORM_WEB_SOCKETS_EVENT_TYPE = 0x40287905C39CE36FULL;

// What happened to a connection.
enum HaylenPlatformPeerConnectionsEventKind { HAYLEN_PLATFORM_PEER_CONNECTIONS_EVENT_KIND_SIGNAL = 0, HAYLEN_PLATFORM_PEER_CONNECTIONS_EVENT_KIND_OPENED = 1, HAYLEN_PLATFORM_PEER_CONNECTIONS_EVENT_KIND_RECEIVED = 2, HAYLEN_PLATFORM_PEER_CONNECTIONS_EVENT_KIND_MEASURED = 3, HAYLEN_PLATFORM_PEER_CONNECTIONS_EVENT_KIND_FAILED = 4, HAYLEN_PLATFORM_PEER_CONNECTIONS_EVENT_KIND_CLOSED = 5 };

// What happened to a connection, with what it carries.
typedef struct HaylenPlatformPeerConnectionsEvent {
    HaylenStruct header;
    uint32_t kind;
    uint32_t channel;
    HaylenBytes data;
    double roundTrip;
    HaylenString code;
    HaylenString message;
    HaylenString text;
} HaylenPlatformPeerConnectionsEvent;

// The id of the type of `HaylenPlatformPeerConnectionsEvent`, the hash of `haylen.platform.PeerConnections.Event`.
static const uint64_t HAYLEN_PLATFORM_PEER_CONNECTIONS_EVENT_TYPE = 0xFD5234671172867CULL;

// What happened to a connection.
enum HaylenPlatformWebTransportsEventKind { HAYLEN_PLATFORM_WEB_TRANSPORTS_EVENT_KIND_OPENED = 0, HAYLEN_PLATFORM_WEB_TRANSPORTS_EVENT_KIND_STREAM_OPENED = 1, HAYLEN_PLATFORM_WEB_TRANSPORTS_EVENT_KIND_RECEIVED = 2, HAYLEN_PLATFORM_WEB_TRANSPORTS_EVENT_KIND_FINISHED = 3, HAYLEN_PLATFORM_WEB_TRANSPORTS_EVENT_KIND_RESET = 4, HAYLEN_PLATFORM_WEB_TRANSPORTS_EVENT_KIND_STOPPED = 5, HAYLEN_PLATFORM_WEB_TRANSPORTS_EVENT_KIND_DATAGRAM = 6, HAYLEN_PLATFORM_WEB_TRANSPORTS_EVENT_KIND_MEASURED = 7, HAYLEN_PLATFORM_WEB_TRANSPORTS_EVENT_KIND_FAILED = 8, HAYLEN_PLATFORM_WEB_TRANSPORTS_EVENT_KIND_CLOSED = 9 };

// What happened to a connection, with what it carries.
typedef struct HaylenPlatformWebTransportsEvent {
    HaylenStruct header;
    uint32_t kind;
    int64_t stream;
    bool bidirectional;
    uint32_t closeCode;
    HaylenBytes data;
    uint32_t maxDatagramSize;
    double roundTrip;
    HaylenString code;
    HaylenString message;
} HaylenPlatformWebTransportsEvent;

// The id of the type of `HaylenPlatformWebTransportsEvent`, the hash of `haylen.platform.WebTransports.Event`.
static const uint64_t HAYLEN_PLATFORM_WEB_TRANSPORTS_EVENT_TYPE = 0xB7508AD97F3EB191ULL;

// A header that the request of a session carries, such as an authorization.
typedef struct HaylenPlatformWebTransportsHeader {
    HaylenStruct header;
    HaylenString name;
    HaylenString value;
} HaylenPlatformWebTransportsHeader;

// The id of the type of `HaylenPlatformWebTransportsHeader`, the hash of `haylen.platform.WebTransports.Header`.
static const uint64_t HAYLEN_PLATFORM_WEB_TRANSPORTS_HEADER_TYPE = 0x47FBB3C5022F7672ULL;

// The session to open.
typedef struct HaylenPlatformWebTransportsRequest {
    HaylenStruct header;
    HaylenString url;
    const HaylenPlatformWebTransportsHeader* headers;
    size_t headersCount;
    const HaylenString* serverCertificateHashes;
    size_t serverCertificateHashesCount;
    float keepAlive;
} HaylenPlatformWebTransportsRequest;

// The id of the type of `HaylenPlatformWebTransportsRequest`, the hash of `haylen.platform.WebTransports.Request`.
static const uint64_t HAYLEN_PLATFORM_WEB_TRANSPORTS_REQUEST_TYPE = 0x07624EC08DCF379CULL;

// How the platform shows a view among the content of the GUI.
enum HaylenPlatformNativeViewsMode { HAYLEN_PLATFORM_NATIVE_VIEWS_MODE_LAYERED = 0, HAYLEN_PLATFORM_NATIVE_VIEWS_MODE_TEXTURE = 1, HAYLEN_PLATFORM_NATIVE_VIEWS_MODE_STREAM = 2 };

// Who takes the pointer over a view.
enum HaylenPlatformNativeViewsInteraction { HAYLEN_PLATFORM_NATIVE_VIEWS_INTERACTION_COOPERATIVE = 0, HAYLEN_PLATFORM_NATIVE_VIEWS_INTERACTION_NATIVE_FIRST = 1, HAYLEN_PLATFORM_NATIVE_VIEWS_INTERACTION_NONE = 2 };

// How the platform stacks the native views of the window with the content of the GUI.
enum HaylenPlatformNativeViewsStacking { HAYLEN_PLATFORM_NATIVE_VIEWS_STACKING_OVERLAYS = 0, HAYLEN_PLATFORM_NATIVE_VIEWS_STACKING_ABOVE = 1, HAYLEN_PLATFORM_NATIVE_VIEWS_STACKING_CUTOUTS = 2 };

// What a view tells the engine.
enum HaylenPlatformNativeViewsEventKind { HAYLEN_PLATFORM_NATIVE_VIEWS_EVENT_KIND_READY = 0, HAYLEN_PLATFORM_NATIVE_VIEWS_EVENT_KIND_FAILED = 1, HAYLEN_PLATFORM_NATIVE_VIEWS_EVENT_KIND_PREFERRED_SIZE = 2, HAYLEN_PLATFORM_NATIVE_VIEWS_EVENT_KIND_FOCUSED = 3, HAYLEN_PLATFORM_NATIVE_VIEWS_EVENT_KIND_BLURRED = 4, HAYLEN_PLATFORM_NATIVE_VIEWS_EVENT_KIND_FOCUS_NEXT = 5, HAYLEN_PLATFORM_NATIVE_VIEWS_EVENT_KIND_FOCUS_PREVIOUS = 6, HAYLEN_PLATFORM_NATIVE_VIEWS_EVENT_KIND_PLUGIN = 7 };

// What a node asks the platform to show.
typedef struct HaylenPlatformNativeViewsOptions {
    HaylenStruct header;
    uint64_t id;
    HaylenString plugin;
    HaylenString view;
    HaylenString params;
    uint32_t mode;
    uint32_t interaction;
    bool focusable;
    uint32_t output;
} HaylenPlatformNativeViewsOptions;

// The id of the type of `HaylenPlatformNativeViewsOptions`, the hash of `haylen.platform.NativeViews.Options`.
static const uint64_t HAYLEN_PLATFORM_NATIVE_VIEWS_OPTIONS_TYPE = 0x836BBCDA324E7894ULL;

// What a view tells the engine, with what it carries.
typedef struct HaylenPlatformNativeViewsEvent {
    HaylenStruct header;
    uint32_t kind;
    HaylenVec2 size;
    HaylenString name;
    HaylenString data;
    HaylenString code;
    HaylenString message;
} HaylenPlatformNativeViewsEvent;

// The id of the type of `HaylenPlatformNativeViewsEvent`, the hash of `haylen.platform.NativeViews.Event`.
static const uint64_t HAYLEN_PLATFORM_NATIVE_VIEWS_EVENT_TYPE = 0x462E3875F54CB856ULL;

// What the screen shows.
typedef struct HaylenPlatformTurnScreenRequest {
    HaylenStruct header;
    uint32_t orientation;
    HaylenColor background;
    HaylenColor darkBackground;
} HaylenPlatformTurnScreenRequest;

// The id of the type of `HaylenPlatformTurnScreenRequest`, the hash of `haylen.platform.TurnScreen.Request`.
static const uint64_t HAYLEN_PLATFORM_TURN_SCREEN_REQUEST_TYPE = 0x14697359E56452A9ULL;

// A request of fullscreen on or off, at the mode that the desktop runs in.
typedef struct HaylenPlatformWindowRequestsFullscreenRequest {
    HaylenStruct header;
    HaylenOwner owner;
    bool fullscreen;
} HaylenPlatformWindowRequestsFullscreenRequest;

// The id of the type of `HaylenPlatformWindowRequestsFullscreenRequest`, the hash of `haylen.platform.WindowRequests.FullscreenRequest`.
static const uint64_t HAYLEN_PLATFORM_WINDOW_REQUESTS_FULLSCREEN_REQUEST_TYPE = 0x7766C76A2E3ABF2BULL;

// A request of a mode of the mouse.
typedef struct HaylenPlatformWindowRequestsMouseModeRequest {
    HaylenStruct header;
    HaylenOwner owner;
    uint32_t mode;
    bool raw;
} HaylenPlatformWindowRequestsMouseModeRequest;

// The id of the type of `HaylenPlatformWindowRequestsMouseModeRequest`, the hash of `haylen.platform.WindowRequests.MouseModeRequest`.
static const uint64_t HAYLEN_PLATFORM_WINDOW_REQUESTS_MOUSE_MODE_REQUEST_TYPE = 0x5D171919797E3C96ULL;

// A request of the cursor over the window.
typedef struct HaylenPlatformWindowRequestsCursorRequest {
    HaylenStruct header;
    HaylenOwner owner;
    uint32_t cursor;
} HaylenPlatformWindowRequestsCursorRequest;

// The id of the type of `HaylenPlatformWindowRequestsCursorRequest`, the hash of `haylen.platform.WindowRequests.CursorRequest`.
static const uint64_t HAYLEN_PLATFORM_WINDOW_REQUESTS_CURSOR_REQUEST_TYPE = 0x126919A187929F7AULL;

// A request of a lock of the orientation of the screen.
typedef struct HaylenPlatformWindowRequestsOrientationLockRequest {
    HaylenStruct header;
    HaylenOwner owner;
    uint32_t orientation;
} HaylenPlatformWindowRequestsOrientationLockRequest;

// The id of the type of `HaylenPlatformWindowRequestsOrientationLockRequest`, the hash of `haylen.platform.WindowRequests.OrientationLockRequest`.
static const uint64_t HAYLEN_PLATFORM_WINDOW_REQUESTS_ORIENTATION_LOCK_REQUEST_TYPE = 0xB7DCF46FCB82D175ULL;

// A request of how the status bar shows.
typedef struct HaylenPlatformWindowRequestsStatusBarRequest {
    HaylenStruct header;
    HaylenOwner owner;
    uint32_t statusBar;
} HaylenPlatformWindowRequestsStatusBarRequest;

// The id of the type of `HaylenPlatformWindowRequestsStatusBarRequest`, the hash of `haylen.platform.WindowRequests.StatusBarRequest`.
static const uint64_t HAYLEN_PLATFORM_WINDOW_REQUESTS_STATUS_BAR_REQUEST_TYPE = 0x26DE92B7C7A8C62BULL;

// A request of whether the navigation bar shows.
typedef struct HaylenPlatformWindowRequestsNavigationBarRequest {
    HaylenStruct header;
    HaylenOwner owner;
    bool visible;
} HaylenPlatformWindowRequestsNavigationBarRequest;

// The id of the type of `HaylenPlatformWindowRequestsNavigationBarRequest`, the hash of `haylen.platform.WindowRequests.NavigationBarRequest`.
static const uint64_t HAYLEN_PLATFORM_WINDOW_REQUESTS_NAVIGATION_BAR_REQUEST_TYPE = 0xE5768979C32EC243ULL;

// A request that keeps the screen on and its saver away while the app shows.
typedef struct HaylenPlatformWindowRequestsKeepScreenOnRequest {
    HaylenStruct header;
    HaylenOwner owner;
} HaylenPlatformWindowRequestsKeepScreenOnRequest;

// The id of the type of `HaylenPlatformWindowRequestsKeepScreenOnRequest`, the hash of `haylen.platform.WindowRequests.KeepScreenOnRequest`.
static const uint64_t HAYLEN_PLATFORM_WINDOW_REQUESTS_KEEP_SCREEN_ON_REQUEST_TYPE = 0xDE3C323F81593974ULL;

// A request of a frame rate.
typedef struct HaylenPlatformWindowRequestsFrameRateRequest {
    HaylenStruct header;
    HaylenOwner owner;
    int32_t framesPerSecond;
} HaylenPlatformWindowRequestsFrameRateRequest;

// The id of the type of `HaylenPlatformWindowRequestsFrameRateRequest`, the hash of `haylen.platform.WindowRequests.FrameRateRequest`.
static const uint64_t HAYLEN_PLATFORM_WINDOW_REQUESTS_FRAME_RATE_REQUEST_TYPE = 0xFFBA4B5D6703C83BULL;

// A face of a font of the system.
typedef struct HaylenPlatformSystemFontsFace {
    HaylenStruct header;
    HaylenString name;
    HaylenString file;
    uint32_t index;
} HaylenPlatformSystemFontsFace;

// The id of the type of `HaylenPlatformSystemFontsFace`, the hash of `haylen.platform.SystemFonts.Face`.
static const uint64_t HAYLEN_PLATFORM_SYSTEM_FONTS_FACE_TYPE = 0xC5AFCC93430EFFE1ULL;

// The operating system, where `port` is the system of the platform of a port of the engine, which the name of the platform tells apart.
enum HaylenPlatformSystemOs { HAYLEN_PLATFORM_SYSTEM_OS_MAC_OS = 0, HAYLEN_PLATFORM_SYSTEM_OS_WINDOWS = 1, HAYLEN_PLATFORM_SYSTEM_OS_LINUX = 2, HAYLEN_PLATFORM_SYSTEM_OS_IOS = 3, HAYLEN_PLATFORM_SYSTEM_OS_IPAD_OS = 4, HAYLEN_PLATFORM_SYSTEM_OS_TV_OS = 5, HAYLEN_PLATFORM_SYSTEM_OS_VISION_OS = 6, HAYLEN_PLATFORM_SYSTEM_OS_ANDROID = 7, HAYLEN_PLATFORM_SYSTEM_OS_WEB = 8, HAYLEN_PLATFORM_SYSTEM_OS_PORT = 9 };

// What kind of device runs the app.
enum HaylenPlatformSystemDeviceKind { HAYLEN_PLATFORM_SYSTEM_DEVICE_KIND_DESKTOP = 0, HAYLEN_PLATFORM_SYSTEM_DEVICE_KIND_PHONE = 1, HAYLEN_PLATFORM_SYSTEM_DEVICE_KIND_TABLET = 2, HAYLEN_PLATFORM_SYSTEM_DEVICE_KIND_TV = 3, HAYLEN_PLATFORM_SYSTEM_DEVICE_KIND_WATCH = 4, HAYLEN_PLATFORM_SYSTEM_DEVICE_KIND_CAR = 5, HAYLEN_PLATFORM_SYSTEM_DEVICE_KIND_HEADSET = 6, HAYLEN_PLATFORM_SYSTEM_DEVICE_KIND_BROWSER = 7 };

// What the device and its operating system are. A text that the platform does not know stays empty and a number stays 0, so nothing is guessed.
typedef struct HaylenPlatformSystemInfo {
    HaylenStruct header;
    uint32_t os;
    HaylenString osVersion;
    HaylenString deviceModel;
    HaylenString manufacturer;
    uint32_t deviceKind;
    HaylenString cpuName;
    uint32_t cpuCores;
    uint64_t memoryBytes;
    float scrollFriction;
    float touchSlop;
    float minimumFlingSpeed;
    float maximumFlingSpeed;
    float touchTarget;
} HaylenPlatformSystemInfo;

// The id of the type of `HaylenPlatformSystemInfo`, the hash of `haylen.platform.System.Info`.
static const uint64_t HAYLEN_PLATFORM_SYSTEM_INFO_TYPE = 0x26E21081AA1EDF46ULL;

// Whether the system shows light or dark colors.
enum HaylenPlatformSystemStateTheme { HAYLEN_PLATFORM_SYSTEM_STATE_THEME_LIGHT = 0, HAYLEN_PLATFORM_SYSTEM_STATE_THEME_DARK = 1 };

// What the battery does.
enum HaylenPlatformSystemStateBatteryState { HAYLEN_PLATFORM_SYSTEM_STATE_BATTERY_STATE_UNKNOWN = 0, HAYLEN_PLATFORM_SYSTEM_STATE_BATTERY_STATE_CHARGING = 1, HAYLEN_PLATFORM_SYSTEM_STATE_BATTERY_STATE_DISCHARGING = 2, HAYLEN_PLATFORM_SYSTEM_STATE_BATTERY_STATE_FULL = 3, HAYLEN_PLATFORM_SYSTEM_STATE_BATTERY_STATE_NONE = 4 };

// Whether the person turned the power saving mode of the system on.
enum HaylenPlatformSystemStatePowerSaving { HAYLEN_PLATFORM_SYSTEM_STATE_POWER_SAVING_UNKNOWN = 0, HAYLEN_PLATFORM_SYSTEM_STATE_POWER_SAVING_OFF = 1, HAYLEN_PLATFORM_SYSTEM_STATE_POWER_SAVING_ON = 2 };

// How hot the device runs as the system judges it, where the system slows the device down to cool it.
enum HaylenPlatformSystemStateThermalState { HAYLEN_PLATFORM_SYSTEM_STATE_THERMAL_STATE_UNKNOWN = 0, HAYLEN_PLATFORM_SYSTEM_STATE_THERMAL_STATE_NOMINAL = 1, HAYLEN_PLATFORM_SYSTEM_STATE_THERMAL_STATE_FAIR = 2, HAYLEN_PLATFORM_SYSTEM_STATE_THERMAL_STATE_SERIOUS = 3, HAYLEN_PLATFORM_SYSTEM_STATE_THERMAL_STATE_CRITICAL = 4 };

// How short of memory the device runs.
enum HaylenPlatformSystemStateMemoryLevel { HAYLEN_PLATFORM_SYSTEM_STATE_MEMORY_LEVEL_WARNING = 0, HAYLEN_PLATFORM_SYSTEM_STATE_MEMORY_LEVEL_CRITICAL = 1 };

// A color that forced colors set, the order of the colors of `AccessibilitySettings.colors`.
enum HaylenPlatformSystemStateColorRole { HAYLEN_PLATFORM_SYSTEM_STATE_COLOR_ROLE_CANVAS = 0, HAYLEN_PLATFORM_SYSTEM_STATE_COLOR_ROLE_CANVAS_TEXT = 1, HAYLEN_PLATFORM_SYSTEM_STATE_COLOR_ROLE_LINK_TEXT = 2, HAYLEN_PLATFORM_SYSTEM_STATE_COLOR_ROLE_GRAY_TEXT = 3, HAYLEN_PLATFORM_SYSTEM_STATE_COLOR_ROLE_HIGHLIGHT = 4, HAYLEN_PLATFORM_SYSTEM_STATE_COLOR_ROLE_HIGHLIGHT_TEXT = 5, HAYLEN_PLATFORM_SYSTEM_STATE_COLOR_ROLE_BUTTON_FACE = 6, HAYLEN_PLATFORM_SYSTEM_STATE_COLOR_ROLE_BUTTON_TEXT = 7 };

// The battery of the device.
typedef struct HaylenPlatformSystemStateBattery {
    HaylenStruct header;
    uint32_t state;
    bool charging;
    bool hasLevel;
    float level;
} HaylenPlatformSystemStateBattery;

// The id of the type of `HaylenPlatformSystemStateBattery`, the hash of `haylen.platform.SystemState.Battery`.
static const uint64_t HAYLEN_PLATFORM_SYSTEM_STATE_BATTERY_TYPE = 0x1CC7A654F36417C6ULL;

// The languages the person prefers.
typedef struct HaylenPlatformSystemStateLanguages {
    HaylenStruct header;
    const HaylenString* tags;
    size_t tagsCount;
} HaylenPlatformSystemStateLanguages;

// The id of the type of `HaylenPlatformSystemStateLanguages`, the hash of `haylen.platform.SystemState.Languages`.
static const uint64_t HAYLEN_PLATFORM_SYSTEM_STATE_LANGUAGES_TYPE = 0x52E0F9525A771380ULL;

// The files that the person dragged over the window of the app and dropped together.
typedef struct HaylenPlatformSystemStateFileDrop {
    HaylenStruct header;
    const HaylenString* paths;
    size_t pathsCount;
    HaylenVec2 position;
} HaylenPlatformSystemStateFileDrop;

// The id of the type of `HaylenPlatformSystemStateFileDrop`, the hash of `haylen.platform.SystemState.FileDrop`.
static const uint64_t HAYLEN_PLATFORM_SYSTEM_STATE_FILE_DROP_TYPE = 0xC6ED128CE36D4D02ULL;

// The accessibility settings of the system, where a platform that has no such setting reports its default.
typedef struct HaylenPlatformSystemStateAccessibilitySettings {
    HaylenStruct header;
    float textScale;
    const float* textSizes;
    size_t textSizesCount;
    bool reducedMotion;
    bool highContrast;
    bool reducedTransparency;
    bool screenReader;
    const HaylenColor* colors;
    size_t colorsCount;
    float doubleClickInterval;
    float doubleTapInterval;
    float longPressDuration;
} HaylenPlatformSystemStateAccessibilitySettings;

// The id of the type of `HaylenPlatformSystemStateAccessibilitySettings`, the hash of `haylen.platform.SystemState.AccessibilitySettings`.
static const uint64_t HAYLEN_PLATFORM_SYSTEM_STATE_ACCESSIBILITY_SETTINGS_TYPE = 0x3A72EE6F6730CA6AULL;

// An action of the screen reader on an element of the tree that the service `Accessibility` took.
typedef struct HaylenPlatformSystemStateAccessibilityAction {
    HaylenStruct header;
    uint64_t element;
    uint32_t action;
    uint32_t selectionStart;
    uint32_t selectionEnd;
    HaylenString text;
} HaylenPlatformSystemStateAccessibilityAction;

// The id of the type of `HaylenPlatformSystemStateAccessibilityAction`, the hash of `haylen.platform.SystemState.AccessibilityAction`.
static const uint64_t HAYLEN_PLATFORM_SYSTEM_STATE_ACCESSIBILITY_ACTION_TYPE = 0x21C1CED2FFA8BF4DULL;

// Whether a display shows light or dark colors.
enum HaylenPlatformDisplaysAppearance { HAYLEN_PLATFORM_DISPLAYS_APPEARANCE_UNSPECIFIED = 0, HAYLEN_PLATFORM_DISPLAYS_APPEARANCE_LIGHT = 1, HAYLEN_PLATFORM_DISPLAYS_APPEARANCE_DARK = 2 };

// What the native handle of the surface of a display is.
enum HaylenPlatformDisplaysSurfaceKind { HAYLEN_PLATFORM_DISPLAYS_SURFACE_KIND_METAL_LAYER = 0, HAYLEN_PLATFORM_DISPLAYS_SURFACE_KIND_ANDROID_WINDOW = 1 };

// Whether a display shows the app now.
enum HaylenPlatformDisplaysPresence { HAYLEN_PLATFORM_DISPLAYS_PRESENCE_FOREGROUND = 0, HAYLEN_PLATFORM_DISPLAYS_PRESENCE_BACKGROUND = 1 };

// The kind of an input that a display received.
enum HaylenPlatformDisplaysInputKind { HAYLEN_PLATFORM_DISPLAYS_INPUT_KIND_SCROLL = 0, HAYLEN_PLATFORM_DISPLAYS_INPUT_KIND_KEY_DOWN = 1, HAYLEN_PLATFORM_DISPLAYS_INPUT_KIND_KEY_UP = 2 };

// The phase of the gesture that a precise scroll belongs to.
enum HaylenPlatformDisplaysScrollPhase { HAYLEN_PLATFORM_DISPLAYS_SCROLL_PHASE_NONE = 0, HAYLEN_PLATFORM_DISPLAYS_SCROLL_PHASE_BEGAN = 1, HAYLEN_PLATFORM_DISPLAYS_SCROLL_PHASE_CHANGED = 2, HAYLEN_PLATFORM_DISPLAYS_SCROLL_PHASE_ENDED = 3, HAYLEN_PLATFORM_DISPLAYS_SCROLL_PHASE_MOMENTUM = 4 };

// What a display tells, with the surface that the engine draws its output into.
typedef struct HaylenPlatformDisplaysDescription {
    HaylenStruct header;
    HaylenString id;
    HaylenString plugin;
    HaylenString name;
    HaylenRect bounds;
    HaylenRect workArea;
    float pixelDensity;
    float refreshRate;
    float headroom;
    uint32_t appearance;
    uint32_t surfaceKind;
    uint64_t surface;
} HaylenPlatformDisplaysDescription;

// The id of the type of `HaylenPlatformDisplaysDescription`, the hash of `haylen.platform.Displays.Description`.
static const uint64_t HAYLEN_PLATFORM_DISPLAYS_DESCRIPTION_TYPE = 0x3060402DFA6BD4BEULL;

// An input that a display received, which reaches the input of the engine with the id of the display.
typedef struct HaylenPlatformDisplaysInput {
    HaylenStruct header;
    uint32_t kind;
    HaylenVec2 position;
    HaylenVec2 scroll;
    bool precise;
    uint32_t phase;
    HaylenString key;
} HaylenPlatformDisplaysInput;

// The id of the type of `HaylenPlatformDisplaysInput`, the hash of `haylen.platform.Displays.Input`.
static const uint64_t HAYLEN_PLATFORM_DISPLAYS_INPUT_TYPE = 0xE95812F45E487F38ULL;

// What happened.
enum HaylenPlatformEventQueueType { HAYLEN_PLATFORM_EVENT_QUEUE_TYPE_KEY_DOWN = 0, HAYLEN_PLATFORM_EVENT_QUEUE_TYPE_KEY_UP = 1, HAYLEN_PLATFORM_EVENT_QUEUE_TYPE_CHARACTER = 2, HAYLEN_PLATFORM_EVENT_QUEUE_TYPE_MOUSE_DOWN = 3, HAYLEN_PLATFORM_EVENT_QUEUE_TYPE_MOUSE_UP = 4, HAYLEN_PLATFORM_EVENT_QUEUE_TYPE_MOUSE_MOVE = 5, HAYLEN_PLATFORM_EVENT_QUEUE_TYPE_MOUSE_SCROLL = 6, HAYLEN_PLATFORM_EVENT_QUEUE_TYPE_MOUSE_ENTER = 7, HAYLEN_PLATFORM_EVENT_QUEUE_TYPE_MOUSE_LEAVE = 8, HAYLEN_PLATFORM_EVENT_QUEUE_TYPE_TOUCH_BEGAN = 9, HAYLEN_PLATFORM_EVENT_QUEUE_TYPE_TOUCH_MOVED = 10, HAYLEN_PLATFORM_EVENT_QUEUE_TYPE_TOUCH_ENDED = 11, HAYLEN_PLATFORM_EVENT_QUEUE_TYPE_TOUCH_CANCELLED = 12, HAYLEN_PLATFORM_EVENT_QUEUE_TYPE_RESIZED = 13, HAYLEN_PLATFORM_EVENT_QUEUE_TYPE_SUSPENDED = 14, HAYLEN_PLATFORM_EVENT_QUEUE_TYPE_RESUMED = 15, HAYLEN_PLATFORM_EVENT_QUEUE_TYPE_FOCUS_GAINED = 16, HAYLEN_PLATFORM_EVENT_QUEUE_TYPE_FOCUS_LOST = 17, HAYLEN_PLATFORM_EVENT_QUEUE_TYPE_QUIT_REQUESTED = 18, HAYLEN_PLATFORM_EVENT_QUEUE_TYPE_LOW_MEMORY = 19, HAYLEN_PLATFORM_EVENT_QUEUE_TYPE_TEXT_EDITED = 20, HAYLEN_PLATFORM_EVENT_QUEUE_TYPE_TEXT_ACTION = 21, HAYLEN_PLATFORM_EVENT_QUEUE_TYPE_KEYBOARD_CHANGED = 22, HAYLEN_PLATFORM_EVENT_QUEUE_TYPE_NETWORK_CHANGED = 23, HAYLEN_PLATFORM_EVENT_QUEUE_TYPE_INTERRUPTION_BEGAN = 24, HAYLEN_PLATFORM_EVENT_QUEUE_TYPE_INTERRUPTION_ENDED = 25, HAYLEN_PLATFORM_EVENT_QUEUE_TYPE_WINDOW_MOVED = 26, HAYLEN_PLATFORM_EVENT_QUEUE_TYPE_DISPLAYS_CHANGED = 27, HAYLEN_PLATFORM_EVENT_QUEUE_TYPE_OUTPUT_CHANGED = 28, HAYLEN_PLATFORM_EVENT_QUEUE_TYPE_AUDIO_SERVICES_RESET = 29, HAYLEN_PLATFORM_EVENT_QUEUE_TYPE_WINDOW_ATTACHED = 30, HAYLEN_PLATFORM_EVENT_QUEUE_TYPE_WINDOW_DETACHED = 31, HAYLEN_PLATFORM_EVENT_QUEUE_TYPE_TEXT_COMMAND = 32, HAYLEN_PLATFORM_EVENT_QUEUE_TYPE_TEXT_AUTOFILLED = 33, HAYLEN_PLATFORM_EVENT_QUEUE_TYPE_ROTARY = 34 };

// A button of the mouse.
enum HaylenPlatformEventQueueMouseButton { HAYLEN_PLATFORM_EVENT_QUEUE_MOUSE_BUTTON_LEFT = 0, HAYLEN_PLATFORM_EVENT_QUEUE_MOUSE_BUTTON_RIGHT = 1, HAYLEN_PLATFORM_EVENT_QUEUE_MOUSE_BUTTON_MIDDLE = 2, HAYLEN_PLATFORM_EVENT_QUEUE_MOUSE_BUTTON_BACK = 3, HAYLEN_PLATFORM_EVENT_QUEUE_MOUSE_BUTTON_FORWARD = 4 };

// What the person asked for with a key of a native text field or by closing its keyboard.
enum HaylenPlatformEventQueueTextAction { HAYLEN_PLATFORM_EVENT_QUEUE_TEXT_ACTION_SUBMIT = 0, HAYLEN_PLATFORM_EVENT_QUEUE_TEXT_ACTION_NEXT = 1, HAYLEN_PLATFORM_EVENT_QUEUE_TEXT_ACTION_CANCEL = 2, HAYLEN_PLATFORM_EVENT_QUEUE_TEXT_ACTION_DISMISSED = 3, HAYLEN_PLATFORM_EVENT_QUEUE_TEXT_ACTION_PREVIOUS_CHOICE = 4, HAYLEN_PLATFORM_EVENT_QUEUE_TEXT_ACTION_NEXT_CHOICE = 5, HAYLEN_PLATFORM_EVENT_QUEUE_TEXT_ACTION_CHOOSE = 6, HAYLEN_PLATFORM_EVENT_QUEUE_TEXT_ACTION_MOVE_ROW_UP = 7, HAYLEN_PLATFORM_EVENT_QUEUE_TEXT_ACTION_MOVE_ROW_DOWN = 8, HAYLEN_PLATFORM_EVENT_QUEUE_TEXT_ACTION_MOVE_ROW_LEFT = 9, HAYLEN_PLATFORM_EVENT_QUEUE_TEXT_ACTION_MOVE_ROW_RIGHT = 10, HAYLEN_PLATFORM_EVENT_QUEUE_TEXT_ACTION_MOVE_ROW_START = 11, HAYLEN_PLATFORM_EVENT_QUEUE_TEXT_ACTION_MOVE_ROW_END = 12, HAYLEN_PLATFORM_EVENT_QUEUE_TEXT_ACTION_MOVE_PAGE_UP = 13, HAYLEN_PLATFORM_EVENT_QUEUE_TEXT_ACTION_MOVE_PAGE_DOWN = 14, HAYLEN_PLATFORM_EVENT_QUEUE_TEXT_ACTION_EXTEND_ROW_UP = 15, HAYLEN_PLATFORM_EVENT_QUEUE_TEXT_ACTION_EXTEND_ROW_DOWN = 16, HAYLEN_PLATFORM_EVENT_QUEUE_TEXT_ACTION_EXTEND_ROW_LEFT = 17, HAYLEN_PLATFORM_EVENT_QUEUE_TEXT_ACTION_EXTEND_ROW_RIGHT = 18, HAYLEN_PLATFORM_EVENT_QUEUE_TEXT_ACTION_EXTEND_ROW_START = 19, HAYLEN_PLATFORM_EVENT_QUEUE_TEXT_ACTION_EXTEND_ROW_END = 20, HAYLEN_PLATFORM_EVENT_QUEUE_TEXT_ACTION_EXTEND_PAGE_UP = 21, HAYLEN_PLATFORM_EVENT_QUEUE_TEXT_ACTION_EXTEND_PAGE_DOWN = 22, HAYLEN_PLATFORM_EVENT_QUEUE_TEXT_ACTION_PREVIOUS = 23, HAYLEN_PLATFORM_EVENT_QUEUE_TEXT_ACTION_UNDO = 24, HAYLEN_PLATFORM_EVENT_QUEUE_TEXT_ACTION_REDO = 25 };

// What a pen reports besides its place, which a platform or a pen that does not report a value leaves at rest.
typedef struct HaylenPlatformEventQueuePen {
    HaylenStruct header;
    float pressure;
    HaylenVec2 tilt;
    float rotation;
} HaylenPlatformEventQueuePen;

// The id of the type of `HaylenPlatformEventQueuePen`, the hash of `haylen.platform.EventQueue.Pen`.
static const uint64_t HAYLEN_PLATFORM_EVENT_QUEUE_PEN_TYPE = 0xC7E18C36DEF4543BULL;

// A finger on the screen, or a pen that touches it.
typedef struct HaylenPlatformEventQueueTouchPoint {
    HaylenStruct header;
    uint64_t id;
    HaylenVec2 position;
    bool changed;
    bool fromPen;
    HaylenPlatformEventQueuePen pen;
} HaylenPlatformEventQueueTouchPoint;

// The id of the type of `HaylenPlatformEventQueueTouchPoint`, the hash of `haylen.platform.EventQueue.TouchPoint`.
static const uint64_t HAYLEN_PLATFORM_EVENT_QUEUE_TOUCH_POINT_TYPE = 0x3EA4307DCE547FD7ULL;

// An event, whose fields beyond `type` carry what its type tells.
typedef struct HaylenPlatformEventQueueEvent {
    HaylenStruct header;
    uint32_t type;
    HaylenString key;
    bool repeat;
    bool typedOnScreen;
    bool fromBackButton;
    bool shift;
    bool control;
    bool alt;
    bool super;
    uint32_t character;
    uint32_t mouseButton;
    bool fromTouch;
    bool fromPen;
    HaylenPlatformEventQueuePen pen;
    HaylenVec2 position;
    HaylenVec2 delta;
    HaylenVec2 rawDelta;
    HaylenVec2 scroll;
    bool preciseScroll;
    uint32_t scrollPhase;
    float rotation;
    const HaylenPlatformEventQueueTouchPoint* touches;
    size_t touchesCount;
    uint64_t field;
    uint64_t revision;
    HaylenString text;
    int32_t selectionStart;
    int32_t selectionEnd;
    bool composing;
    int32_t compositionStart;
    int32_t compositionEnd;
    uint32_t textAction;
    uint32_t textCommand;
    HaylenRect keyboardFrame;
    bool online;
    uint32_t memoryLevel;
    uint32_t output;
    HaylenString display;
} HaylenPlatformEventQueueEvent;

// The id of the type of `HaylenPlatformEventQueueEvent`, the hash of `haylen.platform.EventQueue.Event`.
static const uint64_t HAYLEN_PLATFORM_EVENT_QUEUE_EVENT_TYPE = 0x3D495386AF6F8050ULL;

// Whether headphones play the output.
enum HaylenPlatformAudioRouteHeadphones { HAYLEN_PLATFORM_AUDIO_ROUTE_HEADPHONES_UNKNOWN = 0, HAYLEN_PLATFORM_AUDIO_ROUTE_HEADPHONES_CONNECTED = 1, HAYLEN_PLATFORM_AUDIO_ROUTE_HEADPHONES_DISCONNECTED = 2 };

// How the sound of the app shares the speakers with the sound of other apps.
enum HaylenPlatformAudioSessionCategory { HAYLEN_PLATFORM_AUDIO_SESSION_CATEGORY_AMBIENT = 0, HAYLEN_PLATFORM_AUDIO_SESSION_CATEGORY_SOLO_AMBIENT = 1, HAYLEN_PLATFORM_AUDIO_SESSION_CATEGORY_PLAYBACK = 2 };

// The session that the requests of the app combine into.
typedef struct HaylenPlatformAudioSessionState {
    HaylenStruct header;
    bool active;
    uint32_t category;
    bool record;
    bool voice;
    bool mixWithOthers;
} HaylenPlatformAudioSessionState;

// The id of the type of `HaylenPlatformAudioSessionState`, the hash of `haylen.platform.AudioSession.State`.
static const uint64_t HAYLEN_PLATFORM_AUDIO_SESSION_STATE_TYPE = 0x6C0DCEE99056AD60ULL;

// The plugins whose native part the platform loaded.
typedef struct HaylenPlatformNativeCallsPlugins {
    HaylenStruct header;
    const HaylenString* ids;
    size_t idsCount;
} HaylenPlatformNativeCallsPlugins;

// The id of the type of `HaylenPlatformNativeCallsPlugins`, the hash of `haylen.platform.NativeCalls.Plugins`.
static const uint64_t HAYLEN_PLATFORM_NATIVE_CALLS_PLUGINS_TYPE = 0x5E37548AF58B6CE9ULL;

// A call of an app to the native part of a plugin.
typedef struct HaylenPlatformNativeCallsCall {
    HaylenStruct header;
    uint64_t id;
    HaylenString method;
    HaylenString params;
    const HaylenBytes* buffers;
    size_t buffersCount;
    varn_dataview* const* views;
    size_t viewsCount;
} HaylenPlatformNativeCallsCall;

// The id of the type of `HaylenPlatformNativeCallsCall`, the hash of `haylen.platform.NativeCalls.Call`.
static const uint64_t HAYLEN_PLATFORM_NATIVE_CALLS_CALL_TYPE = 0x17EDC1A472C4079BULL;

// The screen of a plugin that the app asks the platform to open. The platform keeps the id, the plugin, the screen and the state where they survive the end of the process, so a result that arrives after the app started again still reaches it with the state.
typedef struct HaylenPlatformScreensRequest {
    HaylenStruct header;
    uint64_t id;
    HaylenString plugin;
    HaylenString screen;
    HaylenString params;
    const HaylenBytes* buffers;
    size_t buffersCount;
    varn_dataview* const* views;
    size_t viewsCount;
    HaylenString state;
    bool opaque;
} HaylenPlatformScreensRequest;

// The id of the type of `HaylenPlatformScreensRequest`, the hash of `haylen.platform.Screens.Request`.
static const uint64_t HAYLEN_PLATFORM_SCREENS_REQUEST_TYPE = 0x91D2719CACCCBD69ULL;

// The answer to a call or the end of a screen.
typedef struct HaylenPlatformNativeRepliesReply {
    HaylenStruct header;
    uint64_t id;
    bool ok;
    HaylenString value;
    const HaylenBytes* buffers;
    size_t buffersCount;
} HaylenPlatformNativeRepliesReply;

// The id of the type of `HaylenPlatformNativeRepliesReply`, the hash of `haylen.platform.NativeReplies.Reply`.
static const uint64_t HAYLEN_PLATFORM_NATIVE_REPLIES_REPLY_TYPE = 0xED72C9090D6AD7B4ULL;

// An event of a plugin for the app.
typedef struct HaylenPlatformNativeRepliesEvent {
    HaylenStruct header;
    HaylenString name;
    HaylenString payload;
    const HaylenBytes* buffers;
    size_t buffersCount;
    bool retain;
    bool batched;
    bool keep;
} HaylenPlatformNativeRepliesEvent;

// The id of the type of `HaylenPlatformNativeRepliesEvent`, the hash of `haylen.platform.NativeReplies.Event`.
static const uint64_t HAYLEN_PLATFORM_NATIVE_REPLIES_EVENT_TYPE = 0x794D4770C1EBC678ULL;

// The end of a screen that the platform kept across the end of the process.
typedef struct HaylenPlatformNativeRepliesRestored {
    HaylenStruct header;
    HaylenString plugin;
    HaylenString screen;
    HaylenString state;
    bool ok;
    HaylenString value;
    const HaylenBytes* buffers;
    size_t buffersCount;
} HaylenPlatformNativeRepliesRestored;

// The id of the type of `HaylenPlatformNativeRepliesRestored`, the hash of `haylen.platform.NativeReplies.Restored`.
static const uint64_t HAYLEN_PLATFORM_NATIVE_REPLIES_RESTORED_TYPE = 0x5CEA6ACE6605C0E2ULL;

// A call to a method of a plugin.
typedef struct HaylenPlatformBridgeCall {
    HaylenStruct header;
    HaylenString method;
    HaylenString params;
    const HaylenBytes* buffers;
    size_t buffersCount;
    double timeout;
    HaylenOwner owner;
} HaylenPlatformBridgeCall;

// The id of the type of `HaylenPlatformBridgeCall`, the hash of `haylen.platform.Bridge.Call`.
static const uint64_t HAYLEN_PLATFORM_BRIDGE_CALL_TYPE = 0x374657645D96957EULL;

// A screen of a plugin that shows over the app until it ends with one result, such as a paywall or a sign-in flow.
typedef struct HaylenPlatformBridgeScreen {
    HaylenStruct header;
    HaylenString plugin;
    HaylenString screen;
    HaylenString params;
    const HaylenBytes* buffers;
    size_t buffersCount;
    HaylenString state;
    bool translucent;
    double timeout;
    HaylenOwner owner;
} HaylenPlatformBridgeScreen;

// The id of the type of `HaylenPlatformBridgeScreen`, the hash of `haylen.platform.Bridge.Screen`.
static const uint64_t HAYLEN_PLATFORM_BRIDGE_SCREEN_TYPE = 0xC77CC574E947DA86ULL;

// How a call or a screen ended, valid while the callback runs.
typedef struct HaylenPlatformBridgeAnswer {
    HaylenStruct header;
    bool ok;
    HaylenString value;
    const HaylenBytes* buffers;
    size_t buffersCount;
    varn_dataview* const* views;
    size_t viewsCount;
} HaylenPlatformBridgeAnswer;

// The id of the type of `HaylenPlatformBridgeAnswer`, the hash of `haylen.platform.Bridge.Answer`.
static const uint64_t HAYLEN_PLATFORM_BRIDGE_ANSWER_TYPE = 0x3D19EA35F0E347FCULL;

// An event of a plugin, valid while the listener runs.
typedef struct HaylenPlatformBridgeEvent {
    HaylenStruct header;
    HaylenString payload;
    const HaylenBytes* buffers;
    size_t buffersCount;
    varn_dataview* const* views;
    size_t viewsCount;
} HaylenPlatformBridgeEvent;

// The id of the type of `HaylenPlatformBridgeEvent`, the hash of `haylen.platform.Bridge.Event`.
static const uint64_t HAYLEN_PLATFORM_BRIDGE_EVENT_TYPE = 0xB4276DDC332C6F76ULL;

// Whether an embedded app runs.
enum HaylenPlatformEmbeddedAppsStatus { HAYLEN_PLATFORM_EMBEDDED_APPS_STATUS_STOPPED = 0, HAYLEN_PLATFORM_EMBEDDED_APPS_STATUS_RUNNING = 1, HAYLEN_PLATFORM_EMBEDDED_APPS_STATUS_PAUSED = 2 };

// Whether the console of an embedded app takes lines.
enum HaylenPlatformEmbeddedAppsConsole { HAYLEN_PLATFORM_EMBEDDED_APPS_CONSOLE_AUTO = 0, HAYLEN_PLATFORM_EMBEDDED_APPS_CONSOLE_ON = 1, HAYLEN_PLATFORM_EMBEDDED_APPS_CONSOLE_OFF = 2 };

// What an embedded app tells this app.
enum HaylenPlatformEmbeddedAppsEventKind { HAYLEN_PLATFORM_EMBEDDED_APPS_EVENT_KIND_STATUS = 0, HAYLEN_PLATFORM_EMBEDDED_APPS_EVENT_KIND_LOG = 1, HAYLEN_PLATFORM_EMBEDDED_APPS_EVENT_KIND_ERROR = 2, HAYLEN_PLATFORM_EMBEDDED_APPS_EVENT_KIND_MESSAGE = 3, HAYLEN_PLATFORM_EMBEDDED_APPS_EVENT_KIND_WINDOW = 4, HAYLEN_PLATFORM_EMBEDDED_APPS_EVENT_KIND_QUIT = 5 };

// The surface that an embedded app draws into and sees as its window.
typedef struct HaylenPlatformEmbeddedAppsSurface {
    HaylenStruct header;
    HaylenVec2 size;
    float pixelDensity;
    HaylenPlatformEdgeInsets safeArea;
} HaylenPlatformEmbeddedAppsSurface;

// The id of the type of `HaylenPlatformEmbeddedAppsSurface`, the hash of `haylen.platform.EmbeddedApps.Surface`.
static const uint64_t HAYLEN_PLATFORM_EMBEDDED_APPS_SURFACE_TYPE = 0x97ECBBB7EBF4C04AULL;

// How an embedded app runs.
typedef struct HaylenPlatformEmbeddedAppsOptions {
    HaylenStruct header;
    HaylenString path;
    HaylenObject package;
    HaylenString location;
    HaylenPlatformEmbeddedAppsSurface surface;
    const HaylenString* arguments;
    size_t argumentsCount;
    bool nativeAccess;
    double executionBudget;
    uint64_t memoryBudget;
    HaylenString bus;
    HaylenString developmentServer;
    uint32_t console;
} HaylenPlatformEmbeddedAppsOptions;

// The id of the type of `HaylenPlatformEmbeddedAppsOptions`, the hash of `haylen.platform.EmbeddedApps.Options`.
static const uint64_t HAYLEN_PLATFORM_EMBEDDED_APPS_OPTIONS_TYPE = 0x835B64830527D72BULL;

// What an embedded app tells this app, whose fields beyond `kind` carry what the kind tells. Its texts are valid while the listener runs.
typedef struct HaylenPlatformEmbeddedAppsEvent {
    HaylenStruct header;
    uint32_t kind;
    HaylenString text;
    uint32_t level;
    HaylenString code;
    HaylenString message;
    HaylenString phase;
    HaylenString file;
    uint32_t line;
    HaylenString traceback;
    HaylenString name;
    HaylenString data;
} HaylenPlatformEmbeddedAppsEvent;

// The id of the type of `HaylenPlatformEmbeddedAppsEvent`, the hash of `haylen.platform.EmbeddedApps.Event`.
static const uint64_t HAYLEN_PLATFORM_EMBEDDED_APPS_EVENT_TYPE = 0x89B4388F5EDB5BEDULL;

// What an embedded app is now. Its texts are valid until the next call.
typedef struct HaylenPlatformEmbeddedAppsState {
    HaylenStruct header;
    uint32_t status;
    uint64_t id;
    HaylenPlatformEmbeddedAppsSurface surface;
    bool focused;
    uint32_t exitStatus;
    HaylenString title;
    bool fullscreen;
    uint32_t cursor;
    uint32_t mouseMode;
    uint32_t orientation;
} HaylenPlatformEmbeddedAppsState;

// The id of the type of `HaylenPlatformEmbeddedAppsState`, the hash of `haylen.platform.EmbeddedApps.State`.
static const uint64_t HAYLEN_PLATFORM_EMBEDDED_APPS_STATE_TYPE = 0x0B90EE8AE7A32DE0ULL;

// A message of the app around this one, valid while the listener runs.
typedef struct HaylenPlatformHostAppMessage {
    HaylenStruct header;
    HaylenString name;
    HaylenString data;
} HaylenPlatformHostAppMessage;

// The id of the type of `HaylenPlatformHostAppMessage`, the hash of `haylen.platform.HostApp.Message`.
static const uint64_t HAYLEN_PLATFORM_HOST_APP_MESSAGE_TYPE = 0x349BEF3792C0D3BBULL;

// The pixel formats of video streams, four bytes per pixel.
enum HaylenPlatformStreamsPixelFormat { HAYLEN_PLATFORM_STREAMS_PIXEL_FORMAT_RGBA8 = 0, HAYLEN_PLATFORM_STREAMS_PIXEL_FORMAT_BGRA8 = 1 };

// The sample formats of audio streams.
enum HaylenPlatformStreamsSampleFormat { HAYLEN_PLATFORM_STREAMS_SAMPLE_FORMAT_FLOAT32 = 0, HAYLEN_PLATFORM_STREAMS_SAMPLE_FORMAT_INT16 = 1 };

// The video stream to open.
typedef struct HaylenPlatformStreamsVideoOptions {
    HaylenStruct header;
    HaylenString plugin;
    HaylenString name;
    uint32_t format;
    uint32_t width;
    uint32_t height;
} HaylenPlatformStreamsVideoOptions;

// The id of the type of `HaylenPlatformStreamsVideoOptions`, the hash of `haylen.platform.Streams.VideoOptions`.
static const uint64_t HAYLEN_PLATFORM_STREAMS_VIDEO_OPTIONS_TYPE = 0x288DB58F8E27259BULL;

// The audio stream to open.
typedef struct HaylenPlatformStreamsAudioOptions {
    HaylenStruct header;
    HaylenString plugin;
    HaylenString name;
    uint32_t sampleRate;
    uint32_t channels;
    uint32_t format;
    uint32_t capacity;
} HaylenPlatformStreamsAudioOptions;

// The id of the type of `HaylenPlatformStreamsAudioOptions`, the hash of `haylen.platform.Streams.AudioOptions`.
static const uint64_t HAYLEN_PLATFORM_STREAMS_AUDIO_OPTIONS_TYPE = 0x6E75C2E0F52083B0ULL;

// A mode that a display can run in for exclusive fullscreen, in pixels.
typedef struct HaylenPlatformSystemDisplaysMode {
    HaylenStruct header;
    uint32_t width;
    uint32_t height;
    float refreshRate;
    float pixelDensity;
} HaylenPlatformSystemDisplaysMode;

// The id of the type of `HaylenPlatformSystemDisplaysMode`, the hash of `haylen.platform.SystemDisplays.Mode`.
static const uint64_t HAYLEN_PLATFORM_SYSTEM_DISPLAYS_MODE_TYPE = 0x0ECF73A051D42E50ULL;

// A display of the device.
typedef struct HaylenPlatformSystemDisplaysDisplay {
    HaylenStruct header;
    HaylenString id;
    HaylenString name;
    HaylenRect bounds;
    HaylenRect workArea;
    float pixelDensity;
    float refreshRate;
    float headroom;
    bool primary;
    const HaylenPlatformSystemDisplaysMode* modes;
    size_t modesCount;
} HaylenPlatformSystemDisplaysDisplay;

// The id of the type of `HaylenPlatformSystemDisplaysDisplay`, the hash of `haylen.platform.SystemDisplays.Display`.
static const uint64_t HAYLEN_PLATFORM_SYSTEM_DISPLAYS_DISPLAY_TYPE = 0x242606BED4E1D47FULL;

// The displays of the device.
typedef struct HaylenPlatformSystemDisplaysList {
    HaylenStruct header;
    const HaylenPlatformSystemDisplaysDisplay* displays;
    size_t displaysCount;
} HaylenPlatformSystemDisplaysList;

// The id of the type of `HaylenPlatformSystemDisplaysList`, the hash of `haylen.platform.SystemDisplays.List`.
static const uint64_t HAYLEN_PLATFORM_SYSTEM_DISPLAYS_LIST_TYPE = 0x099C6EA69822DE5FULL;

// The shape of the screen as the person holds the device.
enum HaylenPlatformDeviceScreenOrientation { HAYLEN_PLATFORM_DEVICE_SCREEN_ORIENTATION_LANDSCAPE = 0, HAYLEN_PLATFORM_DEVICE_SCREEN_ORIENTATION_PORTRAIT = 1, HAYLEN_PLATFORM_DEVICE_SCREEN_ORIENTATION_ANY = 2 };

// How the status bar shows over the app.
enum HaylenPlatformDeviceScreenStatusBar { HAYLEN_PLATFORM_DEVICE_SCREEN_STATUS_BAR_HIDDEN = 0, HAYLEN_PLATFORM_DEVICE_SCREEN_STATUS_BAR_AUTO = 1, HAYLEN_PLATFORM_DEVICE_SCREEN_STATUS_BAR_LIGHT = 2, HAYLEN_PLATFORM_DEVICE_SCREEN_STATUS_BAR_DARK = 3 };

// How the gestures of the system at the edges of the screen answer a swipe.
enum HaylenPlatformDeviceScreenSystemGestures { HAYLEN_PLATFORM_DEVICE_SCREEN_SYSTEM_GESTURES_SYSTEM = 0, HAYLEN_PLATFORM_DEVICE_SCREEN_SYSTEM_GESTURES_DEFERRED = 1, HAYLEN_PLATFORM_DEVICE_SCREEN_SYSTEM_GESTURES_AUTO_HIDE_INDICATOR = 2 };

// The direction that a fold runs across the window.
enum HaylenPlatformDeviceScreenFoldAxis { HAYLEN_PLATFORM_DEVICE_SCREEN_FOLD_AXIS_VERTICAL = 0, HAYLEN_PLATFORM_DEVICE_SCREEN_FOLD_AXIS_HORIZONTAL = 1 };

// How far a fold is opened.
enum HaylenPlatformDeviceScreenFoldState { HAYLEN_PLATFORM_DEVICE_SCREEN_FOLD_STATE_FLAT = 0, HAYLEN_PLATFORM_DEVICE_SCREEN_FOLD_STATE_HALF_OPENED = 1 };

// The fold of a foldable device, or the hinge between the two screens of a dual-screen device, across the window.
typedef struct HaylenPlatformDeviceScreenFold {
    HaylenStruct header;
    bool present;
    HaylenRect bounds;
    uint32_t axis;
    uint32_t state;
    bool separating;
    bool occluding;
} HaylenPlatformDeviceScreenFold;

// The id of the type of `HaylenPlatformDeviceScreenFold`, the hash of `haylen.platform.DeviceScreen.Fold`.
static const uint64_t HAYLEN_PLATFORM_DEVICE_SCREEN_FOLD_TYPE = 0xE5DD650D74C1B1E0ULL;

// The parts of the screen over the window that show no content, such as a notch or the hole of a camera.
typedef struct HaylenPlatformDeviceScreenCutouts {
    HaylenStruct header;
    const HaylenRect* areas;
    size_t areasCount;
} HaylenPlatformDeviceScreenCutouts;

// The id of the type of `HaylenPlatformDeviceScreenCutouts`, the hash of `haylen.platform.DeviceScreen.Cutouts`.
static const uint64_t HAYLEN_PLATFORM_DEVICE_SCREEN_CUTOUTS_TYPE = 0x45A71E42136B38A8ULL;

// The ambient mode of the screen of a watch, which keeps the app on the screen dimmed and still while the person does not look at it.
typedef struct HaylenPlatformDeviceScreenAmbient {
    HaylenStruct header;
    bool active;
    bool lowBit;
    bool burnInProtection;
} HaylenPlatformDeviceScreenAmbient;

// The id of the type of `HaylenPlatformDeviceScreenAmbient`, the hash of `haylen.platform.DeviceScreen.Ambient`.
static const uint64_t HAYLEN_PLATFORM_DEVICE_SCREEN_AMBIENT_TYPE = 0xCC35ABFB2D90DC65ULL;

// Where clicks pass through the window to what lies under it.
enum HaylenPlatformDesktopPassthrough { HAYLEN_PLATFORM_DESKTOP_PASSTHROUGH_OFF = 0, HAYLEN_PLATFORM_DESKTOP_PASSTHROUGH_WHOLE = 1, HAYLEN_PLATFORM_DESKTOP_PASSTHROUGH_REGIONS = 2 };

// The options of the window that the platform turns into its decorations, window levels and hints at once, because they depend on each other there.
typedef struct HaylenPlatformDesktopStyle {
    HaylenStruct header;
    bool transparent;
    bool resizable;
    bool decorated;
    bool alwaysOnTop;
    bool shownInTaskbar;
} HaylenPlatformDesktopStyle;

// The id of the type of `HaylenPlatformDesktopStyle`, the hash of `haylen.platform.Desktop.Style`.
static const uint64_t HAYLEN_PLATFORM_DESKTOP_STYLE_TYPE = 0xC32DACC10E388F18ULL;

// A polygon of the window where the app keeps the mouse.
typedef struct HaylenPlatformDesktopRegion {
    HaylenStruct header;
    const HaylenVec2* points;
    size_t pointsCount;
} HaylenPlatformDesktopRegion;

// The id of the type of `HaylenPlatformDesktopRegion`, the hash of `haylen.platform.Desktop.Region`.
static const uint64_t HAYLEN_PLATFORM_DESKTOP_REGION_TYPE = 0x8359FED1A3FEA8EFULL;

// What the window system of the session keeps to itself, so the window of the app takes only the rest of its options.
typedef struct HaylenPlatformDesktopLimits {
    HaylenStruct header;
    bool placesWindows;
    bool choosesLevels;
    bool listsEveryWindow;
} HaylenPlatformDesktopLimits;

// The id of the type of `HaylenPlatformDesktopLimits`, the hash of `haylen.platform.Desktop.Limits`.
static const uint64_t HAYLEN_PLATFORM_DESKTOP_LIMITS_TYPE = 0x410B279E8D23BEE3ULL;

// The window system that the handles belong to.
enum HaylenPlatformNativeHandlesSystem { HAYLEN_PLATFORM_NATIVE_HANDLES_SYSTEM_NONE = 0, HAYLEN_PLATFORM_NATIVE_HANDLES_SYSTEM_APP_KIT = 1, HAYLEN_PLATFORM_NATIVE_HANDLES_SYSTEM_UI_KIT = 2, HAYLEN_PLATFORM_NATIVE_HANDLES_SYSTEM_ANDROID = 3, HAYLEN_PLATFORM_NATIVE_HANDLES_SYSTEM_WIN32 = 4, HAYLEN_PLATFORM_NATIVE_HANDLES_SYSTEM_X11 = 5, HAYLEN_PLATFORM_NATIVE_HANDLES_SYSTEM_WAYLAND = 6, HAYLEN_PLATFORM_NATIVE_HANDLES_SYSTEM_WEB = 7 };

// The handles of the window of the app. A field that the window system does not have is 0 or empty.
typedef struct HaylenPlatformNativeHandlesHandles {
    HaylenStruct header;
    uint32_t system;
    uint64_t window;
    uint64_t view;
    uint64_t viewController;
    uint64_t scene;
    uint64_t activity;
    uint64_t javaVm;
    uint64_t display;
    HaylenString canvas;
    bool frameOnMain;
} HaylenPlatformNativeHandlesHandles;

// The id of the type of `HaylenPlatformNativeHandlesHandles`, the hash of `haylen.platform.NativeHandles.Handles`.
static const uint64_t HAYLEN_PLATFORM_NATIVE_HANDLES_HANDLES_TYPE = 0x1B59653E51CAEDA4ULL;

// What the work receives on the main thread.
typedef struct HaylenPlatformMainThreadRun {
    HaylenStruct header;
    bool frameThread;
} HaylenPlatformMainThreadRun;

// The id of the type of `HaylenPlatformMainThreadRun`, the hash of `haylen.platform.MainThread.Run`.
static const uint64_t HAYLEN_PLATFORM_MAIN_THREAD_RUN_TYPE = 0x1273743526A20933ULL;

// How the work runs.
typedef struct HaylenPlatformMainThreadOptions {
    HaylenStruct header;
    HaylenOwner owner;
} HaylenPlatformMainThreadOptions;

// The id of the type of `HaylenPlatformMainThreadOptions`, the hash of `haylen.platform.MainThread.Options`.
static const uint64_t HAYLEN_PLATFORM_MAIN_THREAD_OPTIONS_TYPE = 0x093850FAC7E6CB3CULL;

// What a read of the clipboard found.
typedef struct HaylenPlatformClipboardContents {
    HaylenStruct header;
    HaylenPlatformAnswer answer;
    HaylenString text;
} HaylenPlatformClipboardContents;

// The id of the type of `HaylenPlatformClipboardContents`, the hash of `haylen.platform.Clipboard.Contents`.
static const uint64_t HAYLEN_PLATFORM_CLIPBOARD_CONTENTS_TYPE = 0xF402889B7119FCFBULL;

// What a read of a file of the notices found.
typedef struct HaylenPlatformNoticesContents {
    HaylenStruct header;
    HaylenString text;
    HaylenString code;
    HaylenString message;
} HaylenPlatformNoticesContents;

// The id of the type of `HaylenPlatformNoticesContents`, the hash of `haylen.platform.Notices.Contents`.
static const uint64_t HAYLEN_PLATFORM_NOTICES_CONTENTS_TYPE = 0x7D051D79C47B144AULL;

// The insets of the safe area changed, such as when the device turned, the simulation of the safe area changed, the window attached or a native view reserved an edge.
typedef struct HaylenPlatformSafeAreaSafeAreaChanged {
    HaylenStruct header;
    float left;
    float top;
    float right;
    float bottom;
} HaylenPlatformSafeAreaSafeAreaChanged;

// The id of the type of `HaylenPlatformSafeAreaSafeAreaChanged`, the hash of `haylen.platform.SafeArea.SafeAreaChanged`.
static const uint64_t HAYLEN_PLATFORM_SAFE_AREA_SAFE_AREA_CHANGED_TYPE = 0x8CC60FB19EE63BC7ULL;

// The name of the type of `HaylenPlatformSafeAreaSafeAreaChanged` in the type registry, by which plugins hear the event and scripts hear it with a lowercase first letter.
static const char HAYLEN_PLATFORM_SAFE_AREA_SAFE_AREA_CHANGED_NAME[] = "SafeAreaChanged";

// A finger on a touchpad of a gamepad.
typedef struct HaylenPlatformGamepadsFinger {
    HaylenStruct header;
    bool down;
    uint32_t touchpad;
    HaylenVec2 position;
    float pressure;
} HaylenPlatformGamepadsFinger;

// The id of the type of `HaylenPlatformGamepadsFinger`, the hash of `haylen.platform.Gamepads.Finger`.
static const uint64_t HAYLEN_PLATFORM_GAMEPADS_FINGER_TYPE = 0x0C24DCA773F9BC14ULL;

// What a slot of gamepads holds in a frame. The axes of the motion sensors follow the face of a gamepad that lies flat in the hands, with x to the right, y away from the person and z out of the face.
typedef struct HaylenPlatformGamepadsPad {
    HaylenStruct header;
    bool connected;
    HaylenString name;
    uint32_t labels;
    uint32_t vendor;
    uint32_t product;
    const bool* buttons;
    size_t buttonsCount;
    const uint32_t* presses;
    size_t pressesCount;
    const float* axes;
    size_t axesCount;
    const bool* sensors;
    size_t sensorsCount;
    const bool* readings;
    size_t readingsCount;
    HaylenVec3 acceleration;
    HaylenVec3 rotationRate;
    HaylenQuat attitude;
    const HaylenPlatformGamepadsFinger* fingers;
    size_t fingersCount;
} HaylenPlatformGamepadsPad;

// The id of the type of `HaylenPlatformGamepadsPad`, the hash of `haylen.platform.Gamepads.Pad`.
static const uint64_t HAYLEN_PLATFORM_GAMEPADS_PAD_TYPE = 0x30CADABD46164372ULL;

// The slots of gamepads in a frame, which stay valid until the next poll.
typedef struct HaylenPlatformGamepadsPads {
    HaylenStruct header;
    const HaylenPlatformGamepadsPad* slots;
    size_t slotsCount;
} HaylenPlatformGamepadsPads;

// The id of the type of `HaylenPlatformGamepadsPads`, the hash of `haylen.platform.Gamepads.Pads`.
static const uint64_t HAYLEN_PLATFORM_GAMEPADS_PADS_TYPE = 0xFEF4B09E17D3DAB3ULL;

// The keyboard that a field asks for.
enum HaylenPlatformTextInputKeyboard { HAYLEN_PLATFORM_TEXT_INPUT_KEYBOARD_TEXT = 0, HAYLEN_PLATFORM_TEXT_INPUT_KEYBOARD_MULTILINE = 1, HAYLEN_PLATFORM_TEXT_INPUT_KEYBOARD_NUMBER = 2, HAYLEN_PLATFORM_TEXT_INPUT_KEYBOARD_DECIMAL = 3, HAYLEN_PLATFORM_TEXT_INPUT_KEYBOARD_PHONE = 4, HAYLEN_PLATFORM_TEXT_INPUT_KEYBOARD_EMAIL = 5, HAYLEN_PLATFORM_TEXT_INPUT_KEYBOARD_URL = 6, HAYLEN_PLATFORM_TEXT_INPUT_KEYBOARD_SEARCH = 7, HAYLEN_PLATFORM_TEXT_INPUT_KEYBOARD_PASSWORD = 8 };

// What the return key of the keyboard reads.
enum HaylenPlatformTextInputReturnKey { HAYLEN_PLATFORM_TEXT_INPUT_RETURN_KEY_DEFAULT = 0, HAYLEN_PLATFORM_TEXT_INPUT_RETURN_KEY_DONE = 1, HAYLEN_PLATFORM_TEXT_INPUT_RETURN_KEY_GO = 2, HAYLEN_PLATFORM_TEXT_INPUT_RETURN_KEY_NEXT = 3, HAYLEN_PLATFORM_TEXT_INPUT_RETURN_KEY_SEARCH = 4, HAYLEN_PLATFORM_TEXT_INPUT_RETURN_KEY_SEND = 5 };

// What the keyboard writes in capitals.
enum HaylenPlatformTextInputCapitalization { HAYLEN_PLATFORM_TEXT_INPUT_CAPITALIZATION_NONE = 0, HAYLEN_PLATFORM_TEXT_INPUT_CAPITALIZATION_SENTENCES = 1, HAYLEN_PLATFORM_TEXT_INPUT_CAPITALIZATION_WORDS = 2, HAYLEN_PLATFORM_TEXT_INPUT_CAPITALIZATION_CHARACTERS = 3 };

// What a field holds, so the system offers to fill it and to keep what the person typed, such as the accounts and the addresses of its password and autofill services.
enum HaylenPlatformTextInputContentType { HAYLEN_PLATFORM_TEXT_INPUT_CONTENT_TYPE_NONE = 0, HAYLEN_PLATFORM_TEXT_INPUT_CONTENT_TYPE_USERNAME = 1, HAYLEN_PLATFORM_TEXT_INPUT_CONTENT_TYPE_PASSWORD = 2, HAYLEN_PLATFORM_TEXT_INPUT_CONTENT_TYPE_NEW_PASSWORD = 3, HAYLEN_PLATFORM_TEXT_INPUT_CONTENT_TYPE_ONE_TIME_CODE = 4, HAYLEN_PLATFORM_TEXT_INPUT_CONTENT_TYPE_EMAIL = 5, HAYLEN_PLATFORM_TEXT_INPUT_CONTENT_TYPE_PHONE = 6, HAYLEN_PLATFORM_TEXT_INPUT_CONTENT_TYPE_NAME = 7, HAYLEN_PLATFORM_TEXT_INPUT_CONTENT_TYPE_GIVEN_NAME = 8, HAYLEN_PLATFORM_TEXT_INPUT_CONTENT_TYPE_FAMILY_NAME = 9, HAYLEN_PLATFORM_TEXT_INPUT_CONTENT_TYPE_STREET_ADDRESS = 10, HAYLEN_PLATFORM_TEXT_INPUT_CONTENT_TYPE_POSTAL_CODE = 11, HAYLEN_PLATFORM_TEXT_INPUT_CONTENT_TYPE_CITY = 12, HAYLEN_PLATFORM_TEXT_INPUT_CONTENT_TYPE_COUNTRY = 13, HAYLEN_PLATFORM_TEXT_INPUT_CONTENT_TYPE_CREDIT_CARD_NUMBER = 14, HAYLEN_PLATFORM_TEXT_INPUT_CONTENT_TYPE_CREDIT_CARD_EXPIRATION = 15, HAYLEN_PLATFORM_TEXT_INPUT_CONTENT_TYPE_CREDIT_CARD_SECURITY_CODE = 16, HAYLEN_PLATFORM_TEXT_INPUT_CONTENT_TYPE_URL = 17 };

// A command of the edit menu of the system.
enum HaylenPlatformTextInputEditCommand { HAYLEN_PLATFORM_TEXT_INPUT_EDIT_COMMAND_CUT = 0, HAYLEN_PLATFORM_TEXT_INPUT_EDIT_COMMAND_COPY = 1, HAYLEN_PLATFORM_TEXT_INPUT_EDIT_COMMAND_PASTE = 2, HAYLEN_PLATFORM_TEXT_INPUT_EDIT_COMMAND_SELECT_ALL = 3 };

// A text field as the UI shows it. The revision grows whenever the UI itself changes the text or the selection, and the text input replaces its text only when the revision changes.
typedef struct HaylenPlatformTextInputField {
    HaylenStruct header;
    uint64_t id;
    uint64_t revision;
    HaylenString text;
    int32_t selectionStart;
    int32_t selectionEnd;
    bool selectionBackward;
    HaylenRect bounds;
    HaylenRect caret;
    uint32_t keyboard;
    uint32_t returnKey;
    uint32_t capitalization;
    bool autocorrect;
    int32_t maxLength;
    uint32_t contentType;
    uint64_t form;
    int32_t windowStart;
    bool choosing;
    bool rowMoves;
    bool canUndo;
    bool canRedo;
} HaylenPlatformTextInputField;

// The id of the type of `HaylenPlatformTextInputField`, the hash of `haylen.platform.TextInput.Field`.
static const uint64_t HAYLEN_PLATFORM_TEXT_INPUT_FIELD_TYPE = 0xF30E98D814845738ULL;

// Why an output ended.
enum HaylenPlatformOutputsEnding { HAYLEN_PLATFORM_OUTPUTS_ENDING_APP = 0, HAYLEN_PLATFORM_OUTPUTS_ENDING_PERSON = 1, HAYLEN_PLATFORM_OUTPUTS_ENDING_DISCONNECTED = 2, HAYLEN_PLATFORM_OUTPUTS_ENDING_UNSUPPORTED = 3 };

// How an output opens.
typedef struct HaylenPlatformOutputsOptions {
    HaylenStruct header;
    bool fullscreen;
    HaylenVec2 size;
    HaylenString title;
    HaylenColor clearColor;
} HaylenPlatformOutputsOptions;

// The id of the type of `HaylenPlatformOutputsOptions`, the hash of `haylen.platform.Outputs.Options`.
static const uint64_t HAYLEN_PLATFORM_OUTPUTS_OPTIONS_TYPE = 0x4D8F313A9AB7E759ULL;

// What the platform reports of an output, which stays valid until the next call.
typedef struct HaylenPlatformOutputsReport {
    HaylenStruct header;
    bool ended;
    uint32_t ending;
    HaylenString reason;
    bool shown;
    HaylenPlatformGpuSurface surface;
    float pixelDensity;
    bool placed;
} HaylenPlatformOutputsReport;

// The id of the type of `HaylenPlatformOutputsReport`, the hash of `haylen.platform.Outputs.Report`.
static const uint64_t HAYLEN_PLATFORM_OUTPUTS_REPORT_TYPE = 0x4ECFC81F0441130FULL;

// Whether an output shows.
enum HaylenPlatformAppOutputsState { HAYLEN_PLATFORM_APP_OUTPUTS_STATE_OPENING = 0, HAYLEN_PLATFORM_APP_OUTPUTS_STATE_SHOWN = 1, HAYLEN_PLATFORM_APP_OUTPUTS_STATE_HIDDEN = 2 };

// What an output is now.
typedef struct HaylenPlatformAppOutputsDescription {
    HaylenStruct header;
    uint32_t output;
    uint32_t state;
    HaylenString display;
    HaylenVec2 size;
    float pixelDensity;
    HaylenRect workArea;
} HaylenPlatformAppOutputsDescription;

// The id of the type of `HaylenPlatformAppOutputsDescription`, the hash of `haylen.platform.AppOutputs.Description`.
static const uint64_t HAYLEN_PLATFORM_APP_OUTPUTS_DESCRIPTION_TYPE = 0x3052B78FEA235062ULL;

// The cursor of the system that the pointer shows over the window.
enum HaylenPlatformWindowCursor { HAYLEN_PLATFORM_WINDOW_CURSOR_DEFAULT = 0, HAYLEN_PLATFORM_WINDOW_CURSOR_ARROW = 1, HAYLEN_PLATFORM_WINDOW_CURSOR_I_BEAM = 2, HAYLEN_PLATFORM_WINDOW_CURSOR_CROSSHAIR = 3, HAYLEN_PLATFORM_WINDOW_CURSOR_POINTING_HAND = 4, HAYLEN_PLATFORM_WINDOW_CURSOR_RESIZE_HORIZONTAL = 5, HAYLEN_PLATFORM_WINDOW_CURSOR_RESIZE_VERTICAL = 6, HAYLEN_PLATFORM_WINDOW_CURSOR_RESIZE_DIAGONAL_DOWN = 7, HAYLEN_PLATFORM_WINDOW_CURSOR_RESIZE_DIAGONAL_UP = 8, HAYLEN_PLATFORM_WINDOW_CURSOR_RESIZE_ALL = 9, HAYLEN_PLATFORM_WINDOW_CURSOR_NOT_ALLOWED = 10 };

// How the mouse behaves over the window.
enum HaylenPlatformWindowMouseMode { HAYLEN_PLATFORM_WINDOW_MOUSE_MODE_NORMAL = 0, HAYLEN_PLATFORM_WINDOW_MOUSE_MODE_HIDDEN = 1, HAYLEN_PLATFORM_WINDOW_MOUSE_MODE_LOCKED = 2, HAYLEN_PLATFORM_WINDOW_MOUSE_MODE_CONFINED = 3, HAYLEN_PLATFORM_WINDOW_MOUSE_MODE_CONFINED_HIDDEN = 4 };

// The display that a fullscreen covers and the exact mode that it runs it in, which the engine found among the displays of `haylen.platform.SystemDisplays`.
typedef struct HaylenPlatformWindowFullscreenTarget {
    HaylenStruct header;
    HaylenString display;
    bool exclusive;
    int32_t width;
    int32_t height;
    float refreshRate;
    float pixelDensity;
} HaylenPlatformWindowFullscreenTarget;

// The id of the type of `HaylenPlatformWindowFullscreenTarget`, the hash of `haylen.platform.Window.FullscreenTarget`.
static const uint64_t HAYLEN_PLATFORM_WINDOW_FULLSCREEN_TARGET_TYPE = 0x3793C76D56B39B7DULL;

// What a request of `setMouseMode` asks for besides the mode.
typedef struct HaylenPlatformWindowMouseModeOptions {
    HaylenStruct header;
    bool raw;
} HaylenPlatformWindowMouseModeOptions;

// The id of the type of `HaylenPlatformWindowMouseModeOptions`, the hash of `haylen.platform.Window.MouseModeOptions`.
static const uint64_t HAYLEN_PLATFORM_WINDOW_MOUSE_MODE_OPTIONS_TYPE = 0xD448B696B8E8A0B7ULL;

// What happened to a connection.
enum HaylenPlatformSocketsEventKind { HAYLEN_PLATFORM_SOCKETS_EVENT_KIND_OPENED = 0, HAYLEN_PLATFORM_SOCKETS_EVENT_KIND_RECEIVED = 1, HAYLEN_PLATFORM_SOCKETS_EVENT_KIND_ENDED = 2, HAYLEN_PLATFORM_SOCKETS_EVENT_KIND_FAILED = 3, HAYLEN_PLATFORM_SOCKETS_EVENT_KIND_CLOSED = 4 };

// How a connection protects its bytes.
enum HaylenPlatformSocketsSecurity { HAYLEN_PLATFORM_SOCKETS_SECURITY_PLAIN = 0, HAYLEN_PLATFORM_SOCKETS_SECURITY_TLS = 1, HAYLEN_PLATFORM_SOCKETS_SECURITY_TLS_UNVERIFIED = 2 };

// How a connection opens.
typedef struct HaylenPlatformSocketsOptions {
    HaylenStruct header;
    uint32_t security;
    float connectTimeout;
    bool noDelay;
} HaylenPlatformSocketsOptions;

// The id of the type of `HaylenPlatformSocketsOptions`, the hash of `haylen.platform.Sockets.Options`.
static const uint64_t HAYLEN_PLATFORM_SOCKETS_OPTIONS_TYPE = 0x5943B5C626BD1461ULL;

// What happened to a connection, with what it carries.
typedef struct HaylenPlatformSocketsEvent {
    HaylenStruct header;
    uint32_t kind;
    HaylenBytes data;
    HaylenString code;
    HaylenString message;
} HaylenPlatformSocketsEvent;

// The id of the type of `HaylenPlatformSocketsEvent`, the hash of `haylen.platform.Sockets.Event`.
static const uint64_t HAYLEN_PLATFORM_SOCKETS_EVENT_TYPE = 0xEB4ED61061E75A73ULL;

// Whether a frame starts at the offer, and the seconds it advances the app.
typedef struct HaylenPlatformFrameDriverStart {
    HaylenStruct header;
    bool plays;
    double seconds;
} HaylenPlatformFrameDriverStart;

// The id of the type of `HaylenPlatformFrameDriverStart`, the hash of `haylen.platform.FrameDriver.Start`.
static const uint64_t HAYLEN_PLATFORM_FRAME_DRIVER_START_TYPE = 0x25086DF2C1B55C5AULL;

// One hold of the time in the background, which lasts until its owner ends or it is released.
typedef struct HaylenPlatformBackgroundHoldTable {
    // Ends the hold, unless its owner ended it first, which lets the system suspend the app once no other hold lasts, and lets the object go. The provider releases the expiry of the hold on the frame thread, as it releases every callback.
    void (*release)(void* self);
} HaylenPlatformBackgroundHoldTable;

// One connection of `haylen.platform.WebSockets`, which sends on the frame thread. The one who opened it lets it go once with `release`, which ends the connection without reporting anything more, and no call reaches it after that.
typedef struct HaylenPlatformWebSocketConnectionTable {
    // Sends a message on the open connection.
    HaylenResult (*send)(void* self, HaylenBytes data, uint32_t kind, HaylenError* error);
    // Starts the closing handshake, or ends a connection that has not opened yet, which then reports its closed event.
    void (*close)(void* self, int32_t code, HaylenString reason);
    // Returns the bytes of the messages sent that still wait to be written to the network.
    uint64_t (*getBufferedAmount)(void* self);
    // Ends the connection without reporting anything more and lets the object go.
    void (*release)(void* self);
} HaylenPlatformWebSocketConnectionTable;

// One connection of `haylen.platform.PeerConnections`, which signals and sends on the frame thread. The one who opened it lets it go once with `release`, which ends the connection without reporting anything more, so the other side hears it close, and no call reaches it after that.
typedef struct HaylenPlatformPeerConnectionTable {
    // Starts the connection on this side, which then reports the signals that the other side needs.
    HaylenResult (*offer)(void* self, HaylenError* error);
    // Hands the connection a signal that the other side reported, as the other side reported it.
    HaylenResult (*signal)(void* self, HaylenString text, HaylenError* error);
    // Sends a message on a channel of the open connection.
    HaylenResult (*send)(void* self, uint32_t channel, HaylenBytes data, HaylenError* error);
    // Ends the connection without reporting anything more and lets the object go.
    void (*release)(void* self);
} HaylenPlatformPeerConnectionTable;

// One connection of `haylen.platform.WebTransports`, one session with its streams and its datagrams, which writes on the frame thread. The one who opened it lets it go once with `release`, also from inside its events, which closes the session without reporting anything more, so the server hears it close, and no call reaches it after that.
typedef struct HaylenPlatformWebTransportConnectionTable {
    // Opens a stream of the open connection. The connection takes its bytes at once, whether or not the server knows it yet, and the server hears of it with its first bytes at the latest. It fails while the server allows no more streams, besides on the page of a browser, where the stream and its bytes wait until the server allows it.
    HaylenResult (*openStream)(void* self, const HaylenPlatformWebTransportConnectionStreamOptions* options, int64_t* result, HaylenError* error);
    // Writes bytes on a stream. The bytes for a stream that the server stopped, or that ended with its connection, are dropped, since the events of the connection tell it.
    HaylenResult (*write)(void* self, int64_t stream, HaylenBytes data, HaylenError* error);
    // Ends the writing on a stream once the bytes before it left, so the server reads the end of the stream.
    HaylenResult (*finishStream)(void* self, int64_t stream, HaylenError* error);
    // Gives up both directions of a stream at once with an application error code: the bytes that wait are dropped, the server hears the code, and the stream reports nothing more.
    HaylenResult (*resetStream)(void* self, int64_t stream, uint32_t errorCode, HaylenError* error);
    // Sends bytes as one datagram of the session, which arrives whole at most once, in any order, or never.
    HaylenResult (*sendDatagram)(void* self, HaylenBytes data, HaylenError* error);
    // Returns the bytes written on the streams that still wait to be written to the network.
    uint64_t (*getBufferedAmount)(void* self);
    // Closes the session with an application error code and a reason, after which the connection reports nothing more.
    void (*close)(void* self, uint32_t errorCode, HaylenString reason);
    // Closes the session, when it still lasts, without reporting anything more and lets the object go.
    void (*release)(void* self);
} HaylenPlatformWebTransportConnectionTable;

// One view of `haylen.platform.NativeViews`, which the engine drives on the frame thread. The one who made it lets it go once with `release`, which removes the view without reporting anything more, and no call reaches it after that.
typedef struct HaylenPlatformNativeViewTable {
    // Places the view for the frame that the engine draws now, so the view moves with the content of the GUI around it.
    HaylenResult (*update)(void* self, const HaylenPlatformNativeViewFrame* frame, HaylenError* error);
    // Hands the view the parameters that its node holds now.
    // The pointer may be null. A call then fails with `HAYLEN_RESULT_UNSUPPORTED`: "The view takes no parameters once it is made."
    HaylenResult (*setParams)(void* self, HaylenString params, HaylenError* error);
    // Hands a view of the `texture` or the `stream` mode a pointer that its node took, since the platform shows such a view only as a picture.
    // The pointer may be null. A call then does nothing.
    HaylenResult (*pointer)(void* self, const HaylenPlatformNativeViewPointer* pointer, HaylenError* error);
    // Hands a view of the `texture` or the `stream` mode a key while its node holds the focus.
    // The pointer may be null. A call then does nothing.
    HaylenResult (*key)(void* self, const HaylenPlatformNativeViewKey* key, HaylenError* error);
    // Hands a view of the `texture` or the `stream` mode the text that a key typed while its node holds the focus.
    // The pointer may be null. A call then does nothing.
    void (*text)(void* self, HaylenString text);
    // Gives the view the focus of the keyboard as the focus of the GUI moves onto its node.
    // The pointer may be null. A call then does nothing.
    void (*focus)(void* self, uint32_t entry);
    // Takes the focus of the keyboard from the view as the focus of the GUI moves off its node, so the keys reach the GUI again.
    // The pointer may be null. A call then does nothing.
    void (*blur)(void* self);
    // Removes the view without reporting anything more and lets the object go.
    void (*release)(void* self);
} HaylenPlatformNativeViewTable;

// One overlay of `haylen.platform.NativeViews`, a transparent surface that the platform stacks right over the native view of its layer and that the GPU device of the app draws the content of the GUI over that view into. The engine drives it on the frame thread, and the one who opened it lets it go once with `release`, after the GPU device let go of its surface.
typedef struct HaylenPlatformNativeOverlayTable {
    // Places the overlay for the frame that the engine draws now, before the GPU device presents its surface.
    HaylenResult (*update)(void* self, const HaylenPlatformNativeOverlayFrame* frame, HaylenError* error);
    // Returns the surface that the GPU device draws the overlay into, whose drawable follows the size of the rectangle of the last frame.
    void (*getSurface)(void* self, HaylenPlatformGpuSurface* result);
    // Removes the overlay and lets the object go.
    void (*release)(void* self);
} HaylenPlatformNativeOverlayTable;

// The maker of one native view of a plugin, which a plugin adds to `haylen.platform.NativeViewMakers` and which makes the content of every node that names its plugin and its view.
typedef struct HaylenPlatformNativeViewMakerTable {
    // Makes the content of a view. In the `layered` mode the content holds a child window of `parent`, which the platform places, clips and fades with its node. In the `stream` mode the plugin pushes the frames of the view into a video stream of its own and reports `ready` with the name of the stream. The callback takes the events of the plugin, the preferred size, a failure and the focus that leaves the view, on the frame thread, until the content is released.
    HaylenResult (*make)(void* self, const HaylenPlatformNativeViewMakerRequest* request, HaylenCallback events, HaylenObject* result, HaylenError* error);
} HaylenPlatformNativeViewMakerTable;

// The content of one native view that a `haylen.platform.NativeViewMaker` made, which the platform drives on the frame thread and lets go once with `release`, after which no call reaches it.
typedef struct HaylenPlatformNativeViewContentTable {
    // Returns the child window of a view of the `layered` mode, an `HWND` on Windows and a `Window` of X11 on Linux, or 0 in the `stream` mode.
    // The pointer may be null. The view has no child window, so it shows only in the `stream` mode.
    uint64_t (*getWindow)(void* self);
    // Returns the root of the accessible tree of a view of the `layered` mode on the accessibility bus of Linux, the unique name of its connection and the path of its object joined by a colon, as `atk_plug_get_id` of ATK gives it, which the element of the node of the view embeds as its child. The platform reads it once the view is made.
    // The pointer may be null. Screen readers find nothing inside the view.
    HaylenString (*getAccessible)(void* self);
    // Takes the parameters that the node holds now, every time the app changes them. A failure fails the view, whose node hears the event `failed` with the sentence.
    // The pointer may be null. A call then fails with `HAYLEN_RESULT_UNSUPPORTED`: "The view takes no parameters once it is made."
    HaylenResult (*setParams)(void* self, HaylenString params, HaylenError* error);
    // Hears that the view hides or shows again, such as when its node scrolls out of sight.
    // The pointer may be null. A call then does nothing.
    void (*setVisible)(void* self, bool visible);
    // In the `stream` mode, takes a pointer that the node takes over the picture of the view, in framebuffer pixels from the top left of the view.
    // The pointer may be null. A call then does nothing.
    HaylenResult (*pointer)(void* self, const HaylenPlatformNativeViewPointer* pointer, HaylenError* error);
    // In the `stream` mode, takes a key that the node takes while it holds the focus.
    // The pointer may be null. A call then does nothing.
    HaylenResult (*key)(void* self, const HaylenPlatformNativeViewKey* key, HaylenError* error);
    // In the `stream` mode, takes the text that a key typed while the node holds the focus.
    // The pointer may be null. A call then does nothing.
    void (*text)(void* self, HaylenString text);
    // Takes the focus of the keyboard at the first or the last control of the view.
    // The pointer may be null. A call then does nothing.
    void (*focus)(void* self, uint32_t entry);
    // Lets the content go, once its node leaves the GUI.
    void (*release)(void* self);
} HaylenPlatformNativeViewContentTable;

// A reader of the frames and the sound of one video file, which a decoder of video files opens and which the video of the engine reads. Most readers decode ahead of the playback on a worker of the task pool, one call at a time, and the video presents each frame at its time on its own clock. A reader with a clock of its own, such as the video element of a browser, plays by itself on the frame thread instead: the video tells it to play and to pause, follows its time and shows the newest frame it decoded. Such a reader may learn its size and its length after it opens, and answers a width of 0 until it knows them, while its reads of frames report its errors. A file may store its pictures turned, as phones record them. A reader hands them over as the file stores them, with their stored size, and tells in `turn` and `mirrored` how they show upright, and the engine turns them, so the size of the video and its texture are always upright. A reader whose platform turns the pictures itself, such as the video element of a browser, hands them over upright and leaves both fields as they start, so no picture turns twice. The one who receives a reader lets it go once with `release`, and no call reaches it after that.
typedef struct HaylenPlatformVideoReaderTable {
    // Answers what the reader knows of its video.
    void (*getInfo)(void* self, HaylenPlatformVideoReaderInfo* result);
    // Decodes the next frame. A reader with a clock of its own hands its newest frame once, and `waiting` until it shows another one.
    HaylenResult (*readFrame)(void* self, HaylenPlatformVideoReaderFrame* result, HaylenError* error);
    // Decodes the audio up to a time. A reader with a clock of its own hands what played since the last call.
    HaylenResult (*readAudio)(void* self, double until, HaylenPlatformVideoReaderAudio* result, HaylenError* error);
    // Moves the decoding to a time, from where the next frame and the next samples come.
    HaylenResult (*seek)(void* self, double seconds, HaylenError* error);
    // Plays a reader with a clock of its own at a rate, which the engine asks of such a reader alone.
    // The pointer may be null. A call then fails with `HAYLEN_RESULT_UNSUPPORTED`: "The reader has a clock of its own and no "play", so it never plays."
    HaylenResult (*play)(void* self, double rate, HaylenError* error);
    // Pauses a reader with a clock of its own, which the engine asks of such a reader alone.
    // The pointer may be null. A call then fails with `HAYLEN_RESULT_UNSUPPORTED`: "The reader has a clock of its own and no "pause", so it never pauses."
    HaylenResult (*pause)(void* self, HaylenError* error);
    // Answers the time that a reader with a clock of its own shows, which the engine asks of such a reader alone.
    // The pointer may be null. A call then fails with `HAYLEN_RESULT_UNSUPPORTED`: "The reader has a clock of its own and no "getTime", so nothing tells its time."
    HaylenResult (*getTime)(void* self, double* result, HaylenError* error);
    // Lets the reader go, with the reader of its file.
    void (*release)(void* self);
} HaylenPlatformVideoReaderTable;

// The handler of the calls of apps to one method, which a plugin adds to `haylen.platform.BridgeHandlers` and which answers each call exactly once through `resolve` of `haylen.platform.NativeReplies`, at once or later from any thread.
typedef struct HaylenPlatformBridgeHandlerTable {
    // Starts a call of the app, whose buffers and views stay valid until the function returns, so a handler that keeps a view takes its own reference through `haylen.platform.DataViews`.
    HaylenResult (*call)(void* self, const HaylenPlatformNativeCallsCall* call, HaylenError* error);
    // Hears that the app gave a call up or that its timeout passed, so an answer that still comes is dropped.
    void (*cancel)(void* self, uint64_t id);
} HaylenPlatformBridgeHandlerTable;

// Decides how a changed file of a folder or an extension reloads in development, such as the sources of the runtime of another language, in the place of the rules of hot reload for those files.
typedef struct HaylenPlatformReloadHandlerTable {
    // Reloads a file that changed or went away. A failure rejects the file with its sentence until the next save.
    HaylenResult (*reload)(void* self, HaylenString path, HaylenPlatformReloadHandlerResult* result, HaylenError* error);
} HaylenPlatformReloadHandlerTable;

// The opener of one screen of a plugin, such as a paywall or a sign-in flow, which a plugin adds to `haylen.platform.ScreenOpeners` and which ends each screen exactly once through `finishScreen` of `haylen.platform.NativeReplies`, at once or later from any thread.
typedef struct HaylenPlatformScreenOpenerTable {
    // Opens the screen over the app, which the engine covered already, whose buffers and views stay valid until the function returns. The screen ends with its result or with a failure, such as `cancelled` when the person closed it.
    HaylenResult (*open)(void* self, const HaylenPlatformScreensRequest* request, HaylenError* error);
    // Hears that the app gave the screen up, so the opener closes it and still ends it, which uncovers the app.
    void (*cancel)(void* self, uint64_t id);
} HaylenPlatformScreenOpenerTable;

// A video stream of a plugin, which the app draws through `videoStream` of the handle of the plugin and which keeps only the newest frame. It lives as long as the process, so the plugin keeps it for good.
typedef struct HaylenPlatformVideoStreamTable {
    // Copies a frame into the stream, which the app shows from its next frame. A frame of another size resizes the stream. Fails with `invalid` for a stride shorter than a row or pixels that end before the last row.
    HaylenResult (*push)(void* self, const HaylenPlatformVideoStreamFrame* frame, HaylenError* error);
    // Hands the stream a frame in a buffer of the platform, which the GPU converts into the image of the stream in the next frame of the app without a copy of its pixels on the CPU. A newer frame replaces one that the app has not received yet. The callback runs once on the frame thread when the GPU read the buffer for the conversion, or at once when the engine refuses the frame, so a producer that recycles its buffers, such as a pool of a camera, takes a buffer back only then. Fails with `invalid` for a size that is not positive, and with `unsupported` for a kind of buffer that the graphics API of the app does not import, with a message that names the kind and the API.
    HaylenResult (*pushGpuFrame)(void* self, const HaylenGpuPlatformFrame* frame, double timestamp, HaylenCallback released, HaylenError* error);
    // Tells whether the graphics API of the app converts frames in buffers of the kind and the format without a copy on the CPU, which stays `false` until the app drew the stream once, so a producer that can hand over pixels instead pushes them until then.
    bool (*importsGpuFrames)(void* self, uint32_t kind, uint32_t format);
} HaylenPlatformVideoStreamTable;

// An audio stream of a plugin, which the app plays through `audioStream` of the handle of the plugin from a ring of samples. It lives as long as the process, so the plugin keeps it for good.
typedef struct HaylenPlatformAudioStreamTable {
    // Writes frames of samples, interleaved by channel in the sample format of the stream, and drops the frames that do not fit while the ring is full. One thread at a time pushes into a stream. Fails with `invalid` for bytes that hold no whole number of frames.
    HaylenResult (*push)(void* self, HaylenBytes samples, uint64_t* result, HaylenError* error);
} HaylenPlatformAudioStreamTable;

// One cover of the app by native UI of a plugin, such as a share sheet or a dialog of the system, which lasts until it is released.
typedef struct HaylenPlatformCoverTable {
    // Ends the cover, which lets the app become active again once no other cover lasts, and lets the object go.
    void (*release)(void* self);
} HaylenPlatformCoverTable;

// A hook that a plugin adds to `haylen.platform.WindowsMessages`, which sees each message of the queue of the window of the app on Windows.
typedef struct HaylenPlatformWindowsMessageHookTable {
    // Sees a message, and answers whether it keeps the message from the window and from the hooks after it.
    HaylenResult (*message)(void* self, const HaylenPlatformWindowsMessageHookMessage* message, bool* result, HaylenError* error);
} HaylenPlatformWindowsMessageHookTable;

// One TCP connection of `haylen.platform.Sockets`, which sends on the frame thread. The one who opened it lets it go once with `release`, which ends the connection without reporting anything more, and no call reaches it after that.
typedef struct HaylenPlatformSocketConnectionTable {
    // Sends bytes on the open connection.
    HaylenResult (*send)(void* self, HaylenBytes data, HaylenError* error);
    // Ends the sending side once the bytes sent before are written, while the connection goes on receiving until the server ends its side.
    HaylenResult (*shutdownSend)(void* self, HaylenError* error);
    // Ends the connection at once, which then reports its closed event.
    void (*close)(void* self);
    // Returns the bytes sent that still wait to be written to the network.
    uint64_t (*getBufferedAmount)(void* self);
    // Ends the connection without reporting anything more and lets the object go.
    void (*release)(void* self);
} HaylenPlatformSocketConnectionTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPlatformAccessibilityTable`.
static const char HAYLEN_PLATFORM_ACCESSIBILITY_SERVICE[] = "haylen.platform.Accessibility";

// The screen reader of the platform, which reads the tree of accessible elements of the interface of the app and says its announcements. The engine hands the platform the elements that changed since the last update, each known by an id that stays the same while it lives, and the platform reports the actions of the reader to the engine.
typedef struct HaylenPlatformAccessibilityTable {
    // Answers whether the platform wants the tree of the window of the app or of an output now, such as while a screen reader runs and the window of the output holds elements, which the engine reads once per frame for the window and for every output that shows a GUI.
    bool (*isWanted)(void* self, uint32_t output);
    // Hands the platform the elements that changed since the last update, which the engine sends only while the platform wants the tree and only when something changed. It fails with `invalid` for an element without an id or under an element that the tree lacks, and with `unsupported` for what the screen reader of the platform does not take.
    HaylenResult (*update)(void* self, const HaylenPlatformAccessibilityUpdate* update, HaylenError* error);
    // Asks the screen reader to say a text that no element holds, such as a message of the app.
    void (*announce)(void* self, HaylenString text, uint32_t live);
    // Tells a platform whose screen reader reaches no element in the windows of outputs, such as iOS and iPadOS, whether it reads the GUIs on each output in the window of the app, as one group for each output after the elements of the window, with the label of those groups in the language of the app. While the mirror is on, such a platform wants the tree of every output while it wants the tree of the window. A platform that holds the elements of outputs in their windows ignores it. The engine calls it as it starts and whenever the mirror or its label changes.
    HaylenResult (*setOutputMirror)(void* self, const HaylenPlatformAccessibilityOutputMirror* mirror, HaylenError* error);
} HaylenPlatformAccessibilityTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPlatformBackgroundAudioTable`.
static const char HAYLEN_PLATFORM_BACKGROUND_AUDIO_SERVICE[] = "haylen.platform.BackgroundAudio";

// The audio of an app in the background, on a platform that halts apps in the background unless they declare to the system that they play audio there, such as iOS and Android. The runtime of such a platform runs the frames of an app that plays there, so the mixer keeps its streams full.
typedef struct HaylenPlatformBackgroundAudioTable {
    // Answers whether the app declared to the system that it plays audio in the background, as its bundle or its manifest holds it.
    bool (*isDeclared)(void* self);
    // Keeps the frames of an app that plays audio in the background running there, or lets the system halt them, which the engine asks for only within what the app declared.
    void (*setEnabled)(void* self, bool value);
} HaylenPlatformBackgroundAudioTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPlatformBackgroundHoldsTable`.
static const char HAYLEN_PLATFORM_BACKGROUND_HOLDS_SERVICE[] = "haylen.platform.BackgroundHolds";

// The time that a platform which suspends apps in the background gives an app to finish what it started, such as the writes of the storage when the app goes to the background or stops. While any hold lasts, the platform keeps the process running in the background as far as its system allows, through the API that the system offers for it, and the system may end that time first, which the hold hears.
typedef struct HaylenPlatformBackgroundHoldsTable {
    // Keeps the process running in the background until the owner ends, or until the hold is released, which ends it earlier. The expiry runs at most once, on any thread, when the system ends the time in the background first, and never after the hold ended. The holder releases the object of the hold in every case, also after its owner ended or its expiry ran.
    HaylenResult (*hold)(void* self, HaylenCallback expired, const HaylenPlatformBackgroundHoldsOptions* options, HaylenObject* result, HaylenError* error);
} HaylenPlatformBackgroundHoldsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPlatformNetworkTable`.
static const char HAYLEN_PLATFORM_NETWORK_SERVICE[] = "haylen.platform.Network";

// What the platform tells of the network of the app: what the project of the app lacks for network access, which the failures of the sockets of the engine tell the person.
typedef struct HaylenPlatformNetworkTable {
    // Answers the sentence that the network failures of the engine end with while the project of the app lacks what network access needs, or an empty text.
    HaylenString (*getRequirement)(void* self);
} HaylenPlatformNetworkTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPlatformWebSocketsTable`.
static const char HAYLEN_PLATFORM_WEB_SOCKETS_SERVICE[] = "haylen.platform.WebSockets";

// The WebSocket client of a platform whose apps open no connection of their own on the event loop of the engine, such as the page of a browser, which the WebSockets of the engine connect through instead. The runtime of the platform provides it, and a port brings its own.
typedef struct HaylenPlatformWebSocketsTable {
    // Opens a connection to a `ws://` or `wss://` address that offers the subprotocols, and reports what happens to it through the callback on the frame thread until the connection closes or the one who opened it releases it.
    HaylenResult (*open)(void* self, HaylenString url, const HaylenString* protocols, size_t protocolsCount, HaylenCallback events, HaylenObject* result, HaylenError* error);
} HaylenPlatformWebSocketsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPlatformPeerConnectionsTable`.
static const char HAYLEN_PLATFORM_PEER_CONNECTIONS_SERVICE[] = "haylen.platform.PeerConnections";

// The WebRTC connections of a platform, each one between this device and one other player, with three data channels: one that delivers every message once and in order, one that delivers every message once in any order and one that delivers a message at most once. Both sides make the channels themselves, so neither announces them to the other. The WebRTC sessions of the engine connect through it, and the app carries the signals of each connection to the other side, such as through its server. The runtime of the web provides it with the WebRTC of the browser, the plugin `haylen.net.webrtc` of the engine provides it on the other platforms, and a port brings its own.
typedef struct HaylenPlatformPeerConnectionsTable {
    // Makes a connection with the configuration of its network, which starts once `offer` asks it to on one side and the first signal of that side reaches the other, and reports what happens to it through the callback on the frame thread until it closes or the one who opened it releases it.
    HaylenResult (*open)(void* self, HaylenString configuration, HaylenCallback events, HaylenObject* result, HaylenError* error);
} HaylenPlatformPeerConnectionsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPlatformWebTransportsTable`.
static const char HAYLEN_PLATFORM_WEB_TRANSPORTS_SERVICE[] = "haylen.platform.WebTransports";

// The WebTransport client of a platform, whose connections reach a server over HTTP/3, each one a session with any number of streams, which either side opens, and with datagrams. The WebTransport connections and sessions of the engine connect through it. The runtime of the web provides it with the WebTransport of the browser, the plugin `haylen.net.quic` of the engine provides it over QUIC on the other platforms, and a port brings its own.
typedef struct HaylenPlatformWebTransportsTable {
    // Opens a session and reports what happens to it through the callback on the frame thread until it closes or the one who opened it releases it.
    HaylenResult (*open)(void* self, const HaylenPlatformWebTransportsRequest* request, HaylenCallback events, HaylenObject* result, HaylenError* error);
} HaylenPlatformWebTransportsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPlatformNativeViewsTable`.
static const char HAYLEN_PLATFORM_NATIVE_VIEWS_SERVICE[] = "haylen.platform.NativeViews";

// The native views that a GUI shows inside its `nativeView` nodes, each one a view of a plugin that the platform places where the node lies, under or over the rest of the GUI, and that follows the node in its layout, scroll, clip, opacity and transform through the frames that the engine sends it once per frame on the frame thread. The platform makes each view through the factory that the plugin added for its name, and a view that the platform cannot show in the mode of its node fails with the reason.
typedef struct HaylenPlatformNativeViewsTable {
    // Returns how the platform stacks the native views of the window of the app and of the windows of its outputs, which stays the same while the window of the app lives.
    uint32_t (*getStacking)(void* self);
    // Opens an overlay for the `overlays` stacking in the window of the app or of an output, which shows once its first frame arrives.
    HaylenResult (*openOverlay)(void* self, uint32_t output, HaylenObject* result, HaylenError* error);
    // Makes a view of a plugin and reports what happens to it through the callback on the frame thread until the one who made it releases it. The view shows once its first frame arrives.
    HaylenResult (*create)(void* self, HaylenCallback events, const HaylenPlatformNativeViewsOptions* options, HaylenObject* result, HaylenError* error);
} HaylenPlatformNativeViewsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPlatformTurnScreenTable`.
static const char HAYLEN_PLATFORM_TURN_SCREEN_SERVICE[] = "haylen.platform.TurnScreen";

// The screen that asks the person to turn the device, on a platform whose system may turn and resize the window of an app with the device and the person, whatever orientations the app takes, as iPadOS always does and Android does on large screens. While the system leaves the shape of the window free, the engine fits the design of an app of one orientation into a window of the other shape, and covers the window with this screen while such a window fills its screen, where only turning the device gives the app its shape.
typedef struct HaylenPlatformTurnScreenTable {
    // Answers whether the system leaves the shape of the window free now, which may change while the app runs, such as when a foldable device opens its large screen.
    bool (*isWindowShapeFree)(void* self);
    // Answers whether the window covers its whole screen, so the person gives it another shape only by turning the device.
    bool (*isWindowFillingScreen)(void* self);
    // Covers the window with the screen, which takes the input of the pointer and the touches until it hides, or replaces what it shows.
    HaylenResult (*show)(void* self, const HaylenPlatformTurnScreenRequest* request, HaylenError* error);
    // Removes the screen from the window.
    void (*hide)(void* self);
} HaylenPlatformTurnScreenTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPlatformStartScreenTable`.
static const char HAYLEN_PLATFORM_START_SCREEN_SERVICE[] = "haylen.platform.StartScreen";

// The screen of a platform that covers an app from its launch to its first complete frame and shows how much of the start downloaded, such as the loading page of a site. The content that the app needs before it starts then goes on in the bar that the person already looks at, instead of in a second one.
typedef struct HaylenPlatformStartScreenTable {
    // Shows how much of the content that the start waits for came, and answers whether the screen still covers the app and shows it, since the engine otherwise shows the progress itself. The engine asks in every frame while the content downloads, and stops once a download failed, when the person has something to read and to decide.
    bool (*showProgress)(void* self, uint64_t receivedBytes, uint64_t totalBytes);
} HaylenPlatformStartScreenTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPlatformWindowSizeTable`.
static const char HAYLEN_PLATFORM_WINDOW_SIZE_SERVICE[] = "haylen.platform.WindowSize";

// The size of a window that the app may ask for on a platform without a desktop to place it on, such as a window of visionOS in the space around the person.
typedef struct HaylenPlatformWindowSizeTable {
    // Asks the system for the size of the window, which the system may change within its own limits. The window reports the size it took as it resizes.
    void (*requestSize)(void* self, HaylenVec2 points);
} HaylenPlatformWindowSizeTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPlatformWindowRequestsTable`.
static const char HAYLEN_PLATFORM_WINDOW_REQUESTS_SERVICE[] = "haylen.platform.WindowRequests";

// The requests that owners other than the app make of the window that the app shares with them, such as a video player that keeps the screen on, a capture that locks the orientation or a tool that shows a cursor of its own. Each resource combines the value of the app with the requests by a written rule: the screen stays on while any request asks for it, the frame rate is the fastest that the app or a request asks for, where 0 is the fastest, and the newest request that lasts decides fullscreen, the mode of the mouse, the cursor, the orientation lock, the status bar and the navigation bar. The window takes the value of the app back once no request of a resource lasts, and a call of the app that a request holds answers `denied`. The engine provides it for the window of every app.
typedef struct HaylenPlatformWindowRequestsTable {
    // Adds a request of fullscreen, and answers once on the frame thread, during the call or at a later frame, with `granted` once the window applied what the requests combine to, or with the state and the sentence that say why it did not, such as a browser that goes fullscreen only shortly after an input of the person.
    HaylenResult (*addFullscreen)(void* self, const HaylenPlatformWindowRequestsFullscreenRequest* request, HaylenCallback answer, HaylenHandle* result, HaylenError* error);
    // Adds a request of a mode of the mouse, and answers like `addFullscreen`, with `unsupported` and the sentence that says why for a mode that the platform cannot keep, such as a phone without a pointer that an app controls.
    HaylenResult (*addMouseMode)(void* self, const HaylenPlatformWindowRequestsMouseModeRequest* request, HaylenCallback answer, HaylenHandle* result, HaylenError* error);
    // Adds a request of the cursor over the window, which shows at once.
    HaylenResult (*addCursor)(void* self, const HaylenPlatformWindowRequestsCursorRequest* request, HaylenHandle* result, HaylenError* error);
    // Adds a request of an orientation lock, and answers like `addFullscreen`, with `granted` once the window turned to an orientation of the lock, or with `unsupported` and the sentence that says why where the system keeps the orientation of the window itself.
    HaylenResult (*addOrientationLock)(void* self, const HaylenPlatformWindowRequestsOrientationLockRequest* request, HaylenCallback answer, HaylenHandle* result, HaylenError* error);
    // Adds a request of how the status bar shows, which applies at once where the platform has a status bar.
    HaylenResult (*addStatusBar)(void* self, const HaylenPlatformWindowRequestsStatusBarRequest* request, HaylenHandle* result, HaylenError* error);
    // Adds a request that shows or hides the navigation bar, which applies at once where the platform has a navigation bar.
    HaylenResult (*addNavigationBar)(void* self, const HaylenPlatformWindowRequestsNavigationBarRequest* request, HaylenHandle* result, HaylenError* error);
    // Adds a request that keeps the screen on, and answers like `addFullscreen`, with `denied` where a browser refuses its wake lock, such as for a page that hides.
    HaylenResult (*addKeepScreenOn)(void* self, const HaylenPlatformWindowRequestsKeepScreenOnRequest* request, HaylenCallback answer, HaylenHandle* result, HaylenError* error);
    // Adds a request of a frame rate, which the window runs at from the next frame while no faster rate is asked for.
    HaylenResult (*addFrameRate)(void* self, const HaylenPlatformWindowRequestsFrameRateRequest* request, HaylenHandle* result, HaylenError* error);
    // Removes a request before its owner ends, and applies at once what the requests that remain and the app combine to.
    HaylenResult (*remove)(void* self, HaylenHandle request, HaylenError* error);
} HaylenPlatformWindowRequestsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPlatformLinksTable`.
static const char HAYLEN_PLATFORM_LINKS_SERVICE[] = "haylen.platform.Links";

// The links of a platform that starts a new process of the app for every link, as Windows and Linux do, whose new process hands its link to the instance of the app that runs.
typedef struct HaylenPlatformLinksTable {
    // Hands a link to the instance of the app that runs already, so the new process ends once the instance took it.
    bool (*forward)(void* self, HaylenString identifier, HaylenString url);
    // Takes the links that later processes of the app forward, for as long as the process runs, and hands each one to the app that runs.
    HaylenResult (*listen)(void* self, HaylenString identifier, HaylenError* error);
} HaylenPlatformLinksTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPlatformSystemFontsTable`.
static const char HAYLEN_PLATFORM_SYSTEM_FONTS_SERVICE[] = "haylen.platform.SystemFonts";

// The fonts of the system, which draw the characters that no font of the app holds, as the platform hands them to apps.
typedef struct HaylenPlatformSystemFontsTable {
    // Finds the face of the system that draws a character, which needs no face that holds bitmaps alone.
    void (*find)(void* self, uint32_t codePoint, HaylenPlatformSystemFontsFace* result);
    // Reads the font file of a face that `find` found.
    HaylenResult (*read)(void* self, const HaylenPlatformSystemFontsFace* face, HaylenBytes* result, HaylenError* error);
} HaylenPlatformSystemFontsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPlatformSystemTable`.
static const char HAYLEN_PLATFORM_SYSTEM_SERVICE[] = "haylen.platform.System";

// What the platform is and what the device and its operating system are, which the runtime of every platform provides.
typedef struct HaylenPlatformSystemTable {
    // Answers the name of the platform, which `haylen.platform` reports, such as `macos` or the platform of a port.
    HaylenString (*getName)(void* self);
    // Answers what the device and its operating system are, which the platform reads once in the process. The engine adds the processor architecture of its build and the name of the GPU of its graphics device.
    HaylenResult (*getInfo)(void* self, HaylenPlatformSystemInfo* result, HaylenError* error);
    // Answers whether the device has a mouse or a touch screen, which TVs and consoles lack.
    bool (*hasPointerDevice)(void* self);
    // Answers whether the keyboard of the platform repeats a held key as presses that are repeats, at the delay and the rate of the settings of the system.
    bool (*hasKeyRepeats)(void* self);
    // Answers whether the screens of the system go back as a finger drags them from the edge where the interface starts, and the system leaves that gesture to the app, as on iPhones and iPads.
    bool (*hasEdgeBack)(void* self);
} HaylenPlatformSystemTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPlatformUserDataTable`.
static const char HAYLEN_PLATFORM_USER_DATA_SERVICE[] = "haylen.platform.UserData";

// The folders where the platform keeps the files of each app, which the runtime of every platform provides and the storage of the engine reads and writes.
typedef struct HaylenPlatformUserDataTable {
    // Answers the folder of the user data of an app.
    HaylenResult (*getFolder)(void* self, HaylenString identifier, HaylenString* result, HaylenError* error);
    // Answers the folder of the files of an app that the engine can make again, such as the pipelines that the GPU driver compiled, which the platform keeps out of its backups and may delete while the app does not run.
    HaylenResult (*getCacheFolder)(void* self, HaylenString identifier, HaylenString* result, HaylenError* error);
    // Commits the user data where the platform saves it only on request, such as the database of a browser, and does nothing where every write is saved.
    HaylenResult (*persist)(void* self, HaylenError* error);
    // Answers why the apps cannot use their user data now, such as a web page whose user data another tab of the site holds. The storage of an app that starts then refuses every call with it.
    HaylenResult (*getRefusal)(void* self, HaylenString* result, HaylenError* error);
} HaylenPlatformUserDataTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPlatformSystemStateTable`.
static const char HAYLEN_PLATFORM_SYSTEM_STATE_SERVICE[] = "haylen.platform.SystemState";

// What the system tells the engine whenever it changes, which the runtime of every platform reports from any thread and the engine reads on the frame thread: the theme, the battery, the power saving mode, the thermal state, the time zone, the languages of the person and the accessibility settings, which belong to the process so every app that starts reads the last report, and the memory warnings, the links that open the app and the actions of the screen reader. The plugin of the runtime provides it.
typedef struct HaylenPlatformSystemStateTable {
    // Reports the theme.
    void (*setTheme)(void* self, uint32_t theme);
    // Reports the battery.
    HaylenResult (*setBattery)(void* self, const HaylenPlatformSystemStateBattery* battery, HaylenError* error);
    // Reports the power saving mode.
    void (*setPowerSaving)(void* self, uint32_t mode);
    // Reports the thermal state.
    void (*setThermalState)(void* self, uint32_t state);
    // Reports the time zone.
    HaylenResult (*setTimeZone)(void* self, HaylenString zone, HaylenError* error);
    // Reports the languages the person prefers. A text that is no language tag is left out with a warning, and the canonical form of each tag stays once.
    HaylenResult (*setLanguages)(void* self, const HaylenPlatformSystemStateLanguages* languages, HaylenError* error);
    // Reports the accessibility settings.
    HaylenResult (*setAccessibilitySettings)(void* self, const HaylenPlatformSystemStateAccessibilitySettings* settings, HaylenError* error);
    // Tells that the device runs short of memory, which the app hears at its next frame.
    void (*raiseMemoryWarning)(void* self, uint32_t level);
    // Hands over a link that opened the app or reached it while it runs, which the app hears as `linkOpened`.
    HaylenResult (*receiveLink)(void* self, HaylenString url, HaylenError* error);
    // Tells where the files lie that the person drags from the system over the window of the app, which the app hears as `filesDragged`. A platform that tells of a drag only as it ends calls it never.
    HaylenResult (*moveFileDrag)(void* self, HaylenVec2 position, HaylenError* error);
    // Tells that the files that the person dragged over the window left it, or fell without one that the app takes, so no `receiveFileDrop` follows.
    HaylenResult (*leaveFileDrag)(void* self, HaylenError* error);
    // Hands over the files that the person dropped on the window of the app, which the app that plays hears together as one `filesDropped`.
    HaylenResult (*receiveFileDrop)(void* self, const HaylenPlatformSystemStateFileDrop* drop, HaylenError* error);
    // Hands over an action of the screen reader, which the interface of the app takes at its next frame.
    HaylenResult (*performAccessibility)(void* self, const HaylenPlatformSystemStateAccessibilityAction* action, HaylenError* error);
    // Answers a number that grows with every report that changes the theme, the battery, the power saving mode, the thermal state, the time zone, the languages or the accessibility settings, so the engine reads them again only when it grew.
    uint64_t (*getRevision)(void* self);
    // Answers the theme as the platform last reported it, light before any report.
    uint32_t (*getTheme)(void* self);
    // Answers the battery as the platform last reported it.
    void (*getBattery)(void* self, HaylenPlatformSystemStateBattery* result);
    // Answers the power saving mode as the platform last reported it.
    uint32_t (*getPowerSaving)(void* self);
    // Answers the thermal state as the platform last reported it.
    uint32_t (*getThermalState)(void* self);
    // Answers the time zone as the platform last reported it.
    HaylenResult (*getTimeZone)(void* self, HaylenString* result, HaylenError* error);
    // Answers the languages the person prefers as the platform last reported them.
    HaylenResult (*getLanguages)(void* self, HaylenPlatformSystemStateLanguages* result, HaylenError* error);
    // Answers the accessibility settings as the platform last reported them.
    HaylenResult (*getAccessibilitySettings)(void* self, HaylenPlatformSystemStateAccessibilitySettings* result, HaylenError* error);
} HaylenPlatformSystemStateTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPlatformCrashReportsTable`.
static const char HAYLEN_PLATFORM_CRASH_REPORTS_SERVICE[] = "haylen.platform.CrashReports";

// The native crashes of the process, which the runtime of the platform catches into a small JSON report that the next start of the app reads. A report holds the reason of the crash and the context that the frame thread published last, and the crash then goes on to the handler that was there before, so the crash reporters of the system and of plugins still see the real crash.
typedef struct HaylenPlatformCrashReportsTable {
    // Points the reports at the file of the app that plays, replacing the file of an earlier app of the process.
    HaylenResult (*setReport)(void* self, HaylenString path, HaylenError* error);
    // Answers the size of the largest context that a report keeps, which the handlers set aside before any crash.
    uint64_t (*getContextRoom)(void* self);
    // Publishes the JSON object that a report carries as its context, or an empty object in its place for a context larger than the room of `getContextRoom`.
    void (*setContext)(void* self, HaylenString json);
} HaylenPlatformCrashReportsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPlatformDisplaysTable`.
static const char HAYLEN_PLATFORM_DISPLAYS_SERVICE[] = "haylen.platform.Displays";

// The displays that plugins add to the displays of the engine, such as the car display of CarPlay or of Android Auto. A display of a plugin is listed and published like a display of the system, the app opens an output on it, and its input reaches the input of the engine with the id of the display. A display stays across the engines of the process until its plugin removes it or its owner ends.
typedef struct HaylenPlatformDisplaysTable {
    // Adds a display under an owner, which the engine lists and publishes as connected in its next frame. The display stays across the engines that start in the process, until `remove` or the end of its owner takes it out, so a display that lasts as long as the process belongs to an owner of the process or to none.
    HaylenResult (*add)(void* self, const HaylenPlatformDisplaysDescription* description, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Changes what a display tells, such as its size, its work area or its appearance, which the engine publishes as changed in its next frame. Fails with `invalid` for a description with another id than the one of the display.
    HaylenResult (*update)(void* self, HaylenHandle display, const HaylenPlatformDisplaysDescription* description, HaylenError* error);
    // Tells whether a display shows the app now.
    HaylenResult (*setPresence)(void* self, HaylenHandle display, uint32_t presence, HaylenError* error);
    // Hands the engine an input that a display received, which reaches the input of the engine in its next frame.
    HaylenResult (*postInput)(void* self, HaylenHandle display, const HaylenPlatformDisplaysInput* input, HaylenError* error);
    // Removes a display, which ends its output as `disconnected` in the next frame of the engine.
    HaylenResult (*remove)(void* self, HaylenHandle display, HaylenError* error);
} HaylenPlatformDisplaysTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPlatformEventQueueTable`.
static const char HAYLEN_PLATFORM_EVENT_QUEUE_SERVICE[] = "haylen.platform.EventQueue";

// The events of the window and of the player that the runtime of every platform hands the engine: keys, text, the mouse, touches, the edits of native text fields and what happens to the window and the app. Positions are in the pixels of the framebuffer. The engine provides it, and the runtime of every platform posts the events it receives from any thread.
typedef struct HaylenPlatformEventQueueTable {
    // Queues an event, which the player handles at its next frame.
    HaylenResult (*post)(void* self, const HaylenPlatformEventQueueEvent* event, HaylenError* error);
    // Hands an event to the player at once, or at its next frame while the debugger halts the app.
    HaylenResult (*handle)(void* self, const HaylenPlatformEventQueueEvent* event, HaylenError* error);
} HaylenPlatformEventQueueTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPlatformSystemVideoDecodersTable`.
static const char HAYLEN_PLATFORM_SYSTEM_VIDEO_DECODERS_SERVICE[] = "haylen.platform.SystemVideoDecoders";

// The decoders of video files of the platform, such as AVFoundation on Apple platforms, the media codecs of Android and Media Foundation on Windows, which open every video file that no decoder of `haylen.graphics.VideoDecoders` recognizes.
typedef struct HaylenPlatformSystemVideoDecodersTable {
    // Opens a reader of the video file that a package reader reads, on a worker of the I/O pool, so several may open at once. The reader of the video takes the package reader and releases it with itself, and a call that fails releases the package reader at once.
    HaylenResult (*open)(void* self, HaylenObject file, HaylenString path, HaylenObject* result, HaylenError* error);
} HaylenPlatformSystemVideoDecodersTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPlatformAudioRouteTable`.
static const char HAYLEN_PLATFORM_AUDIO_ROUTE_SERVICE[] = "haylen.platform.AudioRoute";

// The route of the system audio output: the speakers it plays, on a platform whose audio session opens fewer channels than the route has unless an app asks for them, such as iOS, iPadOS, tvOS and visionOS, and whether headphones play it, which binaural voices follow. The mixer asks for the channels of its layout, or for every channel of the route when its layout follows the output, before it opens the output, opens the output again when a change of the route leaves it with other speakers, and asks for the headphones when it starts, when the app becomes active and whenever the route changes.
typedef struct HaylenPlatformAudioRouteTable {
    // Returns the most channels that the route of the output plays now, or 0 where the output opens with every channel of its route by itself, so the mixer asks for none.
    uint32_t (*getChannels)(void* self);
    // Asks the system to open the output with the channels, at most those of the route, which the output takes the next time it opens. The mixer asks on the thread that opens the output, once the audio session of the app is active, and only where `getChannels` answers more than 0.
    HaylenResult (*request)(void* self, uint32_t channels, HaylenError* error);
    // Counts the changes of the route that the audio library of the engine does not hear itself, such as headphones that the person plugs into the jack of the same sound card, which the mixer reads once per frame and handles as a change of the route. A route whose changes the audio library hears answers 0.
    uint32_t (*getChanges)(void* self);
    // Returns whether headphones play the route of the output now, as the system names the kind of the device that plays it, and `unknown` for a device whose kind the system does not name.
    uint32_t (*getHeadphones)(void* self);
} HaylenPlatformAudioRouteTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPlatformAudioSessionTable`.
static const char HAYLEN_PLATFORM_AUDIO_SESSION_SERVICE[] = "haylen.platform.AudioSession";

// The audio session of the system, on a platform where the system decides how the sound of an app shares the speakers with the sound of other apps, such as the audio session of iOS, iPadOS, tvOS, visionOS and Mac Catalyst, the audio focus of Android and the audio session of a web page in a browser that has one. The audio plugin combines the requests of the owners of the app into one state, which it applies when it starts, whenever the state changes and once an interruption ends, so the system session follows the requests and the audio library of the engine never sets it.
typedef struct HaylenPlatformAudioSessionTable {
    // Sets the session of the system to the state, such as the category, the mode and the options of the audio session and its activation on Apple platforms, and the audio focus, the usage and the mode of the audio manager on Android. An inactive state lets the sound of other apps play, while the output of the app keeps running.
    HaylenResult (*apply)(void* self, const HaylenPlatformAudioSessionState* state, HaylenError* error);
    // Asks the system for the sound that an interruption took, with the session that was applied last, also while the app plays in the background, and answers once on the frame thread: `granted` once the system gave the sound to the app, and `denied` with the sentence that says why while another app or a call keeps it. The answer always comes, also from a system that never tells that it refuses.
    HaylenResult (*endInterruption)(void* self, HaylenCallback answer, HaylenError* error);
} HaylenPlatformAudioSessionTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPlatformNativeViewMakersTable`.
static const char HAYLEN_PLATFORM_NATIVE_VIEW_MAKERS_SERVICE[] = "haylen.platform.NativeViewMakers";

// The makers of the native views of plugins that plugins add in any language that calls C, such as the engine part of a plugin on a desktop, which the platforms that show the views of engine parts ask for the view of a `nativeView` node. A view of a plugin holds one maker at a time.
typedef struct HaylenPlatformNativeViewMakersTable {
    // Makes the view of the plugin with the maker until it is removed or its owner ends. Fails with `invalid` for an empty plugin or view, or a view that another maker makes.
    HaylenResult (*add)(void* self, HaylenString plugin, HaylenString view, HaylenObject maker, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a maker, while the views that it made stay until their nodes let them go.
    HaylenResult (*remove)(void* self, HaylenHandle maker, HaylenError* error);
} HaylenPlatformNativeViewMakersTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPlatformNativeCallsTable`.
static const char HAYLEN_PLATFORM_NATIVE_CALLS_SERVICE[] = "haylen.platform.NativeCalls";

// The native parts of plugins in the language of the platform, such as Swift, Kotlin or JavaScript, which answer the calls of apps through `haylen.platform.NativeReplies` from any thread. A runtime provides it where its platform runs such parts, and the engine answers every call of a platform without it with the code `noHandler`, after the handlers of `haylen.platform.BridgeHandlers` had their turn.
typedef struct HaylenPlatformNativeCallsTable {
    // Returns the plugins whose native part the platform loaded, which stay valid until the next call.
    HaylenResult (*getPlugins)(void* self, HaylenPlatformNativeCallsPlugins* result, HaylenError* error);
    // Hands a call to the handlers of the platform, which answer it exactly once through `haylen.platform.NativeReplies`. A method without a handler answers with the code `noHandler`.
    HaylenResult (*dispatch)(void* self, const HaylenPlatformNativeCallsCall* call, HaylenError* error);
    // Tells the handler of a call that the app gave it up.
    HaylenResult (*cancel)(void* self, uint64_t id, HaylenError* error);
    // Hands the platform the record of a failure that stopped the app, for an embedder that follows the errors of the app, such as the page of a browser or a player without a screen that exits with a failure. The native parts of plugins hear the failure as the event `appErrorRaised` through `deliver`.
    HaylenResult (*reportError)(void* self, HaylenString report, HaylenError* error);
    // Hands an event of the engine to the native listeners of its name, which `addListener` of `haylen.platform.NativeReplies` added.
    HaylenResult (*deliver)(void* self, HaylenString event, HaylenString payload, HaylenError* error);
} HaylenPlatformNativeCallsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPlatformScreensTable`.
static const char HAYLEN_PLATFORM_SCREENS_SERVICE[] = "haylen.platform.Screens";

// The screens of plugins in the language of the platform, such as a paywall, a sign-in flow or a payment page, which show over the app until they end with one result through `haylen.platform.NativeReplies`. A runtime provides it where its platform shows such screens, and the engine ends every screen of a platform without it with the code `noHandler`.
typedef struct HaylenPlatformScreensTable {
    // Opens the screen over the app, which the engine covered already, and ends it exactly once with the same id, with its result or a failure, such as `cancelled` when the person closed it, `notActive` when the platform cannot present it now or `unsupported`.
    HaylenResult (*open)(void* self, const HaylenPlatformScreensRequest* request, HaylenError* error);
    // Dismisses a screen that the app gave up, where the platform can, which still ends it once it is gone.
    HaylenResult (*cancel)(void* self, uint64_t id, HaylenError* error);
} HaylenPlatformScreensTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPlatformNativeRepliesTable`.
static const char HAYLEN_PLATFORM_NATIVE_REPLIES_SERVICE[] = "haylen.platform.NativeReplies";

// What the native parts of plugins answer the engine, which the runtime of every platform hands over from any thread: the results of calls, their events and the ends of screens. Results and events that arrive while no app runs are dropped, besides the events that engine parts keep for the next app, and the end of a screen waits for the next app. The plugin of the runtime provides it.
typedef struct HaylenPlatformNativeRepliesTable {
    // Answers a call of `haylen.platform.NativeCalls`.
    HaylenResult (*resolve)(void* self, const HaylenPlatformNativeRepliesReply* reply, HaylenError* error);
    // Sends an event of a plugin to the app. Fails with `invalid` for an event without a name.
    HaylenResult (*emit)(void* self, const HaylenPlatformNativeRepliesEvent* event, HaylenError* error);
    // Ends a screen of `haylen.platform.Screens`.
    HaylenResult (*finishScreen)(void* self, const HaylenPlatformNativeRepliesReply* reply, HaylenError* error);
    // Ends a screen that the platform kept across the end of the process, which the next app hears with the state it kept.
    HaylenResult (*restoreScreen)(void* self, const HaylenPlatformNativeRepliesRestored* restored, HaylenError* error);
    // Hears an event of the engine for a native part, so every engine from then on hands the event to the platform through `deliver` of `haylen.platform.NativeCalls`, until `removeListener` or the end of the owner takes the listener out. An event reaches the platform while any listener of its name remains.
    HaylenResult (*listen)(void* self, HaylenString event, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a listener.
    HaylenResult (*removeListener)(void* self, HaylenHandle listener, HaylenError* error);
} HaylenPlatformNativeRepliesTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPlatformBridgeTable`.
static const char HAYLEN_PLATFORM_BRIDGE_SERVICE[] = "haylen.platform.Bridge";

// The calls to the methods of plugins, their screens and their events, for code that is no script, such as a language runtime or a plugin that builds on the native part of another one. A plugin answers through `haylen.platform.BridgeHandlers` or a native part of its platform, and sends its events through `haylen.platform.NativeReplies`.
typedef struct HaylenPlatformBridgeTable {
    // Calls a method, which the handlers of the engine and of `haylen.platform.BridgeHandlers` answer before the native parts of the platform. The callback runs once in a later frame with the answer, such as a failure with the code `noHandler` for a method that nothing answers, and never after the call was given up.
    HaylenResult (*call)(void* self, const HaylenPlatformBridgeCall* call, HaylenCallback answer, HaylenHandle* result, HaylenError* error);
    // Opens a screen of a plugin over the app, one at a time. The callback runs once with the result of the screen or a failure, such as `cancelled` when the person closed it, `busy` while another screen shows or `noHandler` on a platform without the screen, and never after the screen was given up.
    HaylenResult (*openScreen)(void* self, const HaylenPlatformBridgeScreen* screen, HaylenCallback answer, HaylenHandle* result, HaylenError* error);
    // Gives up a call or a screen, which its plugin hears.
    HaylenResult (*cancel)(void* self, HaylenHandle call, HaylenError* error);
    // Listens to the events of a name, such as `camera.frameReady`, from the native parts and the engine parts of plugins. The first listener of a name hears the retained events that wait for it.
    HaylenResult (*listen)(void* self, HaylenString event, HaylenCallback listener, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a listener.
    HaylenResult (*removeListener)(void* self, HaylenHandle listener, HaylenError* error);
} HaylenPlatformBridgeTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPlatformEmbeddedAppsTable`.
static const char HAYLEN_PLATFORM_EMBEDDED_APPS_SERVICE[] = "haylen.platform.EmbeddedApps";

// The apps that this app runs inside it, each with an engine, a package, services and storage of its own over a surface that this app shows as a texture, such as the preview of an editor, a mini game or an app that a plugin downloaded. An error, a code that never ends or a quit of an embedded app stops it alone.
typedef struct HaylenPlatformEmbeddedAppsTable {
    // Opens an app package as an embedded app, which stays stopped until `start`. It ends with its owner, with `close` and with this app. Fails with `notFound` when nothing is at the path and with `invalid` for a surface, a budget, a bus or an address that no embedded app takes.
    HaylenResult (*open)(void* self, const HaylenPlatformEmbeddedAppsOptions* options, HaylenCallback listener, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Starts the app from its package, which it reads again. A package that cannot run shows the error screen of the app in its texture. Fails with `invalid` while the app runs.
    HaylenResult (*start)(void* self, HaylenHandle app, HaylenError* error);
    // Stops the app, whose texture keeps its last frame.
    HaylenResult (*stop)(void* self, HaylenHandle app, HaylenError* error);
    // Stops the app when it runs and starts it again from its package.
    HaylenResult (*restart)(void* self, HaylenHandle app, HaylenError* error);
    // Sends the app to the background, where it runs as its `haylen.json` says that an app in the background runs.
    HaylenResult (*pause)(void* self, HaylenHandle app, HaylenError* error);
    // Brings an app that `pause` sent to the background back.
    HaylenResult (*resume)(void* self, HaylenHandle app, HaylenError* error);
    // Gives the app another surface, which the app hears as a resize of its window. A surface of another size in pixels draws into another texture, which `getTexture` returns from then on.
    HaylenResult (*setSurface)(void* self, HaylenHandle app, const HaylenPlatformEmbeddedAppsSurface* surface, HaylenError* error);
    // Gives the app the input of the player, as a window that gains the focus. A `runtimeView` of the UI does it for the app that it shows.
    HaylenResult (*focus)(void* self, HaylenHandle app, HaylenError* error);
    // Takes the input of the player away from the app, which lets go of every key, button and finger that went down in it.
    HaylenResult (*blur)(void* self, HaylenHandle app, HaylenError* error);
    // Tells where this app shows the surface, which places the text field that the app edits for the input methods and the on-screen keyboard of the system.
    HaylenResult (*setPlacement)(void* self, HaylenHandle app, HaylenRect area, HaylenError* error);
    // Hands the app an event of the player in the pixels of its surface, which it hears at the start of its next frame. An app that does not run hears none.
    HaylenResult (*postInput)(void* self, HaylenHandle app, const HaylenPlatformEventQueueEvent* event, HaylenError* error);
    // Sends the app a message, which it hears at the start of its next frame through `embedded.on` or `haylen.platform.HostApp`. Fails with `invalid` while the app does not run.
    HaylenResult (*send)(void* self, HaylenHandle app, HaylenString name, HaylenString data, HaylenError* error);
    // Returns what the app is now.
    HaylenResult (*getState)(void* self, HaylenHandle app, HaylenPlatformEmbeddedAppsState* result, HaylenError* error);
    // Returns the texture that the app draws into, which `haylen.graphics2d.DrawLists2D` draws and whose object of `getInstance` a script takes. It keeps the last frame of an app that stopped.
    HaylenResult (*getTexture)(void* self, HaylenHandle app, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Ends the app and lets go of its texture.
    HaylenResult (*close)(void* self, HaylenHandle app, HaylenError* error);
} HaylenPlatformEmbeddedAppsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPlatformHostAppTable`.
static const char HAYLEN_PLATFORM_HOST_APP_SERVICE[] = "haylen.platform.HostApp";

// The app that runs this app inside it, with which this app exchanges messages.
typedef struct HaylenPlatformHostAppTable {
    // Sends the app around this one a message, which it hears once the frame of this app ended.
    HaylenResult (*send)(void* self, HaylenString name, HaylenString data, HaylenError* error);
    // Listens to the messages of the app around this one, which arrive at the start of a frame.
    HaylenResult (*listen)(void* self, HaylenCallback listener, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a listener.
    HaylenResult (*removeListener)(void* self, HaylenHandle listener, HaylenError* error);
} HaylenPlatformHostAppTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPlatformBridgeHandlersTable`.
static const char HAYLEN_PLATFORM_BRIDGE_HANDLERS_SERVICE[] = "haylen.platform.BridgeHandlers";

// The handlers of the calls of apps that plugins add in any language that calls C, such as the engine part of a plugin on a desktop, which answer before the native parts of the platform on every platform. A method holds one handler at a time.
typedef struct HaylenPlatformBridgeHandlersTable {
    // Answers the calls of the method with the handler until it is removed or its owner ends. Fails with `invalid` for an empty method or a method that another handler answers.
    HaylenResult (*add)(void* self, HaylenString method, HaylenObject handler, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a handler.
    HaylenResult (*remove)(void* self, HaylenHandle handler, HaylenError* error);
    // Returns the handler that answers the calls of a method, which the engine hands every call of the app to before the native parts of the platform, or none for a method that no handler answers.
    HaylenObject (*find)(void* self, HaylenString method);
} HaylenPlatformBridgeHandlersTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPlatformReloadHandlersTable`.
static const char HAYLEN_PLATFORM_RELOAD_HANDLERS_SERVICE[] = "haylen.platform.ReloadHandlers";

// The handlers that decide how the changed files of a folder or an extension reload in development, before the rules of hot reload and the handlers added before them. Hot reload watches the files of their folders and extensions, and the development server pushes them by the same rules.
typedef struct HaylenPlatformReloadHandlersTable {
    // Hands the changed files of the folder, of the extension or of both to the handler until it is removed or its owner ends. Fails with `invalid` for neither a folder nor an extension, a folder outside the source and the content of the app and its plugins and an extension without its dot.
    HaylenResult (*add)(void* self, HaylenString folder, HaylenString extension, HaylenObject handler, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a handler.
    HaylenResult (*remove)(void* self, HaylenHandle handler, HaylenError* error);
} HaylenPlatformReloadHandlersTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPlatformDebugChannelTable`.
static const char HAYLEN_PLATFORM_DEBUG_CHANNEL_SERVICE[] = "haylen.platform.DebugChannel";

// The way of the debugger of a language runtime to its client in development, the editor that `haylen app run --debugger-port` serves through the development server, whose messages reach the runtime through `haylen.core.Application`. Outside development nothing listens, and the frames never halt.
typedef struct HaylenPlatformDebugChannelTable {
    // Hands a message to the debugger client, the JSON text of a response or an event of the Debug Adapter Protocol, such as the event `stopped` of a breakpoint, while a client is connected.
    HaylenResult (*send)(void* self, HaylenString message, HaylenError* error);
    // Answers whether the frames of the app may halt, such as at a breakpoint, which a page, whose one thread delivers every message, and an app outside development never do.
    bool (*canHalt)(void* self);
    // Keeps the platform responsive while the runtime holds the code of the app halted and hands the runtime the messages of the client that arrived, and answers whether the halt must end, such as when the window closes. Each call waits a few milliseconds before it answers, so the runtime calls it in a loop until the client lets the app go on or the call answers true. A failure, such as one of the messages it hands over, ends the halt too.
    HaylenResult (*pumpHalted)(void* self, bool* result, HaylenError* error);
} HaylenPlatformDebugChannelTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPlatformScreenOpenersTable`.
static const char HAYLEN_PLATFORM_SCREEN_OPENERS_SERVICE[] = "haylen.platform.ScreenOpeners";

// The openers of the screens of plugins that plugins add in any language that calls C, which open their screens before the screens of the platform on every platform. A screen of a plugin holds one opener at a time.
typedef struct HaylenPlatformScreenOpenersTable {
    // Opens the screen of the plugin with the opener until it is removed or its owner ends. Fails with `invalid` for an empty plugin or screen, or a screen that another opener opens.
    HaylenResult (*add)(void* self, HaylenString plugin, HaylenString screen, HaylenObject opener, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes an opener.
    HaylenResult (*remove)(void* self, HaylenHandle opener, HaylenError* error);
    // Returns the opener of a screen of a plugin, which the engine hands every screen that the app opens to before the screens of the platform, or none for a screen that no opener opens.
    HaylenObject (*find)(void* self, HaylenString plugin, HaylenString screen);
} HaylenPlatformScreenOpenersTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPlatformStreamsTable`.
static const char HAYLEN_PLATFORM_STREAMS_SERVICE[] = "haylen.platform.Streams";

// The video and audio streams of plugins, such as the frames of a camera or the samples of a microphone, which the app draws and plays by the id of the plugin and the name of the stream. A stream lives as long as the process, so it outlives the apps that restart under it. The plugin of the runtime provides it.
typedef struct HaylenPlatformStreamsTable {
    // Returns the video stream of the plugin with the name, which it opens the first time. Fails with `invalid` for an empty plugin or name, or a stream that is open with another format.
    HaylenResult (*openVideo)(void* self, const HaylenPlatformStreamsVideoOptions* options, HaylenObject* result, HaylenError* error);
    // Returns the audio stream of the plugin with the name, which it opens the first time. Fails with `invalid` for an empty plugin or name, a rate, channel count or capacity of 0 or more than the mixer takes, or a stream that is open with another format.
    HaylenResult (*openAudio)(void* self, const HaylenPlatformStreamsAudioOptions* options, HaylenObject* result, HaylenError* error);
} HaylenPlatformStreamsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPlatformCoversTable`.
static const char HAYLEN_PLATFORM_COVERS_SERVICE[] = "haylen.platform.Covers";

// The covers of the app by native UI of plugins, such as a share sheet or a dialog of the system. While any cover lasts, the app is inactive, halted and muted. Covers belong to the process, so they outlive the apps that restart under them. The plugin of the runtime provides it.
typedef struct HaylenPlatformCoversTable {
    // Covers the app until the cover is released.
    HaylenResult (*cover)(void* self, HaylenObject* result, HaylenError* error);
} HaylenPlatformCoversTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPlatformDataViewsTable`.
static const char HAYLEN_PLATFORM_DATA_VIEWS_SERVICE[] = "haylen.platform.DataViews";

// The data views that plugins in any language that calls C share with the app without a copy, which the calls of `haylen.platform.NativeCalls` carry and the JSON of answers and events names by their tokens. A view lives while a reference to it lasts. The plugin of the runtime provides it.
typedef struct HaylenPlatformDataViewsTable {
    // Allocates a view of zeroed bytes with one reference, which the caller releases.
    HaylenResult (*allocate)(void* self, uint64_t size, varn_dataview** result, HaylenError* error);
    // Takes another reference to a view, which the caller releases.
    HaylenResult (*retain)(void* self, varn_dataview* view, HaylenError* error);
    // Lets go of a reference to a view, which frees the view with its last reference.
    HaylenResult (*release)(void* self, varn_dataview* view, HaylenError* error);
    // Returns the bytes of a view, which stay valid while the caller holds a reference to it.
    HaylenResult (*read)(void* self, varn_dataview* view, HaylenBytes* result, HaylenError* error);
    // Copies bytes into a view at an offset. Fails with `invalid` for bytes that end past the end of the view.
    HaylenResult (*write)(void* self, varn_dataview* view, uint64_t offset, HaylenBytes bytes, HaylenError* error);
    // Returns the token that names a view in the JSON of an answer or an event. The token owns nothing, so the caller keeps the view alive until the call that carries the token returns.
    HaylenResult (*getToken)(void* self, varn_dataview* view, HaylenString* result, HaylenError* error);
} HaylenPlatformDataViewsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPlatformSystemDisplaysTable`.
static const char HAYLEN_PLATFORM_SYSTEM_DISPLAYS_SERVICE[] = "haylen.platform.SystemDisplays";

// The displays of the device and where the window of the app shows among them, which the runtime of every platform provides, since every platform has at least the display that shows the app. The engine lists them with the displays that plugins add through `haylen.platform.Displays`.
typedef struct HaylenPlatformSystemDisplaysTable {
    // Returns every display of the device, at least one, which stay valid until the next call. A device whose system hides some displays until the person lets the app see every screen, as a browser does, lists only the ones it shows.
    HaylenResult (*getDisplays)(void* self, HaylenPlatformSystemDisplaysList* result, HaylenError* error);
    // Returns the id of the display that shows the window of the app.
    HaylenResult (*getWindowDisplayId)(void* self, HaylenString* result, HaylenError* error);
    // Returns whether the device has displays that `getDisplays` leaves out until the person lets the app see every screen.
    bool (*hasUnlistedDisplays)(void* self);
    // Asks the system to list every display of the device, and answers once on the frame thread with `granted` once `getDisplays` holds them, or with `denied` or `unsupported` and the sentence that says why. A platform that lists every display already answers `granted` at once.
    HaylenResult (*requestEveryScreen)(void* self, HaylenCallback answer, HaylenError* error);
    // Returns the content area of the window in points, with y down from the top left corner of the primary display, which is the whole display where the window fills it.
    HaylenResult (*getWindowFrame)(void* self, HaylenRect* result, HaylenError* error);
} HaylenPlatformSystemDisplaysTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPlatformDeviceScreenTable`.
static const char HAYLEN_PLATFORM_DEVICE_SCREEN_SERVICE[] = "haylen.platform.DeviceScreen";

// What the screen of a phone, a tablet, a watch or a TV holds around the app: the safe area, the orientation and its lock, the status bar, the gestures of the system at its edges, a fold, cutouts, a round shape and the ambient mode. The runtime of a platform provides it where its screen has any of them.
typedef struct HaylenPlatformDeviceScreenTable {
    // Returns the insets of the screen area that the interface of the app must avoid.
    void (*getSafeAreaInsets)(void* self, HaylenPlatformEdgeInsets* result);
    // Returns the shape of the screen now, `landscape` or `portrait`.
    uint32_t (*getOrientation)(void* self);
    // Keeps the screen in the orientations of the lock, or frees it for `any`, and answers once on the frame thread with `granted` once the screen keeps them, or with `unsupported` and the sentence that says why where the system keeps the orientation of the window itself.
    HaylenResult (*lockOrientation)(void* self, uint32_t orientation, HaylenCallback answer, HaylenError* error);
    // Shows or hides the status bar with its content color.
    void (*setStatusBar)(void* self, uint32_t value);
    // Returns the height of the status bar, or 0 while none shows.
    float (*getStatusBarHeight)(void* self);
    // Shows the navigation bar of Android, or hides it until a swipe from its edge shows it over the app for a while.
    void (*setNavigationBarVisible)(void* self, bool value);
    // Applies how the gestures of the system at the edges of the screen answer a swipe.
    void (*setSystemGestures)(void* self, uint32_t value);
    // Returns the fold across the window, or a fold that is not present.
    void (*getFold)(void* self, HaylenPlatformDeviceScreenFold* result);
    // Returns the cutouts of the screen over the window, which stay valid until the next call.
    void (*getCutouts)(void* self, HaylenPlatformDeviceScreenCutouts* result);
    // Returns whether the screen is round, such as the screen of a watch, whose corners show nothing.
    bool (*isRound)(void* self);
    // Returns the ambient mode of the screen, in which the platform plays a frame of the app only when the mode changes and when the system asks for an update, about once a minute.
    void (*getAmbient)(void* self, HaylenPlatformDeviceScreenAmbient* result);
} HaylenPlatformDeviceScreenTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPlatformDesktopTable`.
static const char HAYLEN_PLATFORM_DESKTOP_SERVICE[] = "haylen.platform.Desktop";

// The desktop of a platform where the app runs in a window that moves among other windows, as on Windows, macOS and Linux. The runtime of a platform provides it only where the platform has such a desktop.
typedef struct HaylenPlatformDesktopTable {
    // Gives the window the decorations, the level and the taskbar presence of the style, which also decides whether the person can resize it. The platform keeps the style while the window fills its screen, and gives it back once the window leaves fullscreen. A platform whose window system keeps the level of every window and the list of its taskbar to itself, such as a Wayland compositor, answers `unsupported` with the reason for a style that asks to stay above the other windows or to leave the taskbar.
    HaylenResult (*setWindowStyle)(void* self, const HaylenPlatformDesktopStyle* style, HaylenError* error);
    // Gives the window the color it shows where the app has not drawn yet, on a system that paints a window itself as it shows it.
    void (*setWindowBackground)(void* self, HaylenColor color);
    // Moves and sizes the content area of the window in the points of the desktop. A platform whose window system places every window itself, such as a Wayland compositor, sizes the window and answers `unsupported` with the reason for a place other than the one the window has.
    HaylenResult (*setWindowFrame)(void* self, HaylenRect frame, HaylenError* error);
    // Lets clicks through the window as the mode says. A platform whose window system lacks what lets clicks through a window answers `unsupported` with the reason.
    HaylenResult (*setMousePassthrough)(void* self, uint32_t mode, const HaylenPlatformDesktopRegion* regions, size_t regionsCount, HaylenError* error);
    // Moves the window with the mouse while the left button that went down last stays down, and does nothing once it is up. A platform whose window system lacks what moves a window answers `unsupported` with the reason.
    HaylenResult (*startWindowDrag)(void* self, HaylenError* error);
    // Returns what the window system of the session keeps to itself, which the engine leaves out of the options of `haylen.json` that the window opens and starts with.
    void (*getWindowLimits)(void* self, HaylenPlatformDesktopLimits* result);
    // Starts following the window once it opened, so its moves and the changes of the displays reach the app.
    void (*watchWindow)(void* self);
    // Reads what happened to the window since the last frame, before every frame of the app.
    void (*updateWindow)(void* self);
} HaylenPlatformDesktopTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPlatformNativeHandlesTable`.
static const char HAYLEN_PLATFORM_NATIVE_HANDLES_SERVICE[] = "haylen.platform.NativeHandles";

// The window and the views of the app as the system of each platform knows them, with the thread that each one belongs to, so the engine part of a plugin reaches the native window, such as to open a child dialog, a tray icon or a menu of the Dock. A handle belongs to the main thread of the system unless its field says otherwise, and a part that runs on another thread reaches it through `haylen.platform.MainThread`.
typedef struct HaylenPlatformNativeHandlesTable {
    // Returns the handles of the window that the app shows now, which change when the platform opens the window again, such as when Android gives the activity a new surface.
    void (*get)(void* self, HaylenPlatformNativeHandlesHandles* result);
} HaylenPlatformNativeHandlesTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPlatformMainThreadTable`.
static const char HAYLEN_PLATFORM_MAIN_THREAD_SERVICE[] = "haylen.platform.MainThread";

// Runs work on the main thread of the system, the thread of the windows and views of the platform, where the system wants the calls to its user interface, such as to open a child dialog, a tray icon or a menu of the Dock. The works run after the call that asked for them returns, in the order that they were asked for.
typedef struct HaylenPlatformMainThreadTable {
    // Runs the work once on the main thread, later than the call and never inside it. The work is released on the frame thread once it ran or was dropped, and a failure of the work reaches the frame thread as an error of the engine.
    HaylenResult (*run)(void* self, HaylenCallback work, const HaylenPlatformMainThreadOptions* options, HaylenError* error);
} HaylenPlatformMainThreadTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPlatformWindowsMessagesTable`.
static const char HAYLEN_PLATFORM_WINDOWS_MESSAGES_SERVICE[] = "haylen.platform.WindowsMessages";

// The hooks that see the messages that the message queue of the window of the app receives on Windows before the window procedure does, such as the messages of a tray icon, of a hot key or of a device that a plugin registers, and that may keep a message from the window. The hooks see each message in the order that they were added, and the messages that Windows sends to the window procedure directly never reach them.
typedef struct HaylenPlatformWindowsMessagesTable {
    // Shows the hook every message of the queue of the window until it is removed or its owner ends.
    HaylenResult (*add)(void* self, HaylenObject hook, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a hook.
    HaylenResult (*remove)(void* self, HaylenHandle hook, HaylenError* error);
} HaylenPlatformWindowsMessagesTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPlatformClipboardTable`.
static const char HAYLEN_PLATFORM_CLIPBOARD_SERVICE[] = "haylen.platform.Clipboard";

// The clipboard of the system, which the app writes text to and reads text from. The runtime of a platform provides it where the platform has a clipboard that apps reach.
typedef struct HaylenPlatformClipboardTable {
    // Puts the text on the clipboard, and answers once with `granted` once the system took it, or with the state and the sentence of its refusal. The platform may answer during the call or later, from any thread.
    HaylenResult (*setText)(void* self, HaylenString text, HaylenCallback answer, HaylenError* error);
    // Returns the text of the clipboard that the app may read at once without asking the person, or an empty text, which stays valid until the next call.
    HaylenString (*getText)(void* self);
    // Reads the text of the clipboard, asking the person first where the system does, and answers once with what it found. The platform may answer during the call or later, from any thread.
    HaylenResult (*readText)(void* self, HaylenCallback contents, HaylenError* error);
} HaylenPlatformClipboardTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPlatformNoticesTable`.
static const char HAYLEN_PLATFORM_NOTICES_SERVICE[] = "haylen.platform.Notices";

// The notices that the product of the app carries in its folder `licenses/`: the index `haylen-licenses.json`, which lists every license by the name of its software, its SPDX name and its file, and the texts that it lists.
typedef struct HaylenPlatformNoticesTable {
    // Reads a file of the notices and answers once with its text or with the sentence of its failure. The engine calls it on a worker of the I/O pool, so a platform that reads files answers during the call, while a browser, which has no such worker, downloads the file and answers later.
    HaylenResult (*read)(void* self, HaylenString file, HaylenCallback contents, HaylenError* error);
} HaylenPlatformNoticesTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPlatformSafeAreaTable`.
static const char HAYLEN_PLATFORM_SAFE_AREA_SERVICE[] = "haylen.platform.SafeArea";

// The safe area of the window, which the interface of the app keeps inside: the safe area of the screen around the app, or of its simulation, widened on each edge by what the native views of plugins reserve there, and the whole window while the app has no window to show. The engine provides it for every platform.
typedef struct HaylenPlatformSafeAreaTable {
    // Returns the insets of the safe area from the edges of the window.
    void (*getInsets)(void* self, HaylenPlatformEdgeInsets* result);
} HaylenPlatformSafeAreaTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPlatformGamepadsTable`.
static const char HAYLEN_PLATFORM_GAMEPADS_SERVICE[] = "haylen.platform.Gamepads";

// The gamepads of the platform in their slots, with their buttons, sticks, triggers, motion sensors and touchpads, and their rumble. The runtime of a platform provides it where the platform reads gamepads.
typedef struct HaylenPlatformGamepadsTable {
    // Reads the gamepads once for the frame.
    void (*poll)(void* self, HaylenPlatformGamepadsPads* result);
    // Runs the motion sensors whose places are set on every gamepad that has them, also on those that connect later, or stops them all with none set.
    void (*setMotion)(void* self, const bool* sensors, size_t sensorsCount);
    // Runs the motors of the gamepad in a slot, where the gamepad rumbles, and stops them with both motors at 0.
    HaylenResult (*rumble)(void* self, uint32_t slot, const HaylenPlatformRumble* rumble, HaylenError* error);
} HaylenPlatformGamepadsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPlatformTextInputTable`.
static const char HAYLEN_PLATFORM_TEXT_INPUT_SERVICE[] = "haylen.platform.TextInput";

// The text input of the system, which edits the text field that the UI focuses, with the software keyboard and the input methods of the system, and hands back what the person types as the `textEdited` and `textAction` events of `haylen.platform.EventQueue`, the commands of its edit menu as `textCommand` and the values that it fills into the fields of a form as `textAutofilled`. Rectangles are in framebuffer pixels and text ranges count code points. The runtime of a platform provides it where the system has a text input of its own.
typedef struct HaylenPlatformTextInputTable {
    // Whether a field of the system edits the text, so the UI leaves the characters and the editing keys to it.
    bool (*isNative)(void* self);
    // Starts editing the field, or follows the field being edited when it moves or changes.
    HaylenResult (*edit)(void* self, const HaylenPlatformTextInputField* field, HaylenError* error);
    // Ends editing and hides the keyboard.
    void (*finish)(void* self);
    // Lists the text fields on the screen, so a system that opens its keyboard only inside a gesture of the person focuses its field as soon as one is tapped, and a system that fills the fields of a form fills those of the form at once, each as a `textAutofilled` event. Each field carries its current text, so the system reads what a form holds, also in a password field, and keeps it once the form is sent. A press taps a field only while it travels less than the slop.
    HaylenResult (*setVisibleFields)(void* self, const HaylenPlatformTextInputField* fields, size_t fieldsCount, float tapSlop, HaylenError* error);
    // Tells the system that the person sent the form, so it offers to keep what the fields of the form hold, such as a new account. A system without such a service does nothing.
    void (*submitForm)(void* self, uint64_t form);
    // Shows the edit menu of the system over the rectangle with the commands that the field offers, and the command that the person picks comes back as the `textCommand` event of `haylen.platform.EventQueue`. Paste is the exception: the system pastes into its own field, since it reads the clipboard without asking the person only for a paste that the person started in a control of the system, and the text comes back as the `textEdited` event. Fails with `unsupported` where the system has no such menu or shows none for the field, so the UI shows its own.
    HaylenResult (*showEditMenu)(void* self, uint64_t field, HaylenRect target, const uint32_t* commands, size_t commandsCount, HaylenError* error);
    // Hides the edit menu of the system.
    void (*hideEditMenu)(void* self);
    // Whether the fields of the system open with the caret after their text when a key, a gamepad or a remote opens them, as on a TV, so a letter joins the text instead of replacing it.
    // The pointer may be null. A field that a key, a gamepad or a remote opens selects its text.
    bool (*isOpenedAtEnd)(void* self);
} HaylenPlatformTextInputTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPlatformOutputsTable`.
static const char HAYLEN_PLATFORM_OUTPUTS_SERVICE[] = "haylen.platform.Outputs";

// The outputs of the app on the displays that do not show its window, such as a monitor, a TV or a projector, each a surface that the GPU device of the app draws into. The runtime posts `outputChanged` to `haylen.platform.EventQueue` for an output whenever its report changes: once it shows with its surface, when the surface resizes, goes away or comes back, and once it ends. The runtime of a platform provides it where the platform shows an app on other displays.
typedef struct HaylenPlatformOutputsTable {
    // Opens an output on a display that does not show the window, which the platform announces with `outputChanged`, and returns the sentence that says why the platform cannot show it, or an empty text when it opens.
    HaylenResult (*open)(void* self, uint32_t number, HaylenString display, const HaylenPlatformOutputsOptions* options, HaylenString* result, HaylenError* error);
    // Closes an output that the app gave up or whose ending the engine read, which ends without another announcement.
    void (*close)(void* self, uint32_t number);
    // Returns what the platform reports of an output, which keeps the surface of the last announcement until the engine reads the next one.
    void (*getReport)(void* self, uint32_t number, HaylenPlatformOutputsReport* result);
    // Turns the surface of a display that a plugin provides into the surface that the GPU device of the app draws the output into, such as another drawable of the context of OpenGL ES for a window of Android, which the platform keeps for the output until `releaseSurface`.
    HaylenResult (*prepareSurface)(void* self, uint32_t number, const HaylenPlatformGpuSurface* native, HaylenPlatformGpuSurface* result, HaylenError* error);
    // Lets go of what `prepareSurface` made for an output, once the GPU device let go of it.
    void (*releaseSurface)(void* self, uint32_t number);
    // Lets the platform connect the external displays of the device to the app, as `window.externalDisplays` of `haylen.json` asks, where the platform connects them only for an app that declares it, such as an iPhone or an iPad of iOS 27 and later, which mirrors the app on them otherwise.
    void (*setExternalDisplays)(void* self, bool value);
} HaylenPlatformOutputsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPlatformAppOutputsTable`.
static const char HAYLEN_PLATFORM_APP_OUTPUTS_SERVICE[] = "haylen.platform.AppOutputs";

// The outputs that the app and its plugins open on displays other than the one of the window, such as a second screen, a projector or the display of a car. Whoever opens one draws into its render target, or mounts GUIs on it through `haylen.ui.Surfaces`, and the engine shows the target on the display at the end of every frame. The events `outputShown`, `outputResized`, `outputHidden` and `outputClosed` of the engine tell by the number of the output what happens to it.
typedef struct HaylenPlatformAppOutputsTable {
    // Opens an output on a display, which ends with `outputClosed` in the next frame where the platform cannot show it. Fails with `invalid` for a display that is not connected, that shows the window of the app or that shows another output.
    HaylenResult (*open)(void* self, HaylenString display, const HaylenPlatformOutputsOptions* options, HaylenOwner owner, uint32_t* result, HaylenError* error);
    // Hands every output that is open to the sink, those of the app and of every plugin, in the order they opened.
    void (*listOutputs)(void* self, HaylenSink outputs);
    // Returns what an output is now, whose text stays valid until the next call.
    HaylenResult (*describe)(void* self, uint32_t output, HaylenPlatformAppOutputsDescription* result, HaylenError* error);
    // Returns the render target that shows on the display, which `haylen.graphics.RenderTargets` turns into a texture. Another size of the display makes a new one, which `outputResized` tells. Fails with `failed` until the output first shows.
    HaylenResult (*getTarget)(void* self, uint32_t output, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Closes an output, whoever opened it.
    HaylenResult (*close)(void* self, uint32_t output, HaylenError* error);
} HaylenPlatformAppOutputsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPlatformWindowTable`.
static const char HAYLEN_PLATFORM_WINDOW_SERVICE[] = "haylen.platform.Window";

// The window that the app draws into, as the platform shows it: the surface that the GPU device of each graphics API draws into, the size and scale of its framebuffer, fullscreen, the title, the cursor, the mode of the mouse, closing, whether an app may end itself, the splash screen, the halts of the debugger, focus, the screen saver, the frame rate and the pixel density cap. The engine keeps everything else of the window, such as the style it asked for, the orientation and the share of the text input. The runtime of every platform that shows an app provides it.
typedef struct HaylenPlatformWindowTable {
    // Opens the window for a graphics API, or opens it again with what that API draws through, such as a context of OpenGL with its pixel format, a Metal layer, a canvas or the window of an Android activity. Fails with `failed` and a sentence when the system cannot make such a window, so the engine tries the next API.
    HaylenResult (*openFor)(void* self, uint32_t api, HaylenError* error);
    // Returns the graphics API that the window is open for, or `none` while it is closed for every API.
    uint32_t (*getApi)(void* self);
    // Reads the size of the window again and returns whether its drawable has pixels to draw into, which a window that its system hides or minimizes may lack. The engine starts no device until it has.
    bool (*hasArea)(void* self);
    // Returns the surface that the device of the graphics API of the window draws into. Fails with `failed` and a sentence when the window system hands over no surface that the API draws into.
    HaylenResult (*getSurface)(void* self, HaylenPlatformGpuSurface* result, HaylenError* error);
    // Returns whether the window waits for its context to come back before a device can replace a lost one, which only a page does while the browser holds the WebGL2 context of its canvas lost.
    bool (*isContextLost)(void* self);
    // Readies what the device that replaces a lost one draws through: a new context of OpenGL or OpenGL ES on a desktop and on Android, since a lost context takes no more commands, on a page the one context of the canvas, which the browser restored, and a new layer for Metal once the one before offers no images any more, since the system may never give them back. A window of another graphics API keeps what it has. Fails with `failed` and a sentence when the system cannot make the context.
    HaylenResult (*renewContext)(void* self, HaylenError* error);
    // Closes what the window opened for its graphics API, after a device of that API failed to start, so the engine opens it for the next API.
    void (*closeSurface)(void* self);
    // Returns the size of the framebuffer of the window in pixels.
    HaylenVec2 (*getFramebufferSize)(void* self);
    // Returns the framebuffer pixels in each point of the window.
    float (*getPixelDensity)(void* self);
    // Returns whether the window fills its screen.
    bool (*isFullscreen)(void* self);
    // Fills the display of the target with the window, and answers once with `granted` once the window fills it, or with the state and the sentence that say why it cannot, such as a platform whose window stays on the display that shows it, in the mode that the system picks. The platform may answer during the call or later.
    HaylenResult (*enterFullscreen)(void* self, const HaylenPlatformWindowFullscreenTarget* target, HaylenCallback answer, HaylenError* error);
    // Brings the window back from fullscreen, and answers once as `enterFullscreen` does.
    void (*leaveFullscreen)(void* self, HaylenCallback answer);
    // Sets the title of the window.
    void (*setTitle)(void* self, HaylenString value);
    // Shows the cursor over the window.
    void (*setCursor)(void* self, uint32_t value);
    // Puts the mouse in the mode, and answers once with `granted` or with the state and the sentence that say why the platform cannot keep it, which then keeps the mode before it. Every platform grants `normal`.
    HaylenResult (*setMouseMode)(void* self, uint32_t mode, const HaylenPlatformWindowMouseModeOptions* options, HaylenCallback answer, HaylenError* error);
    // Returns whether the window opened able to compose its alpha with what lies below it.
    bool (*canBeTransparent)(void* self);
    // Returns whether the window system takes a new frame of the window now. A Wayland compositor that still holds the frame callback of the last frame, or that suspends the window, takes none, and a frame then draws nothing while the app runs on.
    bool (*isTakingFrames)(void* self);
    // Asks the window to close as its close button does, which the app hears before it closes.
    void (*requestClose)(void* self);
    // Closes the window at once, without asking the app, which ends the process of desktop apps.
    void (*close)(void* self);
    // Returns whether an app may end itself on the platform, which the apps of phones, TVs and web pages may not.
    bool (*canQuit)(void* self);
    // Takes the splash screen of the platform away over the seconds, once the app drew its first complete frame, and shows a window that opened hidden until then.
    void (*endSplashScreen)(void* self, float fadeOutSeconds);
    // Keeps the platform responsive while the Lua debugger halts the frame thread: it processes the pending events of the window and the system, which reach the app only once it goes on, and returns whether the platform asks the frame to finish, such as a quit or a window that goes away.
    bool (*pumpHaltedEvents)(void* self);
    // Lets the window take the focus of the keyboard, or keeps it from taking it.
    void (*setFocusable)(void* self, bool value);
    // Keeps the screen on and the screen saver away while the app runs, and answers once with `granted` or with the state and the sentence that say why the platform cannot.
    void (*suspendScreenSaver)(void* self, HaylenCallback answer);
    // Lets the screen turn off and the screen saver start again, and answers once as `suspendScreenSaver` does.
    void (*resumeScreenSaver)(void* self, HaylenCallback answer);
    // Paces the frames at the frames per second, or at every refresh of the display for 0.
    void (*setFrameRate)(void* self, int32_t framesPerSecond);
    // Whether the frames wait for the refresh of the display, which the surfaces that the platform describes from now on carry. The engine then hands it to the GPU device.
    void (*setVsync)(void* self, bool value);
    // Sizes the drawable of the window for the pixel density cap, or for every pixel of the display for 0, as `platform::PixelDensityCap` computes it. The engine then resizes the GPU device to the surface of the window.
    void (*setMaxPixelDensity)(void* self, float cap);
} HaylenPlatformWindowTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPlatformSocketsTable`.
static const char HAYLEN_PLATFORM_SOCKETS_SERVICE[] = "haylen.platform.Sockets";

// The TCP client of a platform whose apps open no connection of their own on the event loop of the engine, such as a console, which the sockets of the engine connect through instead. A port or a plugin provides it.
typedef struct HaylenPlatformSocketsTable {
    // Opens a connection to a host and a port, and reports what happens to it through the callback on the frame thread until the connection closes or the one who opened it releases it.
    HaylenResult (*connect)(void* self, HaylenString host, int32_t port, const HaylenPlatformSocketsOptions* options, HaylenCallback events, HaylenObject* result, HaylenError* error);
} HaylenPlatformSocketsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPlatformFrameDriverTable`.
static const char HAYLEN_PLATFORM_FRAME_DRIVER_SERVICE[] = "haylen.platform.FrameDriver";

// Decides when the frames of the app start, which the runtime of every platform and of every port asks whenever the platform offers a frame: at each refresh that the display reports, such as the display link of Apple platforms, the Choreographer of Android and the animation frames of a page, or at each turn of a loop that waits on its own, such as the loop of the headless platform. The process provides the driver of the engine, which plays the offers that the frame rate of the app keeps, as `window.frameRate` of `haylen.json` and the app ask for, and advances each frame by the seconds that the offers measured since the frame before it. A plugin of the process wraps it to start the frames itself, such as a runtime of XR that waits for the frame of the headset and advances each frame by the period of its display, or a pacer of a studio that keeps a fixed step.
typedef struct HaylenPlatformFrameDriverTable {
    // Takes the frames per second that the app asks for, which the driver of the engine keeps by playing the offers that come a whole number of refreshes after the frame before.
    void (*setFrameRate)(void* self, int32_t framesPerSecond);
    // Tells whether a frame starts at a frame that the platform offers and how many seconds it advances the app. A driver may hold the frame thread until its frame is due, as the frame loop of a runtime of XR does, and the platform plays the frame as soon as the call returns.
    void (*offer)(void* self, double time, double seconds, HaylenPlatformFrameDriverStart* result);
    // Returns the seconds from a time until an offer may start the next frame, for a platform whose loop waits on its own instead of on the display.
    double (*getWaitSeconds)(void* self, double time);
} HaylenPlatformFrameDriverTable;

#ifdef __cplusplus
}
#endif
