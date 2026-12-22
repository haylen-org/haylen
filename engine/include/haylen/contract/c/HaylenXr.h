// The command "haylen engine contract" generates this file from `engine/contract/xr.json`, and the digest of the rest of the file is `a067f0300b0f84e6fec528ef1770e11064b833563f1077998a84860ccacaf5eb`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenPlatform.h"

#ifdef __cplusplus
extern "C" {
#endif

// The XR of the engine, which the built-in plugin `haylen.xr` provides: the runtimes of XR that the engine, the platforms and plugins add, such as the `inline` runtime of every window, WebXR of a browser or the AR of a phone, and the sessions that an app opens on them, whose frames the runtime paces with the poses that it predicts for the moment each frame shows.

// What a session shows.
enum HaylenXrRuntimeMode { HAYLEN_XR_RUNTIME_MODE_INLINE = 0, HAYLEN_XR_RUNTIME_MODE_IMMERSIVE_VR = 1, HAYLEN_XR_RUNTIME_MODE_IMMERSIVE_AR = 2 };

// Whether the runtime runs a mode, in the vocabulary of the answers of the system.
enum HaylenXrRuntimeSupportState { HAYLEN_XR_RUNTIME_SUPPORT_STATE_GRANTED = 0, HAYLEN_XR_RUNTIME_SUPPORT_STATE_PROMPT = 1, HAYLEN_XR_RUNTIME_SUPPORT_STATE_DENIED = 2, HAYLEN_XR_RUNTIME_SUPPORT_STATE_UNSUPPORTED = 3 };

// Whether the runtime runs a mode, which stays valid while the callback runs.
typedef struct HaylenXrRuntimeSupport {
    HaylenStruct header;
    uint32_t state;
    HaylenString reason;
} HaylenXrRuntimeSupport;

// The id of the type of `HaylenXrRuntimeSupport`, the hash of `haylen.xr.Runtime.Support`.
static const uint64_t HAYLEN_XR_RUNTIME_SUPPORT_TYPE = 0xD8056A7C3B6CCA7FULL;

// The session that an app asks for.
typedef struct HaylenXrRuntimeRequest {
    HaylenStruct header;
    uint32_t mode;
    uint32_t space;
    const HaylenString* required;
    size_t requiredCount;
    const HaylenString* optional;
    size_t optionalCount;
} HaylenXrRuntimeRequest;

// The id of the type of `HaylenXrRuntimeRequest`, the hash of `haylen.xr.Runtime.Request`.
static const uint64_t HAYLEN_XR_RUNTIME_REQUEST_TYPE = 0xEC63EA984AD82029ULL;

// Where the session is in its life.
enum HaylenXrSessionState { HAYLEN_XR_SESSION_STATE_IDLE = 0, HAYLEN_XR_SESSION_STATE_READY = 1, HAYLEN_XR_SESSION_STATE_RUNNING = 2, HAYLEN_XR_SESSION_STATE_VISIBLE = 3, HAYLEN_XR_SESSION_STATE_FOCUSED = 4, HAYLEN_XR_SESSION_STATE_STOPPING = 5, HAYLEN_XR_SESSION_STATE_LOST = 6, HAYLEN_XR_SESSION_STATE_ENDED = 7 };

// A space of reference in meters, whose origin and axes the runtime tracks.
enum HaylenXrSessionSpace { HAYLEN_XR_SESSION_SPACE_LOCAL = 0, HAYLEN_XR_SESSION_SPACE_LOCAL_FLOOR = 1, HAYLEN_XR_SESSION_SPACE_STAGE = 2, HAYLEN_XR_SESSION_SPACE_UNBOUNDED = 3, HAYLEN_XR_SESSION_SPACE_VIEWER = 4 };

// What happened to the session.
enum HaylenXrSessionEventKind { HAYLEN_XR_SESSION_EVENT_KIND_STATE_CHANGED = 0, HAYLEN_XR_SESSION_EVENT_KIND_DENIED = 1, HAYLEN_XR_SESSION_EVENT_KIND_UNSUPPORTED = 2, HAYLEN_XR_SESSION_EVENT_KIND_FAILED = 3, HAYLEN_XR_SESSION_EVENT_KIND_BOUNDS_CHANGED = 4 };

// What the image of a view is.
enum HaylenXrSessionTargetKind { HAYLEN_XR_SESSION_TARGET_KIND_WINDOW = 0, HAYLEN_XR_SESSION_TARGET_KIND_TEXTURE = 1, HAYLEN_XR_SESSION_TARGET_KIND_FRAMEBUFFER = 2, HAYLEN_XR_SESSION_TARGET_KIND_CUBE = 3 };

// The shape that a composition layer shows its image on, which the runtime draws over the views of the session with the image sampled once, so text and pictures on it stay sharper than in the views.
enum HaylenXrSessionLayerKind { HAYLEN_XR_SESSION_LAYER_KIND_QUAD = 0, HAYLEN_XR_SESSION_LAYER_KIND_CYLINDER = 1, HAYLEN_XR_SESSION_LAYER_KIND_EQUIRECT = 2, HAYLEN_XR_SESSION_LAYER_KIND_CUBE = 3 };

// How the image of a composition layer gives the eyes what they see.
enum HaylenXrSessionLayerLayout { HAYLEN_XR_SESSION_LAYER_LAYOUT_MONO = 0, HAYLEN_XR_SESSION_LAYER_LAYOUT_STEREO_LEFT_RIGHT = 1 };

// The hand that holds a source of input.
enum HaylenXrSessionHandedness { HAYLEN_XR_SESSION_HANDEDNESS_NONE = 0, HAYLEN_XR_SESSION_HANDEDNESS_LEFT = 1, HAYLEN_XR_SESSION_HANDEDNESS_RIGHT = 2 };

// Where the ray that a source of input aims with comes from.
enum HaylenXrSessionTargetRayMode { HAYLEN_XR_SESSION_TARGET_RAY_MODE_GAZE = 0, HAYLEN_XR_SESSION_TARGET_RAY_MODE_TRACKED_POINTER = 1, HAYLEN_XR_SESSION_TARGET_RAY_MODE_SCREEN = 2, HAYLEN_XR_SESSION_TARGET_RAY_MODE_TRANSIENT_POINTER = 3 };

// The pixels of the color of the image of a view.
enum HaylenXrSessionColorFormat { HAYLEN_XR_SESSION_COLOR_FORMAT_RGBA8 = 0, HAYLEN_XR_SESSION_COLOR_FORMAT_RGBA8_SRGB = 1, HAYLEN_XR_SESSION_COLOR_FORMAT_BGRA8 = 2, HAYLEN_XR_SESSION_COLOR_FORMAT_RGBA16_FLOAT = 3 };

// The pixels of the depth of the image of a view, which the runtime reads to reproject the frame.
enum HaylenXrSessionDepthFormat { HAYLEN_XR_SESSION_DEPTH_FORMAT_NONE = 0, HAYLEN_XR_SESSION_DEPTH_FORMAT_DEPTH16 = 1, HAYLEN_XR_SESSION_DEPTH_FORMAT_DEPTH24_STENCIL8 = 2, HAYLEN_XR_SESSION_DEPTH_FORMAT_DEPTH32_FLOAT = 3, HAYLEN_XR_SESSION_DEPTH_FORMAT_DEPTH32_FLOAT_STENCIL8 = 4 };

// What happened to the session, which stays valid while the callback runs.
typedef struct HaylenXrSessionEvent {
    HaylenStruct header;
    uint32_t kind;
    uint32_t state;
    HaylenString message;
} HaylenXrSessionEvent;

// The id of the type of `HaylenXrSessionEvent`, the hash of `haylen.xr.Session.Event`.
static const uint64_t HAYLEN_XR_SESSION_EVENT_TYPE = 0x11A2E919B29F7E2CULL;

// A place and a turn in meters.
typedef struct HaylenXrSessionPose {
    HaylenStruct header;
    HaylenVec3 position;
    HaylenQuat orientation;
} HaylenXrSessionPose;

// The id of the type of `HaylenXrSessionPose`, the hash of `haylen.xr.Session.Pose`.
static const uint64_t HAYLEN_XR_SESSION_POSE_TYPE = 0xDB16DB5B4C973BC1ULL;

// The frame of the runtime that the frame of the engine draws.
typedef struct HaylenXrSessionFrame {
    HaylenStruct header;
    double displayTime;
    bool shouldRender;
    uint32_t viewCount;
} HaylenXrSessionFrame;

// The id of the type of `HaylenXrSessionFrame`, the hash of `haylen.xr.Session.Frame`.
static const uint64_t HAYLEN_XR_SESSION_FRAME_TYPE = 0x7D4F8A002A691571ULL;

// One view of a frame, such as an eye of a headset.
typedef struct HaylenXrSessionView {
    HaylenStruct header;
    HaylenXrSessionPose pose;
    HaylenVec4 fov;
    uint32_t width;
    uint32_t height;
    float scale;
} HaylenXrSessionView;

// The id of the type of `HaylenXrSessionView`, the hash of `haylen.xr.Session.View`.
static const uint64_t HAYLEN_XR_SESSION_VIEW_TYPE = 0x0CCFBF49BE99786DULL;

// The image that the engine draws a view of a frame into, which the runtime owns, shows and reprojects, and which stays valid until `endFrame`. Several views may share one image, each in its own viewport, such as the two eyes of the WebGL layer of a session of WebXR.
typedef struct HaylenXrSessionTarget {
    HaylenStruct header;
    uint32_t kind;
    uint32_t api;
    uint64_t color;
    uint64_t depth;
    uint32_t colorFormat;
    uint32_t depthFormat;
    int32_t width;
    int32_t height;
    uint32_t layer;
    uint32_t layers;
    HaylenRect viewport;
} HaylenXrSessionTarget;

// The id of the type of `HaylenXrSessionTarget`, the hash of `haylen.xr.Session.Target`.
static const uint64_t HAYLEN_XR_SESSION_TARGET_TYPE = 0xD1AE9B51BEA4407DULL;

// The shape and the image of a composition layer, whose fields of other kinds stay unread. A layer of a session lies in a space that the session asked for, such as the space of the session for a panel that stays in the room or `viewer` for one that follows the head.
typedef struct HaylenXrSessionLayerShape {
    HaylenStruct header;
    uint32_t kind;
    uint32_t layout;
    uint32_t space;
    HaylenXrSessionPose pose;
    float width;
    float height;
    float radius;
    float centralAngle;
    float aspectRatio;
    float centralHorizontalAngle;
    float upperVerticalAngle;
    float lowerVerticalAngle;
    uint32_t pixelWidth;
    uint32_t pixelHeight;
} HaylenXrSessionLayerShape;

// The id of the type of `HaylenXrSessionLayerShape`, the hash of `haylen.xr.Session.LayerShape`.
static const uint64_t HAYLEN_XR_SESSION_LAYER_SHAPE_TYPE = 0xC1410919CF8A0B12ULL;

// Where a space is in another one.
typedef struct HaylenXrSessionLocation {
    HaylenStruct header;
    bool tracked;
    HaylenXrSessionPose pose;
} HaylenXrSessionLocation;

// The id of the type of `HaylenXrSessionLocation`, the hash of `haylen.xr.Session.Location`.
static const uint64_t HAYLEN_XR_SESSION_LOCATION_TYPE = 0x907939F8C29B3883ULL;

// The state of a source of input, such as a controller, a hand, the gaze or a finger on a screen, at the moment that the frame of `beginFrame` shows, whose buttons follow the standard mapping of XR controllers: the trigger, the squeeze, the touchpad, the thumbstick, the primary and the secondary buttons of the face and the menu button.
typedef struct HaylenXrSessionInputSource {
    HaylenStruct header;
    uint64_t id;
    uint32_t handedness;
    uint32_t targetRayMode;
    bool hand;
    HaylenXrSessionLocation aim;
    bool hasGrip;
    HaylenXrSessionLocation grip;
    float trigger;
    float squeeze;
    HaylenVec2 thumbstick;
    HaylenVec2 touchpad;
    uint32_t buttons;
    uint32_t touches;
} HaylenXrSessionInputSource;

// The id of the type of `HaylenXrSessionInputSource`, the hash of `haylen.xr.Session.InputSource`.
static const uint64_t HAYLEN_XR_SESSION_INPUT_SOURCE_TYPE = 0x26B66AFB8395B38DULL;

// A runtime of XR, which a plugin adds to `Runtimes`: it tells whether it runs a mode of session and opens the sessions of that mode. The engine asks the runtimes in the order they were added, the last one first, so a plugin that adds a runtime for a mode serves that mode before the runtimes of the engine.
typedef struct HaylenXrRuntimeTable {
    // Returns the name of the runtime, such as `inline` or `webXr`, which the answers of the engine name.
    HaylenString (*getName)(void* self);
    // Tells whether the runtime runs a mode, and calls the callback once on the frame thread with the answer, at once or once the system answered.
    HaylenResult (*getSupport)(void* self, uint32_t mode, HaylenCallback done, HaylenError* error);
    // Opens a session and answers it at once in the state `idle`, which reports its states from then on through the callback on the frame thread, such as `ready` once the system made it, or why the runtime could not open it.
    HaylenResult (*open)(void* self, const HaylenXrRuntimeRequest* request, HaylenCallback events, HaylenObject* result, HaylenError* error);
} HaylenXrRuntimeTable;

// A session of XR that a runtime opened, which reports its states through the callback that `open` took, on the frame thread. While the session runs, the platform plays the frames of the engine at the pace of the runtime, and in every frame the engine reads the frame of the runtime with `beginFrame` before the app updates, the views of that frame with `getView` and the places of its spaces with `locate`, all at the moment that the frame shows, and hands the frame back with `endFrame` once it drew. The one who opened it lets it go once with `release`, which ends the session without reporting anything more, and no call reaches it after that.
typedef struct HaylenXrSessionTable {
    // Returns where the session is in its life.
    uint32_t (*getState)(void* self);
    // Reads the frame of the runtime that the frame of the engine draws, with the moment that the runtime predicts it shows. The engine calls it once in every frame while the session runs, before the app updates.
    HaylenResult (*beginFrame)(void* self, HaylenXrSessionFrame* result, HaylenError* error);
    // Returns a view of the frame that `beginFrame` read.
    HaylenResult (*getView)(void* self, uint32_t index, HaylenXrSessionView* result, HaylenError* error);
    // Returns the image that the engine draws a view of the frame that `beginFrame` read into. The engine draws every view of a frame that the person sees before `endFrame`, and draws nothing of a frame that nobody sees.
    HaylenResult (*getTarget)(void* self, uint32_t index, HaylenXrSessionTarget* result, HaylenError* error);
    // Adds a composition layer that the runtime draws over the views of every frame from then on, over the layers added before it, and answers its number. A runtime without composition layers answers `unsupported`, and the engine then draws the layer into the views itself.
    HaylenResult (*addLayer)(void* self, const HaylenXrSessionLayerShape* shape, uint64_t* result, HaylenError* error);
    // Moves a layer or changes the size of its shape from the next frame on, while its kind, its layout, its space and the size of its image stay.
    HaylenResult (*updateLayer)(void* self, uint64_t layer, const HaylenXrSessionLayerShape* shape, HaylenError* error);
    // Returns the image that the app draws a layer into for the frame that `beginFrame` read, while the person sees that frame. A layer keeps showing the image that it showed last in a frame whose image nobody asked for.
    HaylenResult (*getLayerTarget)(void* self, uint64_t layer, uint32_t face, HaylenXrSessionTarget* result, HaylenError* error);
    // Removes a layer, which the runtime draws no more from the next frame on.
    HaylenResult (*removeLayer)(void* self, uint64_t layer, HaylenError* error);
    // Tells where a space is in another one at the moment that the frame of `beginFrame` shows, such as the viewer in the floor of the room.
    HaylenResult (*locate)(void* self, uint32_t space, uint32_t base, HaylenXrSessionLocation* result, HaylenError* error);
    // Reads the bounds of the area that the person set up to walk in, a polygon on the floor of the space `stage`, and returns its points, which `getBoundsPoint` then returns, 0 where the runtime knows no bounds or the session did not ask for `stage`.
    uint32_t (*getBoundsCount)(void* self);
    // Returns a point of the bounds that `getBoundsCount` read last, in meters on the floor of the space `stage`, as its `x` and its `z`.
    HaylenResult (*getBoundsPoint)(void* self, uint32_t index, HaylenVec2* result, HaylenError* error);
    // Returns the sources of input of the frame that `beginFrame` read, which a person adds by taking a controller, raising a hand or touching the screen and removes by putting it away.
    uint32_t (*getInputCount)(void* self);
    // Returns the state of a source of input of the frame that `beginFrame` read.
    HaylenResult (*getInputSource)(void* self, uint32_t index, HaylenXrSessionInputSource* result, HaylenError* error);
    // Returns the profile of a source of input of the frame that `beginFrame` read, the name of the kind of controller in the registry of input profiles of XR, such as `oculus-touch-v3` or `generic-trigger-squeeze-thumbstick`, empty where the runtime does not tell it.
    HaylenResult (*getInputProfile)(void* self, uint32_t index, HaylenString* result, HaylenError* error);
    // Runs the motor of a source of input for a while, where a strength of 0 stops it.
    HaylenResult (*pulse)(void* self, uint64_t input, float strength, float seconds, HaylenError* error);
    // Hands the frame of `beginFrame` back to the runtime once the engine drew it.
    HaylenResult (*endFrame)(void* self, HaylenError* error);
    // Returns how many frame rates the runtime offers the session, 0 where it picks the rate itself.
    uint32_t (*getFrameRateCount)(void* self);
    // Returns a frame rate that the runtime offers the session.
    HaylenResult (*getOfferedFrameRate)(void* self, uint32_t index, float* result, HaylenError* error);
    // Returns the frame rate that the session runs at, or 0 where the runtime does not tell it.
    float (*getFrameRate)(void* self);
    // Asks the runtime to run the session at one of the frame rates that it offers, which the session takes once the runtime changed it.
    HaylenResult (*requestFrameRate)(void* self, float rate, HaylenError* error);
    // Asks the runtime to draw the views of the next frames at a share of their recommended size, which the `scale` of each view tells once the runtime took it, so an app that misses frames draws fewer pixels.
    HaylenResult (*requestViewScale)(void* self, float scale, HaylenError* error);
    // Returns how much the edges of the views lose of their resolution, from 0 for none to 1 for the most that the runtime offers.
    float (*getFoveation)(void* self);
    // Sets how much the edges of the views lose of their resolution, which the lenses of a headset blur anyway, so the GPU draws fewer pixels there, such as the fixed foveation of a headset.
    HaylenResult (*setFoveation)(void* self, float level, HaylenError* error);
    // Asks the runtime to end the session, which reports `stopping` and then `ended`.
    void (*close)(void* self);
    // Ends the session without reporting anything more and lets the object go.
    void (*release)(void* self);
} HaylenXrSessionTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenXrRuntimesTable`.
static const char HAYLEN_XR_RUNTIMES_SERVICE[] = "haylen.xr.Runtimes";

// The runtimes of XR that the engine, the platforms and plugins add, which the engine asks for the modes of sessions, the runtime added last first.
typedef struct HaylenXrRuntimesTable {
    // Adds a runtime under an owner, whose end removes it.
    HaylenResult (*add)(void* self, HaylenObject runtime, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a runtime, so the engine no longer asks it, while a session that it opened ends.
    HaylenResult (*remove)(void* self, HaylenHandle runtime, HaylenError* error);
} HaylenXrRuntimesTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenXrSystemRuntimeTable`.
static const char HAYLEN_XR_SYSTEM_RUNTIME_SERVICE[] = "haylen.xr.SystemRuntime";

// The runtime of XR of the platform, such as WebXR of a browser, which the runtime of the platform provides and the XR plugin adds to `Runtimes` after the runtime `inline` of every engine.
typedef struct HaylenXrSystemRuntimeTable {
    // Returns the runtime, which stays valid while the process runs.
    HaylenObject (*getRuntime)(void* self);
} HaylenXrSystemRuntimeTable;

#ifdef __cplusplus
}
#endif
