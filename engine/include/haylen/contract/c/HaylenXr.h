// The command "haylen engine contract" generates this file from `engine/contract/xr.json`, and the digest of the rest of the file is `1e6abb83b759c72f1c9302f2d1b274db722a5fa3f6b492e736d71dd9b5d6bb59`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenGpu.h"

#ifdef __cplusplus
extern "C" {
#endif

// The XR of the engine, which the built-in plugin `haylen.xr` provides: the runtimes of XR that the engine, the platforms and plugins add, such as the `inline` runtime of every window, WebXR of a browser or the AR of a phone, and the sessions that an app opens on them, whose frames the runtime paces with the poses that it predicts for the moment each frame shows.

// What a session shows.
enum HaylenXrRuntimeMode { HAYLEN_XR_RUNTIME_MODE_INLINE = 0, HAYLEN_XR_RUNTIME_MODE_IMMERSIVE_VR = 1, HAYLEN_XR_RUNTIME_MODE_IMMERSIVE_AR = 2 };

// Whether the runtime runs a mode, in the vocabulary of the answers of the system.
enum HaylenXrRuntimeSupportState { HAYLEN_XR_RUNTIME_SUPPORT_STATE_GRANTED = 0, HAYLEN_XR_RUNTIME_SUPPORT_STATE_PROMPT = 1, HAYLEN_XR_RUNTIME_SUPPORT_STATE_DENIED = 2, HAYLEN_XR_RUNTIME_SUPPORT_STATE_UNSUPPORTED = 3 };

// What an action of the app reads.
enum HaylenXrRuntimeActionType { HAYLEN_XR_RUNTIME_ACTION_TYPE_BUTTON = 0, HAYLEN_XR_RUNTIME_ACTION_TYPE_AXIS = 1, HAYLEN_XR_RUNTIME_ACTION_TYPE_VECTOR = 2 };

// Whether the runtime runs a mode, which stays valid while the callback runs.
typedef struct HaylenXrRuntimeSupport {
    HaylenStruct header;
    uint32_t state;
    HaylenString reason;
} HaylenXrRuntimeSupport;

// The id of the type of `HaylenXrRuntimeSupport`, the hash of `haylen.xr.Runtime.Support`.
static const uint64_t HAYLEN_XR_RUNTIME_SUPPORT_TYPE = 0xD8056A7C3B6CCA7FULL;

// A binding of an action of the action map of the app to a control of the controller of a hand.
typedef struct HaylenXrRuntimeActionBinding {
    HaylenStruct header;
    HaylenString action;
    uint32_t type;
    uint32_t handedness;
    HaylenString control;
} HaylenXrRuntimeActionBinding;

// The id of the type of `HaylenXrRuntimeActionBinding`, the hash of `haylen.xr.Runtime.ActionBinding`.
static const uint64_t HAYLEN_XR_RUNTIME_ACTION_BINDING_TYPE = 0xEEDA8027E8127DFFULL;

// The session that an app asks for.
typedef struct HaylenXrRuntimeRequest {
    HaylenStruct header;
    uint32_t mode;
    uint32_t space;
    const HaylenString* required;
    size_t requiredCount;
    const HaylenString* optional;
    size_t optionalCount;
    const HaylenXrRuntimeActionBinding* actions;
    size_t actionsCount;
} HaylenXrRuntimeRequest;

// The id of the type of `HaylenXrRuntimeRequest`, the hash of `haylen.xr.Runtime.Request`.
static const uint64_t HAYLEN_XR_RUNTIME_REQUEST_TYPE = 0xEC63EA984AD82029ULL;

// What a ray of a hit test meets in the world around the person.
enum HaylenXrSessionHitKind { HAYLEN_XR_SESSION_HIT_KIND_PLANE = 0, HAYLEN_XR_SESSION_HIT_KIND_POINT = 1, HAYLEN_XR_SESSION_HIT_KIND_MESH = 2, HAYLEN_XR_SESSION_HIT_KIND_DEPTH = 3, HAYLEN_XR_SESSION_HIT_KIND_SURFACE = 4 };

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
enum HaylenXrSessionLayerLayout { HAYLEN_XR_SESSION_LAYER_LAYOUT_MONO = 0, HAYLEN_XR_SESSION_LAYER_LAYOUT_SIDE_BY_SIDE = 1, HAYLEN_XR_SESSION_LAYER_LAYOUT_TOP_AND_BOTTOM = 2 };

// The hand that holds a source of input.
enum HaylenXrSessionHandedness { HAYLEN_XR_SESSION_HANDEDNESS_NONE = 0, HAYLEN_XR_SESSION_HANDEDNESS_LEFT = 1, HAYLEN_XR_SESSION_HANDEDNESS_RIGHT = 2 };

// Where the ray that a source of input aims with comes from.
enum HaylenXrSessionTargetRayMode { HAYLEN_XR_SESSION_TARGET_RAY_MODE_GAZE = 0, HAYLEN_XR_SESSION_TARGET_RAY_MODE_TRACKED_POINTER = 1, HAYLEN_XR_SESSION_TARGET_RAY_MODE_SCREEN = 2, HAYLEN_XR_SESSION_TARGET_RAY_MODE_TRANSIENT_POINTER = 3 };

// How the display of the device mixes the views with the world around the person.
enum HaylenXrSessionBlendMode { HAYLEN_XR_SESSION_BLEND_MODE_OPAQUE = 0, HAYLEN_XR_SESSION_BLEND_MODE_ADDITIVE = 1, HAYLEN_XR_SESSION_BLEND_MODE_ALPHA_BLEND = 2 };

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

// A ray that the runtime casts into the world around the person in every frame from the moment that `addHitTest` took it, such as the middle of the screen of a phone where the app shows where a model lands.
typedef struct HaylenXrSessionHitTest {
    HaylenStruct header;
    uint32_t space;
    HaylenVec3 origin;
    HaylenVec3 direction;
    uint32_t kinds;
} HaylenXrSessionHitTest;

// The id of the type of `HaylenXrSessionHitTest`, the hash of `haylen.xr.Session.HitTest`.
static const uint64_t HAYLEN_XR_SESSION_HIT_TEST_TYPE = 0x85C023CEED57D121ULL;

// The frame of the runtime that the frame of the engine draws.
typedef struct HaylenXrSessionFrame {
    HaylenStruct header;
    double displayTime;
    bool shouldRender;
    uint32_t viewCount;
} HaylenXrSessionFrame;

// The id of the type of `HaylenXrSessionFrame`, the hash of `haylen.xr.Session.Frame`.
static const uint64_t HAYLEN_XR_SESSION_FRAME_TYPE = 0x7D4F8A002A691571ULL;

// One view of a frame, such as an eye of a headset. The views of two or more eyes alternate from the left eye, so each view at an even index belongs to the left eye and each view at an odd index to the right eye.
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
    uint64_t foveation;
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

// A model of a controller that the runtime draws for a source of input, in a file of glTF that `getModelData` reads, whose nodes that move, such as the trigger or a button, `getModelNode` places in the frame that `beginFrame` read.
typedef struct HaylenXrSessionModel {
    HaylenStruct header;
    uint64_t id;
    uint32_t handedness;
    HaylenXrSessionLocation location;
    uint32_t nodeCount;
} HaylenXrSessionModel;

// The id of the type of `HaylenXrSessionModel`, the hash of `haylen.xr.Session.Model`.
static const uint64_t HAYLEN_XR_SESSION_MODEL_TYPE = 0x8AF2529AC2423D41ULL;

// The state of a node of a model that moves.
typedef struct HaylenXrSessionModelNode {
    HaylenStruct header;
    bool visible;
    HaylenXrSessionPose pose;
} HaylenXrSessionModelNode;

// The id of the type of `HaylenXrSessionModelNode`, the hash of `haylen.xr.Session.ModelNode`.
static const uint64_t HAYLEN_XR_SESSION_MODEL_NODE_TYPE = 0xA65741004E88FC09ULL;

// The state of an action of the app that the runtime reads itself.
typedef struct HaylenXrSessionActionState {
    HaylenStruct header;
    float value;
    HaylenVec2 vector;
} HaylenXrSessionActionState;

// The id of the type of `HaylenXrSessionActionState`, the hash of `haylen.xr.Session.ActionState`.
static const uint64_t HAYLEN_XR_SESSION_ACTION_STATE_TYPE = 0x9A73297DA5D7B60BULL;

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

// The values of the pixels of a depth image of the world.
enum HaylenXrTrackingDepthUnit { HAYLEN_XR_TRACKING_DEPTH_UNIT_MILLIMETERS = 0, HAYLEN_XR_TRACKING_DEPTH_UNIT_METERS = 1 };

// Which way a plane of the world lies.
enum HaylenXrTrackingPlaneAlignment { HAYLEN_XR_TRACKING_PLANE_ALIGNMENT_HORIZONTAL = 0, HAYLEN_XR_TRACKING_PLANE_ALIGNMENT_VERTICAL = 1, HAYLEN_XR_TRACKING_PLANE_ALIGNMENT_ARBITRARY = 2 };

// A place where the ray of a hit test meets the world.
typedef struct HaylenXrTrackingHit {
    HaylenStruct header;
    HaylenXrSessionPose pose;
    float distance;
    uint32_t kind;
    uint64_t plane;
} HaylenXrTrackingHit;

// The id of the type of `HaylenXrTrackingHit`, the hash of `haylen.xr.Tracking.Hit`.
static const uint64_t HAYLEN_XR_TRACKING_HIT_TYPE = 0x0AA948C0DE57CBB8ULL;

// Where the image of a camera lies in a view of a session, which a runtime of augmented reality on a phone publishes for every frame of its camera, and which the engine shows behind what the app draws in that view. A point of the viewport of the view, from 0 at its top left to 1 at its bottom right, reads the image at the texture coordinates `u.x * x + u.y * y + u.z` and `v.x * x + v.y * y + v.z`, from 0 at the top left of the image to 1 at its bottom right, which turns and crops the image of the sensor to the screen.
typedef struct HaylenXrTrackingCameraImage {
    HaylenStruct header;
    uint32_t view;
    HaylenVec3 u;
    HaylenVec3 v;
} HaylenXrTrackingCameraImage;

// The id of the type of `HaylenXrTrackingCameraImage`, the hash of `haylen.xr.Tracking.CameraImage`.
static const uint64_t HAYLEN_XR_TRACKING_CAMERA_IMAGE_TYPE = 0x21E083B1F841D255ULL;

// An image of a camera in RGBA pixels of sRGB colors, which the engine copies, for a runtime whose camera hands its images to the CPU.
typedef struct HaylenXrTrackingCameraPixels {
    HaylenStruct header;
    HaylenBytes pixels;
    uint32_t width;
    uint32_t height;
    uint32_t stride;
    double timestamp;
} HaylenXrTrackingCameraPixels;

// The id of the type of `HaylenXrTrackingCameraPixels`, the hash of `haylen.xr.Tracking.CameraPixels`.
static const uint64_t HAYLEN_XR_TRACKING_CAMERA_PIXELS_TYPE = 0x0FF750AB8ECD72F9ULL;

// An image of a camera in a buffer of the platform that the engine let go of.
typedef struct HaylenXrTrackingCameraReleased {
    HaylenStruct header;
    uint32_t view;
    double timestamp;
} HaylenXrTrackingCameraReleased;

// The id of the type of `HaylenXrTrackingCameraReleased`, the hash of `haylen.xr.Tracking.CameraReleased`.
static const uint64_t HAYLEN_XR_TRACKING_CAMERA_RELEASED_TYPE = 0x7C263B048203A453ULL;

// The light around the person that a runtime of augmented reality estimates from the images of its camera, which the engine lights the world of the session with, in the units of the lights of 3D.
typedef struct HaylenXrTrackingLight {
    HaylenStruct header;
    float ambientIntensity;
    HaylenColor ambientColor;
    float mainIntensity;
    HaylenColor mainColor;
    HaylenVec3 mainDirection;
} HaylenXrTrackingLight;

// The id of the type of `HaylenXrTrackingLight`, the hash of `haylen.xr.Tracking.Light`.
static const uint64_t HAYLEN_XR_TRACKING_LIGHT_TYPE = 0x4FE05D6AAB208DE1ULL;

// The distance from the camera of a view to the world in every pixel of an image of the depth of the room, which the engine hides what the app draws behind the world with. A point of the viewport of the view, from 0 at its top left to 1 at its bottom right, reads the image at the texture coordinates `u.x * x + u.y * y + u.z` and `v.x * x + v.y * y + v.z`, as the image of the camera does.
typedef struct HaylenXrTrackingDepth {
    HaylenStruct header;
    uint32_t view;
    HaylenBytes pixels;
    uint32_t width;
    uint32_t height;
    uint32_t stride;
    uint32_t unit;
    HaylenVec3 u;
    HaylenVec3 v;
} HaylenXrTrackingDepth;

// The id of the type of `HaylenXrTrackingDepth`, the hash of `haylen.xr.Tracking.Depth`.
static const uint64_t HAYLEN_XR_TRACKING_DEPTH_TYPE = 0x77D56D094AA0C420ULL;

// A joint of a hand.
typedef struct HaylenXrTrackingJoint {
    HaylenStruct header;
    HaylenXrSessionLocation location;
    float radius;
} HaylenXrTrackingJoint;

// The id of the type of `HaylenXrTrackingJoint`, the hash of `haylen.xr.Tracking.Joint`.
static const uint64_t HAYLEN_XR_TRACKING_JOINT_TYPE = 0x58874FA422B7E109ULL;

// A hand of the person that the runtime tracks.
typedef struct HaylenXrTrackingHand {
    HaylenStruct header;
    uint32_t handedness;
    float pinch;
    HaylenXrSessionLocation aim;
} HaylenXrTrackingHand;

// The id of the type of `HaylenXrTrackingHand`, the hash of `haylen.xr.Tracking.Hand`.
static const uint64_t HAYLEN_XR_TRACKING_HAND_TYPE = 0xBA3CA7B9F600BCFEULL;

// A joint of a body.
typedef struct HaylenXrTrackingBodyJoint {
    HaylenStruct header;
    HaylenXrSessionLocation location;
    float confidence;
} HaylenXrTrackingBodyJoint;

// The id of the type of `HaylenXrTrackingBodyJoint`, the hash of `haylen.xr.Tracking.BodyJoint`.
static const uint64_t HAYLEN_XR_TRACKING_BODY_JOINT_TYPE = 0xB445075E2CBC1D71ULL;

// A face that the runtime tracks.
typedef struct HaylenXrTrackingFace {
    HaylenStruct header;
    HaylenXrSessionLocation location;
    float upperConfidence;
    float lowerConfidence;
} HaylenXrTrackingFace;

// The id of the type of `HaylenXrTrackingFace`, the hash of `haylen.xr.Tracking.Face`.
static const uint64_t HAYLEN_XR_TRACKING_FACE_TYPE = 0xA3FF7442C98C24BEULL;

// A flat surface of the world around the person.
typedef struct HaylenXrTrackingPlane {
    HaylenStruct header;
    uint64_t id;
    HaylenXrSessionPose pose;
    uint32_t alignment;
    HaylenString label;
} HaylenXrTrackingPlane;

// The id of the type of `HaylenXrTrackingPlane`, the hash of `haylen.xr.Tracking.Plane`.
static const uint64_t HAYLEN_XR_TRACKING_PLANE_TYPE = 0xBFBB7E64ECE5D69FULL;

// A mesh of the surfaces of the world around the person.
typedef struct HaylenXrTrackingSceneMesh {
    HaylenStruct header;
    uint64_t id;
    HaylenXrSessionPose pose;
    HaylenString label;
} HaylenXrTrackingSceneMesh;

// The id of the type of `HaylenXrTrackingSceneMesh`, the hash of `haylen.xr.Tracking.SceneMesh`.
static const uint64_t HAYLEN_XR_TRACKING_SCENE_MESH_TYPE = 0xA45D8BB3E9CD98DCULL;

// A place fixed to the world, which the runtime follows as it learns more of the world.
typedef struct HaylenXrTrackingAnchor {
    HaylenStruct header;
    uint64_t id;
    HaylenXrSessionLocation location;
    HaylenString persistentId;
    HaylenString label;
} HaylenXrTrackingAnchor;

// The id of the type of `HaylenXrTrackingAnchor`, the hash of `haylen.xr.Tracking.Anchor`.
static const uint64_t HAYLEN_XR_TRACKING_ANCHOR_TYPE = 0xE979FD76AF31989EULL;

// A feature of a runtime that an extension needs.
typedef struct HaylenXrExtensionFeature {
    HaylenStruct header;
    HaylenString name;
    bool required;
} HaylenXrExtensionFeature;

// The id of the type of `HaylenXrExtensionFeature`, the hash of `haylen.xr.Extension.Feature`.
static const uint64_t HAYLEN_XR_EXTENSION_FEATURE_TYPE = 0xCDB21D74C4AF9ADFULL;

// How a request for a session ended.
enum HaylenXrSessionsOutcome { HAYLEN_XR_SESSIONS_OUTCOME_OPENED = 0, HAYLEN_XR_SESSIONS_OUTCOME_DENIED = 1, HAYLEN_XR_SESSIONS_OUTCOME_UNSUPPORTED = 2, HAYLEN_XR_SESSIONS_OUTCOME_FAILED = 3 };

// The session to open.
typedef struct HaylenXrSessionsOptions {
    HaylenStruct header;
    uint32_t mode;
    bool hasSpace;
    uint32_t space;
    const HaylenString* required;
    size_t requiredCount;
    const HaylenString* optional;
    size_t optionalCount;
} HaylenXrSessionsOptions;

// The id of the type of `HaylenXrSessionsOptions`, the hash of `haylen.xr.Sessions.Options`.
static const uint64_t HAYLEN_XR_SESSIONS_OPTIONS_TYPE = 0x993503FBAE4E0413ULL;

// The answer of a request for a session, which stays valid while the callback runs.
typedef struct HaylenXrSessionsOpened {
    HaylenStruct header;
    uint32_t outcome;
    HaylenHandle session;
    HaylenString message;
} HaylenXrSessionsOpened;

// The id of the type of `HaylenXrSessionsOpened`, the hash of `haylen.xr.Sessions.Opened`.
static const uint64_t HAYLEN_XR_SESSIONS_OPENED_TYPE = 0x85CA6E1FF7A42C8AULL;

// A session that the app or a plugin opened, whose text stays valid until the next call.
typedef struct HaylenXrSessionsInfo {
    HaylenStruct header;
    HaylenHandle session;
    uint32_t mode;
    uint32_t space;
    uint32_t state;
    HaylenString runtime;
} HaylenXrSessionsInfo;

// The id of the type of `HaylenXrSessionsInfo`, the hash of `haylen.xr.Sessions.Info`.
static const uint64_t HAYLEN_XR_SESSIONS_INFO_TYPE = 0x47DC4425B7969883ULL;

// A hand of the person in the frame that the app updates.
typedef struct HaylenXrSessionsHand {
    HaylenStruct header;
    uint32_t handedness;
    bool tracked;
    float pinch;
    HaylenXrSessionLocation aim;
} HaylenXrSessionsHand;

// The id of the type of `HaylenXrSessionsHand`, the hash of `haylen.xr.Sessions.Hand`.
static const uint64_t HAYLEN_XR_SESSIONS_HAND_TYPE = 0xE656102CEA4100BEULL;

// Both hands of the person.
typedef struct HaylenXrSessionsHands {
    HaylenStruct header;
    HaylenXrSessionsHand left;
    HaylenXrSessionsHand right;
} HaylenXrSessionsHands;

// The id of the type of `HaylenXrSessionsHands`, the hash of `haylen.xr.Sessions.Hands`.
static const uint64_t HAYLEN_XR_SESSIONS_HANDS_TYPE = 0xA53E49520C745C57ULL;

// The body of the person in the frame that the app updates.
typedef struct HaylenXrSessionsBody {
    HaylenStruct header;
    bool tracked;
} HaylenXrSessionsBody;

// The id of the type of `HaylenXrSessionsBody`, the hash of `haylen.xr.Sessions.Body`.
static const uint64_t HAYLEN_XR_SESSIONS_BODY_TYPE = 0x2FCC7ED9499C9A9FULL;

// The face of the person in the frame that the app updates.
typedef struct HaylenXrSessionsFace {
    HaylenStruct header;
    bool tracked;
    HaylenXrTrackingFace face;
} HaylenXrSessionsFace;

// The id of the type of `HaylenXrSessionsFace`, the hash of `haylen.xr.Sessions.Face`.
static const uint64_t HAYLEN_XR_SESSIONS_FACE_TYPE = 0x7CF8DCBAA8AC897EULL;

// A flat surface of the world, such as the floor, a wall or a table, whose text and outline stay valid while the sink receives it.
typedef struct HaylenXrSessionsPlane {
    HaylenStruct header;
    HaylenXrTrackingPlane plane;
    const HaylenVec2* polygon;
    size_t polygonCount;
} HaylenXrSessionsPlane;

// The id of the type of `HaylenXrSessionsPlane`, the hash of `haylen.xr.Sessions.Plane`.
static const uint64_t HAYLEN_XR_SESSIONS_PLANE_TYPE = 0xEF2B39B9F6181C5FULL;

// A mesh of the surfaces of the world, such as a room with its furniture, whose text stays valid while the sink receives it.
typedef struct HaylenXrSessionsSceneMesh {
    HaylenStruct header;
    HaylenXrTrackingSceneMesh mesh;
    uint64_t revision;
    uint32_t vertexCount;
    uint32_t indexCount;
} HaylenXrSessionsSceneMesh;

// The id of the type of `HaylenXrSessionsSceneMesh`, the hash of `haylen.xr.Sessions.SceneMesh`.
static const uint64_t HAYLEN_XR_SESSIONS_SCENE_MESH_TYPE = 0xACFFCB72AECD649CULL;

// A place that stays fixed to the world, whose texts stay valid while the sink receives it.
typedef struct HaylenXrSessionsAnchor {
    HaylenStruct header;
    HaylenXrTrackingAnchor anchor;
    bool addedByApp;
} HaylenXrSessionsAnchor;

// The id of the type of `HaylenXrSessionsAnchor`, the hash of `haylen.xr.Sessions.Anchor`.
static const uint64_t HAYLEN_XR_SESSIONS_ANCHOR_TYPE = 0xBA14C1C3EFA8B65EULL;

// A source of input, such as a controller, a hand, the gaze or a finger on a screen, whose text stays valid while the sink receives it.
typedef struct HaylenXrSessionsInput {
    HaylenStruct header;
    HaylenXrSessionInputSource source;
    HaylenString profile;
    uint64_t device;
} HaylenXrSessionsInput;

// The id of the type of `HaylenXrSessionsInput`, the hash of `haylen.xr.Sessions.Input`.
static const uint64_t HAYLEN_XR_SESSIONS_INPUT_TYPE = 0x4CDCA5174C6A39E5ULL;

// The camera of a view, such as the one of a phone, whose image the engine shows behind the world.
typedef struct HaylenXrSessionsCamera {
    HaylenStruct header;
    HaylenXrTrackingCameraImage image;
    uint32_t width;
    uint32_t height;
} HaylenXrSessionsCamera;

// The id of the type of `HaylenXrSessionsCamera`, the hash of `haylen.xr.Sessions.Camera`.
static const uint64_t HAYLEN_XR_SESSIONS_CAMERA_TYPE = 0x58C6BA2D07D3A348ULL;

// The light around the person that the runtime estimates, whose harmonics stay valid until the next call.
typedef struct HaylenXrSessionsLight {
    HaylenStruct header;
    bool estimated;
    HaylenXrTrackingLight light;
    const HaylenVec3* harmonics;
    size_t harmonicsCount;
} HaylenXrSessionsLight;

// The id of the type of `HaylenXrSessionsLight`, the hash of `haylen.xr.Sessions.Light`.
static const uint64_t HAYLEN_XR_SESSIONS_LIGHT_TYPE = 0x76972115E72DEEA1ULL;

// The distances from the camera of a view to the room, which `readDepth` reads.
typedef struct HaylenXrSessionsDepth {
    HaylenStruct header;
    uint32_t view;
    uint32_t width;
    uint32_t height;
    HaylenVec3 u;
    HaylenVec3 v;
    uint64_t revision;
} HaylenXrSessionsDepth;

// The id of the type of `HaylenXrSessionsDepth`, the hash of `haylen.xr.Sessions.Depth`.
static const uint64_t HAYLEN_XR_SESSIONS_DEPTH_TYPE = 0x4D5A286338EE8BE0ULL;

// A node of a model of a controller that moves, whose text stays valid while the sink receives it.
typedef struct HaylenXrSessionsModelNode {
    HaylenStruct header;
    HaylenString name;
    HaylenXrSessionModelNode node;
} HaylenXrSessionsModelNode;

// The id of the type of `HaylenXrSessionsModelNode`, the hash of `haylen.xr.Sessions.ModelNode`.
static const uint64_t HAYLEN_XR_SESSIONS_MODEL_NODE_TYPE = 0xA24D8670FB6AED60ULL;

// A runtime of XR, which a plugin adds to `Runtimes`: it tells whether it runs a mode of session and opens the sessions of that mode. The engine asks the runtimes in the order they were added, the last one first, so a plugin that adds a runtime for a mode serves that mode before the runtimes of the engine.
typedef struct HaylenXrRuntimeTable {
    // Returns the name of the runtime, such as `inline` or `webXr`, which the answers of the engine name.
    HaylenString (*getName)(void* self);
    // Tells whether the runtime runs a mode, and calls the callback once on the frame thread with the answer, at once or once the system answered.
    HaylenResult (*getSupport)(void* self, uint32_t mode, HaylenCallback done, HaylenError* error);
    // Opens a session and answers it at once in the state `idle`, which reports its states from then on through the callback on the frame thread, such as `ready` once the system made it, or why the runtime could not open it.
    HaylenResult (*open)(void* self, const HaylenXrRuntimeRequest* request, HaylenCallback events, HaylenObject tracking, HaylenObject* result, HaylenError* error);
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
    // Asks the runtime for the models of the controllers that the person holds, which it reports from the next `beginFrame` on where it draws them, in files of glTF that need no extension of glTF but those named. A runtime without models of its own reports none.
    HaylenResult (*requestModels)(void* self, const HaylenString* extensions, size_t extensionsCount, HaylenError* error);
    // Returns the models of controllers of the frame that `beginFrame` read, none before `requestModels` and on a runtime without models of its own.
    uint32_t (*getModelCount)(void* self);
    // Returns a model of a controller of the frame that `beginFrame` read.
    HaylenResult (*getModel)(void* self, uint32_t index, HaylenXrSessionModel* result, HaylenError* error);
    // Returns the file of a model, a binary file of glTF, which stays the same while the runtime offers the model.
    HaylenResult (*getModelData)(void* self, uint64_t model, HaylenBytes* result, HaylenError* error);
    // Returns the name of a node of a model that moves, the name of the node in its file.
    HaylenResult (*getModelNodeName)(void* self, uint64_t model, uint32_t node, HaylenString* result, HaylenError* error);
    // Returns the state of a node of a model that moves in the frame that `beginFrame` read.
    HaylenResult (*getModelNode)(void* self, uint64_t model, uint32_t node, HaylenXrSessionModelNode* result, HaylenError* error);
    // Returns the actions of the app that the runtime reads itself from the bindings of the request, none on a runtime that leaves them to the controls of the sources of input.
    uint32_t (*getActionCount)(void* self);
    // Returns the name of an action of the app that the runtime reads itself.
    HaylenResult (*getActionName)(void* self, uint32_t index, HaylenString* result, HaylenError* error);
    // Returns the state of an action of the app in the frame that `beginFrame` read, which rests while the session has no focus.
    HaylenResult (*getActionState)(void* self, uint32_t index, HaylenXrSessionActionState* result, HaylenError* error);
    // Returns how many features the runtime enabled for the session, of those that the request named and those that the extensions of the app asked for.
    uint32_t (*getFeatureCount)(void* self);
    // Returns a feature that the runtime enabled for the session, by its camelCase name of the engine, such as `handTracking`.
    HaylenResult (*getFeature)(void* self, uint32_t index, HaylenString* result, HaylenError* error);
    // Returns how many ways of mixing the views with the world the device of the session offers.
    uint32_t (*getBlendModeCount)(void* self);
    // Returns a way of mixing the views with the world that the device of the session offers.
    HaylenResult (*getOfferedBlendMode)(void* self, uint32_t index, uint32_t* result, HaylenError* error);
    // Returns how the device mixes the views of the frames with the world.
    uint32_t (*getBlendMode)(void* self);
    // Mixes the views of the next frames with the world in another of the ways that the device offers.
    HaylenResult (*setBlendMode)(void* self, uint32_t mode, HaylenError* error);
    // Fixes a place of the space of the session to the world, which the runtime follows as it learns more of the world and publishes with `Tracking.setAnchor` under the number that it returns, while a runtime that tracks no anchors answers `unsupported` and the engine keeps the place where it is.
    HaylenResult (*addAnchor)(void* self, const HaylenXrSessionPose* pose, uint64_t* result, HaylenError* error);
    // Lets go of an anchor that `addAnchor` made, which the runtime no longer follows nor publishes.
    HaylenResult (*removeAnchor)(void* self, uint64_t anchor, HaylenError* error);
    // Casts a ray into the world around the person in every frame from the next `beginFrame` on, whose hits the runtime publishes with `Tracking.setHits` under the number that it returns, while a runtime that finds no surfaces of the world answers `unsupported`.
    HaylenResult (*addHitTest)(void* self, const HaylenXrSessionHitTest* test, uint64_t* result, HaylenError* error);
    // Stops a hit test that `addHitTest` started, whose hits the runtime publishes no more.
    HaylenResult (*removeHitTest)(void* self, uint64_t test, HaylenError* error);
    // Returns a handle of the system behind the session by its name, such as `openXr.instance`, `openXr.session` or `openXr.getInstanceProcAddr`, which the extensions of plugins call the API of the system with, as the guide of XR lists for every runtime.
    HaylenResult (*getNative)(void* self, HaylenString name, uint64_t* result, HaylenError* error);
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
    // Tells the runtime the distances of the planes that the depth of the views of the frame spans, in reversed depth, 1 on the near plane and 0 on the far plane, which a runtime that reprojects the frame by the depth of its views reads, while one that takes no depth has nothing to do with it. The engine calls it in every frame that it draws, before `endFrame`.
    void (*setDepthRange)(void* self, float nearPlane, float farPlane);
    // Asks the runtime to end the session, which reports `stopping` and then `ended`.
    void (*close)(void* self);
    // Ends the session without reporting anything more and lets the object go.
    void (*release)(void* self);
} HaylenXrSessionTable;

// Where a runtime or an extension publishes what it tracks of a session of XR: the hands, the body and the face of a person, the planes, the meshes and the anchors of the world around them and the hits of the hit tests of the app, in the space of the session at the moment that the frame of `beginFrame` shows, and what a runtime of augmented reality sees of the world, the image of its camera, the light around the person and the depth of the room. The engine makes one for every runtime and every extension of each session, so the numbers of the planes, the meshes and the anchors of one never meet those of another, and keeps what each one published until it publishes it again, removes it or the session ends. Every call comes from the frame thread while the session begins its frame, from the runtime inside `beginFrame` or from an extension inside its `update`.
typedef struct HaylenXrTrackingTable {
    // Publishes a hand that the runtime tracks in the frame.
    HaylenResult (*setHand)(void* self, const HaylenXrTrackingHand* hand, const HaylenXrTrackingJoint* joints, size_t jointsCount, HaylenError* error);
    // Tells that the runtime no longer tracks a hand.
    void (*removeHand)(void* self, uint32_t handedness);
    // Publishes a plane of the world, which the runtime found or changed.
    HaylenResult (*setPlane)(void* self, const HaylenXrTrackingPlane* plane, const HaylenVec2* polygon, size_t polygonCount, HaylenError* error);
    // Tells that the runtime no longer tracks a plane.
    HaylenResult (*removePlane)(void* self, uint64_t id, HaylenError* error);
    // Publishes a mesh of the world, which the runtime found or changed.
    HaylenResult (*setMesh)(void* self, const HaylenXrTrackingSceneMesh* mesh, const HaylenVec3* vertices, size_t verticesCount, const uint32_t* indices, size_t indicesCount, HaylenError* error);
    // Tells that the runtime no longer tracks a mesh.
    HaylenResult (*removeMesh)(void* self, uint64_t id, HaylenError* error);
    // Publishes where an anchor is in the frame.
    HaylenResult (*setAnchor)(void* self, const HaylenXrTrackingAnchor* anchor, HaylenError* error);
    // Tells that an anchor is gone, such as a persistent anchor that the person erased.
    HaylenResult (*removeAnchor)(void* self, uint64_t id, HaylenError* error);
    // Publishes where the ray of a hit test of the app meets the world in the frame, nearest first, which the hits of the frame before give way to.
    HaylenResult (*setHits)(void* self, uint64_t test, const HaylenXrTrackingHit* hits, size_t hitsCount, HaylenError* error);
    // Publishes the image of the camera of a view in a buffer of the platform, which the GPU converts into the image of the camera without a copy of its pixels on the CPU and which the view shows from the next frame of the engine on, until the image of the next frame of the camera replaces it. The callback runs once on the frame thread when the GPU read the buffer for the conversion, or at once when the engine refuses the image, so a camera that recycles its buffers takes a buffer back only then. Fails with `invalid` for a size that is not positive, and with `unsupported` for a kind of buffer or a format that the graphics API of the app does not import, with a message that names it.
    HaylenResult (*setCamera)(void* self, const HaylenXrTrackingCameraImage* image, const HaylenGpuPlatformFrame* frame, double timestamp, HaylenCallback released, HaylenError* error);
    // Publishes the image of the camera of a view in pixels, which the engine copies and the view shows from the next frame of the engine on, until another image replaces it. Fails with `invalid` for a size that is not positive, a stride shorter than a row or pixels that end before the last row.
    HaylenResult (*setCameraPixels)(void* self, const HaylenXrTrackingCameraImage* image, const HaylenXrTrackingCameraPixels* pixels, HaylenError* error);
    // Tells that the camera of a view shows nothing more, such as while the runtime lost its camera, so the view shows the clear color of the app behind what it draws.
    HaylenResult (*removeCamera)(void* self, uint32_t view, HaylenError* error);
    // Publishes the light around the person in the frame. Fails with `invalid` for an intensity that is not a finite number of at least 0, a main direction without a length or harmonics that are neither none nor nine.
    HaylenResult (*setLight)(void* self, const HaylenXrTrackingLight* light, const HaylenVec3* harmonics, size_t harmonicsCount, HaylenError* error);
    // Tells that the runtime no longer estimates the light around the person.
    HaylenResult (*removeLight)(void* self, HaylenError* error);
    // Publishes the depth of the room of a view in the frame, which the engine copies. Fails with `invalid` for a size that is not positive, a stride shorter than a row or pixels that end before the last row.
    HaylenResult (*setDepth)(void* self, const HaylenXrTrackingDepth* depth, HaylenError* error);
    // Tells that the runtime no longer measures the depth of the room of a view.
    HaylenResult (*removeDepth)(void* self, uint32_t view, HaylenError* error);
    // Publishes the body that the runtime tracks in the frame: the one of the person who wears the headset, or of the person whom the camera of a phone sees.
    HaylenResult (*setBody)(void* self, const HaylenXrTrackingBodyJoint* joints, size_t jointsCount, HaylenError* error);
    // Tells that the runtime no longer tracks the body.
    void (*removeBody)(void* self);
    // Publishes the face that the runtime tracks in the frame: the one of the person who wears the headset, or of the person whom the camera of a phone sees.
    HaylenResult (*setFace)(void* self, const HaylenXrTrackingFace* face, const float* weights, size_t weightsCount, HaylenError* error);
    // Tells that the runtime no longer tracks the face.
    void (*removeFace)(void* self);
} HaylenXrTrackingTable;

// An extension of the sessions of XR, which a plugin adds to `Extensions` for a feature that a runtime offers behind a permission or an extension of its API, such as the joints of the hands, the planes and the meshes of the world, persistent anchors, the gaze, the face or the body. Before a runtime opens a session, the engine asks every extension for the features of that runtime that it needs, and adds them to the request, so a runtime of OpenXR enables the extensions of its API and a browser asks for the features of WebXR. Once the session opened, the extension reaches the system through the handles of `Session.getNative`, reads what it tracks in every frame and publishes it through the `Tracking` that it received, which the app reads as the hands, planes, meshes and anchors of the session. The plugin owns the permission of the feature and asks for it through the permission contract before the app opens the session.
typedef struct HaylenXrExtensionTable {
    // Returns the name of the extension, which the messages of the engine show.
    HaylenString (*getName)(void* self);
    // Writes the features that the extension needs of a runtime for a session of a mode, none where the extension does nothing on that runtime.
    void (*listFeatures)(void* self, HaylenString runtime, uint32_t mode, HaylenSink features);
    // Tells that a session opened with the features that the extension asked for, which `Session.getFeature` lists where the runtime enabled them.
    // The pointer may be null. A call then does nothing.
    HaylenResult (*start)(void* self, HaylenObject session, HaylenObject tracking, HaylenError* error);
    // Tells that the session began a frame, which the extension reads what it tracks for and publishes before the app updates.
    // The pointer may be null. A call then does nothing.
    HaylenResult (*update)(void* self, HaylenObject session, const HaylenXrSessionFrame* frame, HaylenError* error);
    // Tells that the session ended, so the extension lets go of what it holds of it.
    // The pointer may be null. A call then does nothing.
    void (*stop)(void* self, HaylenObject session);
} HaylenXrExtensionTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenXrRuntimesTable`.
static const char HAYLEN_XR_RUNTIMES_SERVICE[] = "haylen.xr.Runtimes";

// The runtimes of XR that the engine, the platforms and plugins add, which the engine asks for the modes of sessions, the runtime added last first.
typedef struct HaylenXrRuntimesTable {
    // Adds a runtime under an owner, whose end removes it.
    HaylenResult (*add)(void* self, HaylenObject runtime, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a runtime, so the engine no longer asks it, while a session that it opened ends.
    HaylenResult (*remove)(void* self, HaylenHandle runtime, HaylenError* error);
} HaylenXrRuntimesTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenXrExtensionsTable`.
static const char HAYLEN_XR_EXTENSIONS_SERVICE[] = "haylen.xr.Extensions";

// The extensions of the sessions of XR that plugins add, which every session that opens after an extension was added asks for its features and tells of its frames.
typedef struct HaylenXrExtensionsTable {
    // Adds an extension under an owner, whose end removes it.
    HaylenResult (*add)(void* self, HaylenObject extension, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes an extension, which hears of no session anymore after it heard `stop` for every session that it started with.
    HaylenResult (*remove)(void* self, HaylenHandle extension, HaylenError* error);
} HaylenXrExtensionsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenXrSessionsTable`.
static const char HAYLEN_XR_SESSIONS_SERVICE[] = "haylen.xr.Sessions";

// The sessions of XR of the app for plugins, which ask whether a runtime runs a mode, open a session, read in every frame where the person and the spaces are and what the session tracks, and end the session. The bus tells of every change of the state of a session as `XrSessionStateChanged`, and an extension that the plugin adds to `Extensions` receives the session itself, to add layers and to publish what it tracks.
typedef struct HaylenXrSessionsTable {
    // Asks the runtimes whether they run sessions of a mode, the runtime added last first, and calls the callback once on the frame thread, at once or once the system answered, with `denied` or `unsupported` and the reasons of every runtime where none grants the mode.
    HaylenResult (*getSupport)(void* self, uint32_t mode, HaylenOwner owner, HaylenCallback answered, HaylenError* error);
    // Opens a session on the first runtime that grants its mode and calls the callback once on the frame thread, with the session once the system made it or with why there is none. It fails with `invalid` for an immersive session while another one is open, since the person sees one immersive world at a time.
    HaylenResult (*open)(void* self, const HaylenXrSessionsOptions* options, HaylenOwner owner, HaylenCallback opened, HaylenError* error);
    // Writes the sessions of the app that have not ended, those that scripts and other plugins opened too, in the order they were asked for.
    void (*list)(void* self, HaylenSink sessions);
    // Returns what a session is and the state that it has now.
    HaylenResult (*getInfo)(void* self, HaylenHandle session, HaylenXrSessionsInfo* result, HaylenError* error);
    // Returns the frame of the session that the app updates, which the engine reads in the stage `haylen.stage.input`, without a view before the first frame.
    HaylenResult (*getFrame)(void* self, HaylenHandle session, HaylenXrSessionFrame* result, HaylenError* error);
    // Returns a view of the frame that the app updates, such as an eye of a headset, in the space of the session.
    HaylenResult (*getView)(void* self, HaylenHandle session, uint32_t index, HaylenXrSessionView* result, HaylenError* error);
    // Tells where a space is in the space of the session at the moment that the frame shows, such as the head of the person as the space `viewer`. It fails with `unsupported` for a space that the runtime does not have and while the session does not run.
    HaylenResult (*locate)(void* self, HaylenHandle session, uint32_t space, HaylenXrSessionLocation* result, HaylenError* error);
    // Writes the sources of input of the frame that the app updates, in the order the runtime lists them.
    HaylenResult (*listInputs)(void* self, HaylenHandle session, HaylenSink inputs, HaylenError* error);
    // Writes the bounds of the area that the person set up to walk in, a polygon on the floor of the space `stage`, and returns how many points it has, 0 where the runtime knows none.
    HaylenResult (*readBounds)(void* self, HaylenHandle session, varn_dataview* points, uint32_t* result, HaylenError* error);
    // Returns both hands and writes the joints of both in one call. It fails with `unsupported` where neither the runtime nor an extension tracks hands.
    HaylenResult (*readHands)(void* self, HaylenHandle session, varn_dataview* joints, HaylenXrSessionsHands* result, HaylenError* error);
    // Returns whether the body is tracked and writes its joints in one call. It fails with `unsupported` where neither the runtime nor an extension tracks a body.
    HaylenResult (*readBody)(void* self, HaylenHandle session, varn_dataview* joints, HaylenXrSessionsBody* result, HaylenError* error);
    // Returns the face and writes its expressions in one call. It fails with `unsupported` where neither the runtime nor an extension tracks a face.
    HaylenResult (*readFace)(void* self, HaylenHandle session, varn_dataview* expressions, HaylenXrSessionsFace* result, HaylenError* error);
    // Writes the flat surfaces of the world, in the order they were found. It fails with `unsupported` where neither the runtime nor an extension finds planes.
    HaylenResult (*listPlanes)(void* self, HaylenHandle session, HaylenSink planes, HaylenError* error);
    // Writes the meshes of the surfaces of the world without their triangles, in the order they were found. It fails with `unsupported` where neither the runtime nor an extension finds meshes.
    HaylenResult (*listSceneMeshes)(void* self, HaylenHandle session, HaylenSink meshes, HaylenError* error);
    // Writes the triangles of a mesh of the world in one call. It fails with `notFound` for a mesh that the session no longer tracks and with `invalid` for memory that is too small, and writes nothing then.
    HaylenResult (*readSceneMesh)(void* self, HaylenHandle session, uint64_t mesh, varn_dataview* vertices, varn_dataview* indices, HaylenError* error);
    // Writes the anchors of the session, those that the app added and those that the runtime and the extensions publish, in the order they came.
    HaylenResult (*listAnchors)(void* self, HaylenHandle session, HaylenSink anchors, HaylenError* error);
    // Fixes a place of the space of the session to the world, such as where a hit test met the floor, and returns its number, which `listAnchors` lists it under. A runtime that tracks no anchors keeps it where it is. It fails with `invalid` for a pose without a finite position and a turn of length 1 and for more anchors than a session holds, and with `unsupported` while the session does not run.
    HaylenResult (*addAnchor)(void* self, HaylenHandle session, const HaylenXrSessionPose* pose, HaylenOwner owner, uint64_t* result, HaylenError* error);
    // Removes an anchor that the app added. It fails with `notFound` for an anchor that the session does not have, and with `invalid` for one that the runtime or an extension published, which takes it out itself.
    HaylenResult (*removeAnchor)(void* self, HaylenHandle session, uint64_t anchor, HaylenError* error);
    // Casts a ray into the world around the person in every frame from the next one on, such as from the middle of the screen of a phone. It fails with `unsupported` for a runtime that finds no surfaces of the world and while the session does not run, and with `invalid` for a ray without a length, for no kind and for more hit tests than a session holds.
    HaylenResult (*addHitTest)(void* self, HaylenHandle session, const HaylenXrSessionHitTest* test, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Writes the places where the ray of a hit test meets the world in the frame that the app updates, the nearest first, none where it meets nothing.
    HaylenResult (*readHits)(void* self, HaylenHandle test, HaylenSink hits, HaylenError* error);
    // Stops a hit test.
    HaylenResult (*removeHitTest)(void* self, HaylenHandle test, HaylenError* error);
    // Writes the cameras of the views whose images the runtime publishes. It fails with `unsupported` where neither the runtime nor an extension publishes one.
    HaylenResult (*listCameras)(void* self, HaylenHandle session, HaylenSink cameras, HaylenError* error);
    // Returns the texture of the camera of a view, which shows the newest image in every frame while the runtime publishes the camera, so a plugin asks for it once. A copy of its pixels never leaves the GPU. It fails with `notFound` for a view without a camera.
    HaylenResult (*getCameraTexture)(void* self, HaylenHandle session, uint32_t view, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Returns the light around the person in the frame that the app updates. It fails with `unsupported` where neither the runtime nor an extension estimates light.
    HaylenResult (*getLight)(void* self, HaylenHandle session, HaylenXrSessionsLight* result, HaylenError* error);
    // Writes the images of the depth of the room, one for each view that the runtime measures, without their distances. It fails with `unsupported` where neither the runtime nor an extension measures depth.
    HaylenResult (*listDepths)(void* self, HaylenHandle session, HaylenSink depths, HaylenError* error);
    // Writes the distances of the image of a view in one call. It fails with `notFound` for a view without depth, and with `invalid` for memory that is too small, and writes nothing then.
    HaylenResult (*readDepth)(void* self, HaylenHandle session, uint32_t view, varn_dataview* meters, HaylenError* error);
    // Returns the distance to the world at a point of a view in meters, 0 where the camera measured nothing. It fails with `notFound` for a view without depth.
    HaylenResult (*getDistance)(void* self, HaylenHandle session, uint32_t view, HaylenVec2 point, float* result, HaylenError* error);
    // Asks the runtime for the models of the controllers that the person holds, which `listModels` lists from the next frame on where the runtime draws them.
    HaylenResult (*requestModels)(void* self, HaylenHandle session, const HaylenString* extensions, size_t extensionsCount, HaylenError* error);
    // Writes the models of the controllers of the frame that the app updates, none before `requestModels` and on a runtime without models of its own.
    HaylenResult (*listModels)(void* self, HaylenHandle session, HaylenSink models, HaylenError* error);
    // Writes the nodes of a model that move, such as the trigger and the buttons, in the frame that the app updates. It fails with `notFound` for a model that the runtime no longer offers.
    HaylenResult (*listModelNodes)(void* self, HaylenHandle session, uint64_t model, HaylenSink nodes, HaylenError* error);
    // Returns the file of a model, a binary file of glTF, which stays the same while the runtime offers the model, so a plugin reads it once.
    HaylenResult (*getModelData)(void* self, HaylenHandle session, uint64_t model, HaylenBytes* result, HaylenError* error);
    // Asks the runtime to end a session, which reports `stopping` and then `ended` on the bus.
    HaylenResult (*close)(void* self, HaylenHandle session, HaylenError* error);
} HaylenXrSessionsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenXrSystemRuntimeTable`.
static const char HAYLEN_XR_SYSTEM_RUNTIME_SERVICE[] = "haylen.xr.SystemRuntime";

// The runtime of XR of the platform, such as WebXR of a browser, which the runtime of the platform provides and the XR plugin adds to `Runtimes` after the runtime `inline` of every engine.
typedef struct HaylenXrSystemRuntimeTable {
    // Returns the runtime, which stays valid while the process runs.
    HaylenResult (*getRuntime)(void* self, HaylenObject* result, HaylenError* error);
} HaylenXrSystemRuntimeTable;

#ifdef __cplusplus
}
#endif
