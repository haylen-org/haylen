// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `80b6149bdf98cc37a58652e0b8cdfa77cf0f7dbd5bafc858f59595d4b30f2158`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenGpu.h"

#ifdef __cplusplus
extern "C" {
#endif

// The 3D renderer of the engine, which the built-in plugin `haylen.graphics3d` provides: the meshes, models, materials, render worlds, lights, cameras and views that plugins of every language make and draw, and the effects of the post chain, the tone mappings and the passes that they add to the views.

// What the method reads of a view beyond its light.
typedef struct HaylenGraphics3DAntialiasing3DNeeds {
    HaylenStruct header;
    bool motion;
    bool jitter;
    bool reactive;
    bool color;
    bool upscales;
} HaylenGraphics3DAntialiasing3DNeeds;

// The id of the type of `HaylenGraphics3DAntialiasing3DNeeds`, the hash of `haylen.graphics3d.Antialiasing3D.Needs`.
static const uint64_t HAYLEN_GRAPHICS3D_ANTIALIASING3D_NEEDS_TYPE = 0x4BC06B8CFD742892ULL;

// The view that the method smooths. Images are the ids of `haylen.gpu.NativeInterop`, 0 where the view has none, and an image of a view of two eyes is an array of two layers, one for each eye.
typedef struct HaylenGraphics3DAntialiasing3DFrame {
    HaylenStruct header;
    uint64_t view;
    HaylenObject images;
    uint64_t frame;
    uint32_t views;
    HaylenVec2 size;
    HaylenVec2 outputSize;
    bool compresses;
    uint64_t light;
    uint64_t output;
    uint64_t additive;
    uint64_t additiveOutput;
    uint64_t depth;
    float farDepth;
    uint64_t motion;
    HaylenVec2 jitter;
    HaylenVec2 previousJitter;
    HaylenMat4 viewMatrix;
    HaylenMat4 projection;
    bool history;
    uint64_t stillFrames;
    float exposure;
    uint64_t autoExposure;
    uint64_t reactive;
    uint64_t color;
} HaylenGraphics3DAntialiasing3DFrame;

// The id of the type of `HaylenGraphics3DAntialiasing3DFrame`, the hash of `haylen.graphics3d.Antialiasing3D.Frame`.
static const uint64_t HAYLEN_GRAPHICS3D_ANTIALIASING3D_FRAME_TYPE = 0x1EFD559EA7D7975EULL;

// What the method made of the frame.
typedef struct HaylenGraphics3DAntialiasing3DResult {
    HaylenStruct header;
    uint64_t light;
    uint64_t additive;
    bool settling;
} HaylenGraphics3DAntialiasing3DResult;

// The id of the type of `HaylenGraphics3DAntialiasing3DResult`, the hash of `haylen.graphics3d.Antialiasing3D.Result`.
static const uint64_t HAYLEN_GRAPHICS3D_ANTIALIASING3D_RESULT_TYPE = 0xC3654C0643351A8CULL;

// The type of a value of a behavior graph.
enum HaylenGraphics3DBehaviorCall3DValueType { HAYLEN_GRAPHICS3D_BEHAVIOR_CALL3D_VALUE_TYPE_BOOL = 0, HAYLEN_GRAPHICS3D_BEHAVIOR_CALL3D_VALUE_TYPE_FLOAT = 1, HAYLEN_GRAPHICS3D_BEHAVIOR_CALL3D_VALUE_TYPE_FLOAT2 = 2, HAYLEN_GRAPHICS3D_BEHAVIOR_CALL3D_VALUE_TYPE_FLOAT3 = 3, HAYLEN_GRAPHICS3D_BEHAVIOR_CALL3D_VALUE_TYPE_FLOAT4 = 4, HAYLEN_GRAPHICS3D_BEHAVIOR_CALL3D_VALUE_TYPE_FLOAT2X2 = 5, HAYLEN_GRAPHICS3D_BEHAVIOR_CALL3D_VALUE_TYPE_FLOAT3X3 = 6, HAYLEN_GRAPHICS3D_BEHAVIOR_CALL3D_VALUE_TYPE_FLOAT4X4 = 7, HAYLEN_GRAPHICS3D_BEHAVIOR_CALL3D_VALUE_TYPE_INT = 8, HAYLEN_GRAPHICS3D_BEHAVIOR_CALL3D_VALUE_TYPE_REF = 9, HAYLEN_GRAPHICS3D_BEHAVIOR_CALL3D_VALUE_TYPE_CUSTOM = 10 };

// A value of a behavior graph.
typedef struct HaylenGraphics3DBehaviorCall3DValue {
    HaylenStruct header;
    uint32_t type;
    const double* numbers;
    size_t numbersCount;
    HaylenString reference;
} HaylenGraphics3DBehaviorCall3DValue;

// The id of the type of `HaylenGraphics3DBehaviorCall3DValue`, the hash of `haylen.graphics3d.BehaviorCall3D.Value`.
static const uint64_t HAYLEN_GRAPHICS3D_BEHAVIOR_CALL3D_VALUE_TYPE = 0x5C8DC2BCE95CE8ECULL;

// What a socket of a node carries.
enum HaylenGraphics3DBehaviorOperation3DSocketKind { HAYLEN_GRAPHICS3D_BEHAVIOR_OPERATION3D_SOCKET_KIND_INPUT = 0, HAYLEN_GRAPHICS3D_BEHAVIOR_OPERATION3D_SOCKET_KIND_OUTPUT = 1, HAYLEN_GRAPHICS3D_BEHAVIOR_OPERATION3D_SOCKET_KIND_ENTRY = 2, HAYLEN_GRAPHICS3D_BEHAVIOR_OPERATION3D_SOCKET_KIND_FLOW = 3 };

// What activates a node besides the flows that lead to it.
enum HaylenGraphics3DBehaviorOperation3DTrigger { HAYLEN_GRAPHICS3D_BEHAVIOR_OPERATION3D_TRIGGER_NONE = 0, HAYLEN_GRAPHICS3D_BEHAVIOR_OPERATION3D_TRIGGER_START = 1, HAYLEN_GRAPHICS3D_BEHAVIOR_OPERATION3D_TRIGGER_TICK = 2 };

// A socket of a node.
typedef struct HaylenGraphics3DBehaviorOperation3DSocket {
    HaylenStruct header;
    uint32_t kind;
    HaylenString id;
    uint32_t type;
} HaylenGraphics3DBehaviorOperation3DSocket;

// The id of the type of `HaylenGraphics3DBehaviorOperation3DSocket`, the hash of `haylen.graphics3d.BehaviorOperation3D.Socket`.
static const uint64_t HAYLEN_GRAPHICS3D_BEHAVIOR_OPERATION3D_SOCKET_TYPE = 0x5FE127C687C405DDULL;

// A node of a graph that names the operation.
typedef struct HaylenGraphics3DBehaviorOperation3DOptions {
    HaylenStruct header;
    HaylenString configuration;
    const HaylenGraphics3DBehaviorOperation3DSocket* inputs;
    size_t inputsCount;
} HaylenGraphics3DBehaviorOperation3DOptions;

// The id of the type of `HaylenGraphics3DBehaviorOperation3DOptions`, the hash of `haylen.graphics3d.BehaviorOperation3D.Options`.
static const uint64_t HAYLEN_GRAPHICS3D_BEHAVIOR_OPERATION3D_OPTIONS_TYPE = 0x898702C14DF3D032ULL;

// What the operation keeps for a node.
typedef struct HaylenGraphics3DBehaviorOperation3DNode {
    HaylenStruct header;
    uint64_t id;
    uint32_t trigger;
    uint32_t stateCount;
} HaylenGraphics3DBehaviorOperation3DNode;

// The id of the type of `HaylenGraphics3DBehaviorOperation3DNode`, the hash of `haylen.graphics3d.BehaviorOperation3D.Node`.
static const uint64_t HAYLEN_GRAPHICS3D_BEHAVIOR_OPERATION3D_NODE_TYPE = 0xD4429CB350581248ULL;

// Why a node runs.
typedef struct HaylenGraphics3DBehaviorOperation3DActivation {
    HaylenStruct header;
    uint32_t entry;
    uint32_t step;
} HaylenGraphics3DBehaviorOperation3DActivation;

// The id of the type of `HaylenGraphics3DBehaviorOperation3DActivation`, the hash of `haylen.graphics3d.BehaviorOperation3D.Activation`.
static const uint64_t HAYLEN_GRAPHICS3D_BEHAVIOR_OPERATION3D_ACTIVATION_TYPE = 0xC63A07330FACF7B4ULL;

// What an app asks of a new control.
typedef struct HaylenGraphics3DCameraControl3DOptions {
    HaylenStruct header;
    HaylenString settings;
} HaylenGraphics3DCameraControl3DOptions;

// The id of the type of `HaylenGraphics3DCameraControl3DOptions`, the hash of `haylen.graphics3d.CameraControl3D.Options`.
static const uint64_t HAYLEN_GRAPHICS3D_CAMERA_CONTROL3D_OPTIONS_TYPE = 0x1E3356F4FE60D1B1ULL;

// What a control moves of a camera.
typedef struct HaylenGraphics3DCameraControl3DPose {
    HaylenStruct header;
    HaylenVec3 position;
    HaylenQuat rotation;
    float fieldOfView;
} HaylenGraphics3DCameraControl3DPose;

// The id of the type of `HaylenGraphics3DCameraControl3DPose`, the hash of `haylen.graphics3d.CameraControl3D.Pose`.
static const uint64_t HAYLEN_GRAPHICS3D_CAMERA_CONTROL3D_POSE_TYPE = 0x8F9CB26BAB1A2E88ULL;

// The input of a frame, gathered from the mouse, the touch, the keyboard and the gamepad as the controls of the engine take it.
typedef struct HaylenGraphics3DCameraControl3DInput {
    HaylenStruct header;
    HaylenVec2 rotate;
    HaylenVec2 pan;
    float zoom;
    HaylenVec3 move;
    float roll;
    bool focused;
    HaylenVec2 focus;
    float aspect;
    bool fast;
    bool reducedMotion;
    bool targeted;
    HaylenVec3 target;
} HaylenGraphics3DCameraControl3DInput;

// The id of the type of `HaylenGraphics3DCameraControl3DInput`, the hash of `haylen.graphics3d.CameraControl3D.Input`.
static const uint64_t HAYLEN_GRAPHICS3D_CAMERA_CONTROL3D_INPUT_TYPE = 0xFEFF6F6792BEBDAFULL;

// What an image holds.
typedef struct HaylenGraphics3DEffectImages3DShape {
    HaylenStruct header;
    uint32_t width;
    uint32_t height;
    uint32_t eyes;
    uint32_t format;
} HaylenGraphics3DEffectImages3DShape;

// The id of the type of `HaylenGraphics3DEffectImages3DShape`, the hash of `haylen.graphics3d.EffectImages3D.Shape`.
static const uint64_t HAYLEN_GRAPHICS3D_EFFECT_IMAGES3D_SHAPE_TYPE = 0x0EE56F9DAD9E83B9ULL;

// An image to draw into.
typedef struct HaylenGraphics3DEffectImages3DImage {
    HaylenStruct header;
    uint64_t image;
    bool filled;
} HaylenGraphics3DEffectImages3DImage;

// The id of the type of `HaylenGraphics3DEffectImages3DImage`, the hash of `haylen.graphics3d.EffectImages3D.Image`.
static const uint64_t HAYLEN_GRAPHICS3D_EFFECT_IMAGES3D_IMAGE_TYPE = 0xAB2ED7CC5CB2CDB1ULL;

// Two images that take turns from frame to frame, as a history needs them.
typedef struct HaylenGraphics3DEffectImages3DTurns {
    HaylenStruct header;
    uint64_t current;
    uint64_t previous;
    bool filled;
} HaylenGraphics3DEffectImages3DTurns;

// The id of the type of `HaylenGraphics3DEffectImages3DTurns`, the hash of `haylen.graphics3d.EffectImages3D.Turns`.
static const uint64_t HAYLEN_GRAPHICS3D_EFFECT_IMAGES3D_TURNS_TYPE = 0x93632C18A2D51BD8ULL;

// The level of the 3D renderer on a device.
enum HaylenGraphics3DViewEffect3DTier { HAYLEN_GRAPHICS3D_VIEW_EFFECT3D_TIER_PORTABLE = 0, HAYLEN_GRAPHICS3D_VIEW_EFFECT3D_TIER_MODERN = 1 };

// How an effect runs on a device.
enum HaylenGraphics3DViewEffect3DState { HAYLEN_GRAPHICS3D_VIEW_EFFECT3D_STATE_SUPPORTED = 0, HAYLEN_GRAPHICS3D_VIEW_EFFECT3D_STATE_FALLBACK = 1, HAYLEN_GRAPHICS3D_VIEW_EFFECT3D_STATE_UNSUPPORTED = 2 };

// How the effect runs on a device.
typedef struct HaylenGraphics3DViewEffect3DSupport {
    HaylenStruct header;
    uint32_t state;
    HaylenString reason;
} HaylenGraphics3DViewEffect3DSupport;

// The id of the type of `HaylenGraphics3DViewEffect3DSupport`, the hash of `haylen.graphics3d.ViewEffect3D.Support`.
static const uint64_t HAYLEN_GRAPHICS3D_VIEW_EFFECT3D_SUPPORT_TYPE = 0x65CABF593159C648ULL;

// What the effect reads of a view beyond its depth and normals.
typedef struct HaylenGraphics3DViewEffect3DNeeds {
    HaylenStruct header;
    bool motion;
    bool previousLight;
    float voxelSize;
    float voxelCenterDistance;
} HaylenGraphics3DViewEffect3DNeeds;

// The id of the type of `HaylenGraphics3DViewEffect3DNeeds`, the hash of `haylen.graphics3d.ViewEffect3D.Needs`.
static const uint64_t HAYLEN_GRAPHICS3D_VIEW_EFFECT3D_NEEDS_TYPE = 0xA2DBFF16BA3A0E5AULL;

// The images of the light of the screen that the effect writes. An effect writes every pixel of them, and keeps what an effect before it wrote by drawing over or under it.
typedef struct HaylenGraphics3DViewEffect3DOutputs {
    HaylenStruct header;
    uint32_t occlusion;
    bool reflections;
    bool indirect;
} HaylenGraphics3DViewEffect3DOutputs;

// The id of the type of `HaylenGraphics3DViewEffect3DOutputs`, the hash of `haylen.graphics3d.ViewEffect3D.Outputs`.
static const uint64_t HAYLEN_GRAPHICS3D_VIEW_EFFECT3D_OUTPUTS_TYPE = 0x880D1CB443084755ULL;

// The matrices of one eye of a view and the numbers that turn a pixel and a depth of its depth image into a point in the space of the camera and back, which the functions of `haylen/3d/view3d.glsl` of the shader library take as four rows.
typedef struct HaylenGraphics3DViewEffect3DEye {
    HaylenStruct header;
    HaylenMat4 viewMatrix;
    HaylenMat4 projection;
    HaylenVec4 size;
    HaylenVec4 scales;
    HaylenVec4 offsets;
    HaylenVec4 depth;
} HaylenGraphics3DViewEffect3DEye;

// The id of the type of `HaylenGraphics3DViewEffect3DEye`, the hash of `haylen.graphics3d.ViewEffect3D.Eye`.
static const uint64_t HAYLEN_GRAPHICS3D_VIEW_EFFECT3D_EYE_TYPE = 0xEF85414165950BFAULL;

// A light of the view that asks for contact shadows, in the space of the camera.
typedef struct HaylenGraphics3DViewEffect3DContactLight {
    HaylenStruct header;
    HaylenVec3 direction;
    HaylenVec3 position;
    bool positional;
    float range;
    uint32_t channel;
} HaylenGraphics3DViewEffect3DContactLight;

// The id of the type of `HaylenGraphics3DViewEffect3DContactLight`, the hash of `haylen.graphics3d.ViewEffect3D.ContactLight`.
static const uint64_t HAYLEN_GRAPHICS3D_VIEW_EFFECT3D_CONTACT_LIGHT_TYPE = 0x780E7B74D64401CDULL;

// A level of the volume of voxels, whose voxels are twice as large as those of the level before. Its four numbers are those of the block `haylen_voxels` of `haylen/3d/voxels3d.glsl`.
typedef struct HaylenGraphics3DViewEffect3DVoxelLevel {
    HaylenStruct header;
    uint64_t light;
    uint64_t surfaces;
    uint64_t normals;
    HaylenVec4 place;
    HaylenVec4 lowest;
    HaylenVec4 highest;
} HaylenGraphics3DViewEffect3DVoxelLevel;

// The id of the type of `HaylenGraphics3DViewEffect3DVoxelLevel`, the hash of `haylen.graphics3d.ViewEffect3D.VoxelLevel`.
static const uint64_t HAYLEN_GRAPHICS3D_VIEW_EFFECT3D_VOXEL_LEVEL_TYPE = 0xA29AB555EC115967ULL;

// The volume of voxels around the camera, with the light of the world.
typedef struct HaylenGraphics3DViewEffect3DVoxels {
    HaylenStruct header;
    const HaylenGraphics3DViewEffect3DVoxelLevel* levels;
    size_t levelsCount;
    HaylenVec4 counts;
    uint64_t sampler;
} HaylenGraphics3DViewEffect3DVoxels;

// The id of the type of `HaylenGraphics3DViewEffect3DVoxels`, the hash of `haylen.graphics3d.ViewEffect3D.Voxels`.
static const uint64_t HAYLEN_GRAPHICS3D_VIEW_EFFECT3D_VOXELS_TYPE = 0x8A32A1297405B3ECULL;

// The place of the view in the larger image that it draws a part of, as each tile of a capture does, in pixels.
typedef struct HaylenGraphics3DViewEffect3DTile {
    HaylenStruct header;
    int32_t x;
    int32_t y;
    int32_t width;
    int32_t height;
    int32_t reach;
    uint64_t capture;
} HaylenGraphics3DViewEffect3DTile;

// The id of the type of `HaylenGraphics3DViewEffect3DTile`, the hash of `haylen.graphics3d.ViewEffect3D.Tile`.
static const uint64_t HAYLEN_GRAPHICS3D_VIEW_EFFECT3D_TILE_TYPE = 0xC33985AE381174C9ULL;

// The view that the effect draws for. Images are the ids of `haylen.gpu.NativeInterop`, which `haylen.gpu.GraphicsDevice` takes as its images too, 0 where the view has none, and an image of a view of two eyes is an array of two layers, one for each eye. The lists stay valid until `render` returns.
typedef struct HaylenGraphics3DViewEffect3DFrame {
    HaylenStruct header;
    uint64_t view;
    HaylenObject images;
    uint64_t frame;
    uint64_t stillFrames;
    uint32_t tier;
    HaylenVec2 size;
    const HaylenGraphics3DViewEffect3DEye* eyes;
    size_t eyesCount;
    uint64_t depth;
    float farDepth;
    uint64_t normals;
    uint64_t motion;
    bool history;
    uint64_t previousDepth;
    const HaylenGraphics3DViewEffect3DEye* previousEyes;
    size_t previousEyesCount;
    uint64_t previousLight;
    HaylenGraphics3DViewEffect3DVoxels voxels;
    uint64_t occlusion;
    uint64_t reflections;
    uint64_t indirect;
    HaylenGraphics3DViewEffect3DOutputs written;
    const HaylenGraphics3DViewEffect3DContactLight* contactLights;
    size_t contactLightsCount;
    float pixelsPerPoint;
    HaylenGraphics3DViewEffect3DTile tile;
} HaylenGraphics3DViewEffect3DFrame;

// The id of the type of `HaylenGraphics3DViewEffect3DFrame`, the hash of `haylen.graphics3d.ViewEffect3D.Frame`.
static const uint64_t HAYLEN_GRAPHICS3D_VIEW_EFFECT3D_FRAME_TYPE = 0x8644A8F33B9F93C6ULL;

// How the effect draws in the tiles of a capture otherwise than in a whole view.
typedef struct HaylenGraphics3DViewEffect3DTileChange {
    HaylenStruct header;
    HaylenString sentence;
} HaylenGraphics3DViewEffect3DTileChange;

// The id of the type of `HaylenGraphics3DViewEffect3DTileChange`, the hash of `haylen.graphics3d.ViewEffect3D.TileChange`.
static const uint64_t HAYLEN_GRAPHICS3D_VIEW_EFFECT3D_TILE_CHANGE_TYPE = 0x677494155B3E7FA9ULL;

// Where an instance stands.
typedef struct HaylenGraphics3DPickSource3DPlacement {
    HaylenStruct header;
    bool placed;
    bool movable;
    HaylenMat4 transform;
    HaylenMat4 parent;
} HaylenGraphics3DPickSource3DPlacement;

// The id of the type of `HaylenGraphics3DPickSource3DPlacement`, the hash of `haylen.graphics3d.PickSource3D.Placement`.
static const uint64_t HAYLEN_GRAPHICS3D_PICK_SOURCE3D_PLACEMENT_TYPE = 0x3AA04A2CCC209498ULL;

// How a camera projects the world.
enum HaylenGraphics3DCameras3DProjection { HAYLEN_GRAPHICS3D_CAMERAS3D_PROJECTION_PERSPECTIVE = 0, HAYLEN_GRAPHICS3D_CAMERAS3D_PROJECTION_ORTHOGRAPHIC = 1 };

// The axis that keeps the field of view and the orthographic size while the shape of the view changes.
enum HaylenGraphics3DCameras3DFovAxis { HAYLEN_GRAPHICS3D_CAMERAS3D_FOV_AXIS_VERTICAL = 0, HAYLEN_GRAPHICS3D_CAMERAS3D_FOV_AXIS_HORIZONTAL = 1 };

// What a view holds before it draws.
enum HaylenGraphics3DCameras3DClear { HAYLEN_GRAPHICS3D_CAMERAS3D_CLEAR_COLOR = 0, HAYLEN_GRAPHICS3D_CAMERAS3D_CLEAR_IMAGE = 1, HAYLEN_GRAPHICS3D_CAMERAS3D_CLEAR_ENVIRONMENT = 2, HAYLEN_GRAPHICS3D_CAMERAS3D_CLEAR_DEPTH = 3, HAYLEN_GRAPHICS3D_CAMERAS3D_CLEAR_NONE = 4 };

// How a camera sees. A plugin starts from the options of `getDefaults` and changes what it needs.
typedef struct HaylenGraphics3DCameras3DOptions {
    HaylenStruct header;
    HaylenVec3 position;
    HaylenQuat rotation;
    uint32_t projection;
    float fieldOfView;
    uint32_t fovAxis;
    float orthographicSize;
    float nearPlane;
    float farPlane;
    float exposure;
    HaylenRect viewport;
    uint32_t layers;
    uint32_t clear;
    HaylenColor clearColor;
    HaylenHandle backgroundImage;
    HaylenString antialiasing;
    const HaylenString* effects;
    size_t effectsCount;
    HaylenString toneMapping;
} HaylenGraphics3DCameras3DOptions;

// The id of the type of `HaylenGraphics3DCameras3DOptions`, the hash of `haylen.graphics3d.Cameras3D.Options`.
static const uint64_t HAYLEN_GRAPHICS3D_CAMERAS3D_OPTIONS_TYPE = 0xE2F2F427DDF5821DULL;

// Where a ray meets a panel.
typedef struct HaylenGraphics3DGuiPanels3DHit {
    HaylenStruct header;
    bool hit;
    HaylenVec2 point;
} HaylenGraphics3DGuiPanels3DHit;

// The id of the type of `HaylenGraphics3DGuiPanels3DHit`, the hash of `haylen.graphics3d.GuiPanels3D.Hit`.
static const uint64_t HAYLEN_GRAPHICS3D_GUI_PANELS3D_HIT_TYPE = 0x9F9C2DE80CED5A46ULL;

// How light reaches a surface.
enum HaylenGraphics3DMaterials3DModel { HAYLEN_GRAPHICS3D_MATERIALS3D_MODEL_LIT = 0, HAYLEN_GRAPHICS3D_MATERIALS3D_MODEL_UNLIT = 1, HAYLEN_GRAPHICS3D_MATERIALS3D_MODEL_LAMBERT = 2, HAYLEN_GRAPHICS3D_MATERIALS3D_MODEL_BLINN_PHONG = 3, HAYLEN_GRAPHICS3D_MATERIALS3D_MODEL_TOON = 4, HAYLEN_GRAPHICS3D_MATERIALS3D_MODEL_HAIR = 5, HAYLEN_GRAPHICS3D_MATERIALS3D_MODEL_SHADOW_ONLY = 6, HAYLEN_GRAPHICS3D_MATERIALS3D_MODEL_NORMAL = 7, HAYLEN_GRAPHICS3D_MATERIALS3D_MODEL_DEPTH = 8, HAYLEN_GRAPHICS3D_MATERIALS3D_MODEL_DISTANCE = 9, HAYLEN_GRAPHICS3D_MATERIALS3D_MODEL_MATCAP = 10 };

// How the alpha of a surface draws, which also picks the queue it draws in.
enum HaylenGraphics3DMaterials3DAlphaMode { HAYLEN_GRAPHICS3D_MATERIALS3D_ALPHA_MODE_OPAQUE = 0, HAYLEN_GRAPHICS3D_MATERIALS3D_ALPHA_MODE_MASK = 1, HAYLEN_GRAPHICS3D_MATERIALS3D_ALPHA_MODE_HASHED = 2, HAYLEN_GRAPHICS3D_MATERIALS3D_ALPHA_MODE_BLEND = 3 };

// How a blended surface lays its light over what lies behind it.
enum HaylenGraphics3DMaterials3DBlend { HAYLEN_GRAPHICS3D_MATERIALS3D_BLEND_NORMAL = 0, HAYLEN_GRAPHICS3D_MATERIALS3D_BLEND_ADDITIVE = 1, HAYLEN_GRAPHICS3D_MATERIALS3D_BLEND_SUBTRACTIVE = 2, HAYLEN_GRAPHICS3D_MATERIALS3D_BLEND_MULTIPLY = 3, HAYLEN_GRAPHICS3D_MATERIALS3D_BLEND_PREMULTIPLIED = 4, HAYLEN_GRAPHICS3D_MATERIALS3D_BLEND_CUSTOM = 5 };

// What the width of the contour of a material counts.
enum HaylenGraphics3DMaterials3DContourUnit { HAYLEN_GRAPHICS3D_MATERIALS3D_CONTOUR_UNIT_METERS = 0, HAYLEN_GRAPHICS3D_MATERIALS3D_CONTOUR_UNIT_POINTS = 1 };

// Which depth that a view holds lets a point of a surface draw.
enum HaylenGraphics3DMaterials3DDepthTest { HAYLEN_GRAPHICS3D_MATERIALS3D_DEPTH_TEST_NEARER = 0, HAYLEN_GRAPHICS3D_MATERIALS3D_DEPTH_TEST_NEARER_OR_EQUAL = 1, HAYLEN_GRAPHICS3D_MATERIALS3D_DEPTH_TEST_EQUAL = 2, HAYLEN_GRAPHICS3D_MATERIALS3D_DEPTH_TEST_FARTHER = 3, HAYLEN_GRAPHICS3D_MATERIALS3D_DEPTH_TEST_FARTHER_OR_EQUAL = 4, HAYLEN_GRAPHICS3D_MATERIALS3D_DEPTH_TEST_NOT_EQUAL = 5, HAYLEN_GRAPHICS3D_MATERIALS3D_DEPTH_TEST_ALWAYS = 6, HAYLEN_GRAPHICS3D_MATERIALS3D_DEPTH_TEST_NEVER = 7 };

// The factors and operations that a material of the blend `custom` blends by, on the light of the surface multiplied by its alpha. A material holds no blend color, so it refuses the two factors of the blend color.
typedef struct HaylenGraphics3DMaterials3DBlendEquation {
    HaylenStruct header;
    uint32_t colorOperation;
    uint32_t sourceColor;
    uint32_t destinationColor;
    uint32_t alphaOperation;
    uint32_t sourceAlpha;
    uint32_t destinationAlpha;
} HaylenGraphics3DMaterials3DBlendEquation;

// The id of the type of `HaylenGraphics3DMaterials3DBlendEquation`, the hash of `haylen.graphics3d.Materials3D.BlendEquation`.
static const uint64_t HAYLEN_GRAPHICS3D_MATERIALS3D_BLEND_EQUATION_TYPE = 0xF8E5E999F5194ADCULL;

// The channels of the image of a view that a surface writes.
typedef struct HaylenGraphics3DMaterials3DColorWrite {
    HaylenStruct header;
    bool red;
    bool green;
    bool blue;
    bool alpha;
} HaylenGraphics3DMaterials3DColorWrite;

// The id of the type of `HaylenGraphics3DMaterials3DColorWrite`, the hash of `haylen.graphics3d.Materials3D.ColorWrite`.
static const uint64_t HAYLEN_GRAPHICS3D_MATERIALS3D_COLOR_WRITE_TYPE = 0xAF7E7665A1DCE099ULL;

// The stencil test of the faces of one side of a surface, which compares the reference of the surface with the stencil of the pixel, and what it does to the stencil.
typedef struct HaylenGraphics3DMaterials3DStencilFace {
    HaylenStruct header;
    uint32_t compare;
    uint32_t fail;
    uint32_t depthFail;
    uint32_t pass;
} HaylenGraphics3DMaterials3DStencilFace;

// The id of the type of `HaylenGraphics3DMaterials3DStencilFace`, the hash of `haylen.graphics3d.Materials3D.StencilFace`.
static const uint64_t HAYLEN_GRAPHICS3D_MATERIALS3D_STENCIL_FACE_TYPE = 0x23B8125D780F0D3CULL;

// The stencil that a surface tests and writes in its views, a number from 0 to 255 beside the depth of each pixel, which is 0 as a view begins.
typedef struct HaylenGraphics3DMaterials3DStencil {
    HaylenStruct header;
    bool enabled;
    HaylenGraphics3DMaterials3DStencilFace front;
    HaylenGraphics3DMaterials3DStencilFace back;
    bool separatesBack;
    uint32_t reference;
    uint32_t readMask;
    uint32_t writeMask;
} HaylenGraphics3DMaterials3DStencil;

// The id of the type of `HaylenGraphics3DMaterials3DStencil`, the hash of `haylen.graphics3d.Materials3D.Stencil`.
static const uint64_t HAYLEN_GRAPHICS3D_MATERIALS3D_STENCIL_TYPE = 0x49EBF510E8CAD8C5ULL;

// A texture of the standard surface and how it reads the texture coordinates of the mesh. A struct of zeros is no texture.
typedef struct HaylenGraphics3DMaterials3DTextureSlot {
    HaylenStruct header;
    HaylenHandle texture;
    uint32_t texCoord;
    HaylenVec2 offset;
    float rotation;
    HaylenVec2 scale;
} HaylenGraphics3DMaterials3DTextureSlot;

// The id of the type of `HaylenGraphics3DMaterials3DTextureSlot`, the hash of `haylen.graphics3d.Materials3D.TextureSlot`.
static const uint64_t HAYLEN_GRAPHICS3D_MATERIALS3D_TEXTURE_SLOT_TYPE = 0xFFF4FDC13B3484CAULL;

// How a material draws. A struct of zeros is a black material that writes no color, so a plugin starts from the options of `getDefaults` and changes what it needs.
typedef struct HaylenGraphics3DMaterials3DOptions {
    HaylenStruct header;
    HaylenBytes shader;
    uint32_t model;
    HaylenColor baseColor;
    HaylenGraphics3DMaterials3DTextureSlot baseColorTexture;
    float metallic;
    float roughness;
    HaylenGraphics3DMaterials3DTextureSlot metallicRoughnessTexture;
    HaylenGraphics3DMaterials3DTextureSlot normalTexture;
    float normalScale;
    HaylenGraphics3DMaterials3DTextureSlot occlusionTexture;
    float occlusionStrength;
    HaylenColor emissiveColor;
    HaylenGraphics3DMaterials3DTextureSlot emissiveTexture;
    float emissiveStrength;
    uint32_t alphaMode;
    float alphaCutoff;
    bool doubleSided;
    bool singlePass;
    uint32_t blend;
    HaylenGraphics3DMaterials3DBlendEquation blendEquation;
    uint32_t depthTest;
    float depthBias;
    float depthBiasSlope;
    HaylenGraphics3DMaterials3DColorWrite colorWrite;
    HaylenGraphics3DMaterials3DStencil stencil;
    int32_t renderOrder;
    int32_t shells;
    const HaylenString* tags;
    size_t tagsCount;
    bool flatShading;
    bool dither;
    bool reactive;
    float contourWidth;
    uint32_t contourUnit;
    HaylenColor contourColor;
    float wireframeWidth;
    HaylenColor wireframeColor;
    bool wireframeOnly;
    HaylenHandle matcapTexture;
} HaylenGraphics3DMaterials3DOptions;

// The id of the type of `HaylenGraphics3DMaterials3DOptions`, the hash of `haylen.graphics3d.Materials3D.Options`.
static const uint64_t HAYLEN_GRAPHICS3D_MATERIALS3D_OPTIONS_TYPE = 0xB13D89E1E850C96BULL;

// What a list of values tells of each vertex.
enum HaylenGraphics3DMeshes3DSemantic { HAYLEN_GRAPHICS3D_MESHES3D_SEMANTIC_POSITION = 0, HAYLEN_GRAPHICS3D_MESHES3D_SEMANTIC_NORMAL = 1, HAYLEN_GRAPHICS3D_MESHES3D_SEMANTIC_TANGENT = 2, HAYLEN_GRAPHICS3D_MESHES3D_SEMANTIC_UV0 = 3, HAYLEN_GRAPHICS3D_MESHES3D_SEMANTIC_UV1 = 4, HAYLEN_GRAPHICS3D_MESHES3D_SEMANTIC_COLOR = 5, HAYLEN_GRAPHICS3D_MESHES3D_SEMANTIC_JOINTS = 6, HAYLEN_GRAPHICS3D_MESHES3D_SEMANTIC_WEIGHTS = 7, HAYLEN_GRAPHICS3D_MESHES3D_SEMANTIC_BARYCENTRIC = 8 };

// How the numbers of a value lie in memory.
enum HaylenGraphics3DMeshes3DFormat { HAYLEN_GRAPHICS3D_MESHES3D_FORMAT_FULL = 0, HAYLEN_GRAPHICS3D_MESHES3D_FORMAT_HALF = 1, HAYLEN_GRAPHICS3D_MESHES3D_FORMAT_SHORT = 2, HAYLEN_GRAPHICS3D_MESHES3D_FORMAT_BYTE = 3, HAYLEN_GRAPHICS3D_MESHES3D_FORMAT_PACKED = 4, HAYLEN_GRAPHICS3D_MESHES3D_FORMAT_OCTAHEDRAL = 5 };

// How the GPU keeps the vertices.
enum HaylenGraphics3DMeshes3DLayout { HAYLEN_GRAPHICS3D_MESHES3D_LAYOUT_INTERLEAVED = 0, HAYLEN_GRAPHICS3D_MESHES3D_LAYOUT_SEPARATE_POSITIONS = 1 };

// How a merge ended.
enum HaylenGraphics3DMeshes3DOutcome { HAYLEN_GRAPHICS3D_MESHES3D_OUTCOME_COMPLETED = 0, HAYLEN_GRAPHICS3D_MESHES3D_OUTCOME_FAILED = 1 };

// The values of one kind for every vertex.
typedef struct HaylenGraphics3DMeshes3DAttribute {
    HaylenStruct header;
    uint32_t semantic;
    uint32_t format;
    HaylenBytes values;
    uint32_t offset;
    uint32_t stride;
} HaylenGraphics3DMeshes3DAttribute;

// The id of the type of `HaylenGraphics3DMeshes3DAttribute`, the hash of `haylen.graphics3d.Meshes3D.Attribute`.
static const uint64_t HAYLEN_GRAPHICS3D_MESHES3D_ATTRIBUTE_TYPE = 0xD77366152D2BD68AULL;

// A range of triangles that draws with one material.
typedef struct HaylenGraphics3DMeshes3DSubmesh {
    HaylenStruct header;
    uint32_t level;
    uint32_t firstIndex;
    uint32_t indexCount;
    uint32_t material;
} HaylenGraphics3DMeshes3DSubmesh;

// The id of the type of `HaylenGraphics3DMeshes3DSubmesh`, the hash of `haylen.graphics3d.Meshes3D.Submesh`.
static const uint64_t HAYLEN_GRAPHICS3D_MESHES3D_SUBMESH_TYPE = 0x5D7874CD75242391ULL;

// A shape that the mesh blends toward by a weight, as offsets of its vertices, three numbers for each vertex.
typedef struct HaylenGraphics3DMeshes3DMorphTarget {
    HaylenStruct header;
    HaylenString name;
    const float* positions;
    size_t positionsCount;
    const float* normals;
    size_t normalsCount;
    const float* tangents;
    size_t tangentsCount;
} HaylenGraphics3DMeshes3DMorphTarget;

// The id of the type of `HaylenGraphics3DMeshes3DMorphTarget`, the hash of `haylen.graphics3d.Meshes3D.MorphTarget`.
static const uint64_t HAYLEN_GRAPHICS3D_MESHES3D_MORPH_TARGET_TYPE = 0xF2444A75935348F1ULL;

// What a mesh is made of and how it changes. A struct with vertices alone makes a mesh of triangles with one material that stays as it is.
typedef struct HaylenGraphics3DMeshes3DOptions {
    HaylenStruct header;
    uint32_t vertexCount;
    const HaylenGraphics3DMeshes3DAttribute* attributes;
    size_t attributesCount;
    uint32_t indexType;
    HaylenBytes indices;
    const HaylenGraphics3DMeshes3DSubmesh* submeshes;
    size_t submeshesCount;
    const float* screenSizes;
    size_t screenSizesCount;
    const HaylenGraphics3DMeshes3DMorphTarget* morphTargets;
    size_t morphTargetsCount;
    bool generateNormals;
    float smoothingAngle;
    bool generateTangents;
    bool dynamic;
    bool pickable;
    bool keepData;
    bool motion;
    bool shadowVolume;
    uint32_t layout;
    bool setsBounds;
    HaylenBox3D bounds;
    bool discardContent;
    HaylenString label;
} HaylenGraphics3DMeshes3DOptions;

// The id of the type of `HaylenGraphics3DMeshes3DOptions`, the hash of `haylen.graphics3d.Meshes3D.Options`.
static const uint64_t HAYLEN_GRAPHICS3D_MESHES3D_OPTIONS_TYPE = 0x61820EE2C202C970ULL;

// What a mesh is now.
typedef struct HaylenGraphics3DMeshes3DDescription {
    HaylenStruct header;
    uint32_t vertexCount;
    uint32_t indexCount;
    uint32_t submeshes;
    uint32_t levels;
    uint32_t morphTargets;
    HaylenBox3D bounds;
    bool dynamic;
    bool skinned;
} HaylenGraphics3DMeshes3DDescription;

// The id of the type of `HaylenGraphics3DMeshes3DDescription`, the hash of `haylen.graphics3d.Meshes3D.Description`.
static const uint64_t HAYLEN_GRAPHICS3D_MESHES3D_DESCRIPTION_TYPE = 0x03E27A4F6F4726A0ULL;

// A mesh that a merge places. Several parts may name one mesh, such as the blocks of a wall.
typedef struct HaylenGraphics3DMeshes3DMergePart {
    HaylenStruct header;
    HaylenHandle mesh;
    HaylenMat4 transform;
    const uint32_t* slots;
    size_t slotsCount;
} HaylenGraphics3DMeshes3DMergePart;

// The id of the type of `HaylenGraphics3DMeshes3DMergePart`, the hash of `haylen.graphics3d.Meshes3D.MergePart`.
static const uint64_t HAYLEN_GRAPHICS3D_MESHES3D_MERGE_PART_TYPE = 0xE7FF7D07E75EB147ULL;

// What a merge does with the triangles of its parts and how it makes the mesh. A struct of zeros joins the parts and changes nothing else. The steps run in the order of the fields: the weld, the simplification and the levels of detail.
typedef struct HaylenGraphics3DMeshes3DMergeOptions {
    HaylenStruct header;
    bool weld;
    float weldTolerance;
    float attributeTolerance;
    float ratio;
    float maxError;
    bool absoluteError;
    bool lockBorder;
    uint32_t levels;
    float levelRatio;
    float levelMaxError;
    float screenSize;
    bool pickable;
    bool keepData;
    bool shadowVolume;
    uint32_t layout;
    bool discardContent;
    HaylenString label;
} HaylenGraphics3DMeshes3DMergeOptions;

// The id of the type of `HaylenGraphics3DMeshes3DMergeOptions`, the hash of `haylen.graphics3d.Meshes3D.MergeOptions`.
static const uint64_t HAYLEN_GRAPHICS3D_MESHES3D_MERGE_OPTIONS_TYPE = 0xCB3AF787E2ED8320ULL;

// How a merge ended.
typedef struct HaylenGraphics3DMeshes3DMerged {
    HaylenStruct header;
    uint32_t outcome;
    HaylenHandle mesh;
    float reachedError;
    HaylenString message;
} HaylenGraphics3DMeshes3DMerged;

// The id of the type of `HaylenGraphics3DMeshes3DMerged`, the hash of `haylen.graphics3d.Meshes3D.Merged`.
static const uint64_t HAYLEN_GRAPHICS3D_MESHES3D_MERGED_TYPE = 0xD4A6D29D8003B1BEULL;

// How a decode ended.
enum HaylenGraphics3DModels3DOutcome { HAYLEN_GRAPHICS3D_MODELS3D_OUTCOME_COMPLETED = 0, HAYLEN_GRAPHICS3D_MODELS3D_OUTCOME_FAILED = 1 };

// A node of a model that `create` makes, whose struct of zeros holds nothing at the root.
typedef struct HaylenGraphics3DModels3DNode {
    HaylenStruct header;
    HaylenString name;
    bool setsParent;
    uint32_t parent;
    HaylenVec3 position;
    HaylenQuat rotation;
    HaylenVec3 scale;
    HaylenHandle mesh;
    const HaylenHandle* materials;
    size_t materialsCount;
} HaylenGraphics3DModels3DNode;

// The id of the type of `HaylenGraphics3DModels3DNode`, the hash of `haylen.graphics3d.Models3D.Node`.
static const uint64_t HAYLEN_GRAPHICS3D_MODELS3D_NODE_TYPE = 0x1A1C3020A3588087ULL;

// The model that `create` makes.
typedef struct HaylenGraphics3DModels3DOptions {
    HaylenStruct header;
    HaylenString name;
    const HaylenGraphics3DModels3DNode* nodes;
    size_t nodesCount;
} HaylenGraphics3DModels3DOptions;

// The id of the type of `HaylenGraphics3DModels3DOptions`, the hash of `haylen.graphics3d.Models3D.Options`.
static const uint64_t HAYLEN_GRAPHICS3D_MODELS3D_OPTIONS_TYPE = 0x55DDC7D4F7FF9213ULL;

// The most that a glTF file may ask the load to hold, so a file of somebody else never fills the memory. A limit of 0 is the one that the asset type `model3d` has without options.
typedef struct HaylenGraphics3DModels3DLimits {
    HaylenStruct header;
    uint64_t maxJsonBytes;
    uint64_t maxJsonDepth;
    uint64_t maxNodeDepth;
    uint64_t maxJointSets;
    uint64_t maxBufferBytes;
    uint64_t maxValueBytes;
    uint64_t maxDataUriBytes;
    uint64_t maxImageBytes;
    uint64_t maxAudioBytes;
    uint64_t maxLightProfileBytes;
    uint64_t maxShaderBytes;
    uint64_t maxFileBytes;
    uint64_t maxObjects;
} HaylenGraphics3DModels3DLimits;

// The id of the type of `HaylenGraphics3DModels3DLimits`, the hash of `haylen.graphics3d.Models3D.Limits`.
static const uint64_t HAYLEN_GRAPHICS3D_MODELS3D_LIMITS_TYPE = 0xBDA788DFA2A55463ULL;

// How `decode` reads a glTF file. A struct of zeros reads it as the asset type `model3d` does.
typedef struct HaylenGraphics3DModels3DDecodeOptions {
    HaylenStruct header;
    HaylenString name;
    bool keepData;
    bool mergeStatic;
    HaylenGraphics3DModels3DLimits limits;
} HaylenGraphics3DModels3DDecodeOptions;

// The id of the type of `HaylenGraphics3DModels3DDecodeOptions`, the hash of `haylen.graphics3d.Models3D.DecodeOptions`.
static const uint64_t HAYLEN_GRAPHICS3D_MODELS3D_DECODE_OPTIONS_TYPE = 0x6A8068CBD6E0E319ULL;

// How a decode ended.
typedef struct HaylenGraphics3DModels3DDecoded {
    HaylenStruct header;
    uint32_t outcome;
    HaylenHandle model;
    HaylenString message;
} HaylenGraphics3DModels3DDecoded;

// The id of the type of `HaylenGraphics3DModels3DDecoded`, the hash of `haylen.graphics3d.Models3D.Decoded`.
static const uint64_t HAYLEN_GRAPHICS3D_MODELS3D_DECODED_TYPE = 0x9777732CEA7A757FULL;

// What a model holds.
typedef struct HaylenGraphics3DModels3DDescription {
    HaylenStruct header;
    uint32_t meshes;
    uint32_t materials;
    uint32_t textures;
    uint32_t nodes;
    uint32_t clips;
    bool skinned;
    HaylenBox3D bounds;
} HaylenGraphics3DModels3DDescription;

// The id of the type of `HaylenGraphics3DModels3DDescription`, the hash of `haylen.graphics3d.Models3D.Description`.
static const uint64_t HAYLEN_GRAPHICS3D_MODELS3D_DESCRIPTION_TYPE = 0xCEE0FC54F7B52B0BULL;

// Where a pass draws in the frame of a view.
enum HaylenGraphics3DPasses3DPoint { HAYLEN_GRAPHICS3D_PASSES3D_POINT_SURFACES = 0, HAYLEN_GRAPHICS3D_PASSES3D_POINT_OVERLAY = 1 };

// How a pass draws.
typedef struct HaylenGraphics3DPasses3DOptions {
    HaylenStruct header;
    HaylenHandle material;
    uint32_t point;
    uint32_t layers;
    const HaylenString* tags;
    size_t tagsCount;
} HaylenGraphics3DPasses3DOptions;

// The id of the type of `HaylenGraphics3DPasses3DOptions`, the hash of `haylen.graphics3d.Passes3D.Options`.
static const uint64_t HAYLEN_GRAPHICS3D_PASSES3D_OPTIONS_TYPE = 0x6432C993B0538468ULL;

// Where an effect runs in the post chain of a view.
enum HaylenGraphics3DPostEffects3DStage { HAYLEN_GRAPHICS3D_POST_EFFECTS3D_STAGE_SCENE = 0, HAYLEN_GRAPHICS3D_POST_EFFECTS3D_STAGE_LENS = 1, HAYLEN_GRAPHICS3D_POST_EFFECTS3D_STAGE_DISPLAY = 2, HAYLEN_GRAPHICS3D_POST_EFFECTS3D_STAGE_OUTPUT = 3 };

// A pass of an effect, which reads the image of the pass before it, the first one the image of the view, while the last one draws the result at the size of the view.
typedef struct HaylenGraphics3DPostEffects3DPass {
    HaylenStruct header;
    const HaylenString* features;
    size_t featuresCount;
    uint32_t scale;
} HaylenGraphics3DPostEffects3DPass;

// The id of the type of `HaylenGraphics3DPostEffects3DPass`, the hash of `haylen.graphics3d.PostEffects3D.Pass`.
static const uint64_t HAYLEN_GRAPHICS3D_POST_EFFECTS3D_PASS_TYPE = 0x2C3313DD182C0A0CULL;

// How an effect runs.
typedef struct HaylenGraphics3DPostEffects3DOptions {
    HaylenStruct header;
    HaylenBytes shader;
    uint32_t stage;
    const HaylenGraphics3DPostEffects3DPass* passes;
    size_t passesCount;
} HaylenGraphics3DPostEffects3DOptions;

// The id of the type of `HaylenGraphics3DPostEffects3DOptions`, the hash of `haylen.graphics3d.PostEffects3D.Options`.
static const uint64_t HAYLEN_GRAPHICS3D_POST_EFFECTS3D_OPTIONS_TYPE = 0xD2932D517D5BB3C1ULL;

// Where a light shines from.
enum HaylenGraphics3DRenderWorlds3DLightType { HAYLEN_GRAPHICS3D_RENDER_WORLDS3D_LIGHT_TYPE_DIRECTIONAL = 0, HAYLEN_GRAPHICS3D_RENDER_WORLDS3D_LIGHT_TYPE_POINT = 1, HAYLEN_GRAPHICS3D_RENDER_WORLDS3D_LIGHT_TYPE_SPOT = 2, HAYLEN_GRAPHICS3D_RENDER_WORLDS3D_LIGHT_TYPE_AMBIENT = 3, HAYLEN_GRAPHICS3D_RENDER_WORLDS3D_LIGHT_TYPE_HEMISPHERE = 4, HAYLEN_GRAPHICS3D_RENDER_WORLDS3D_LIGHT_TYPE_RECTANGLE = 5, HAYLEN_GRAPHICS3D_RENDER_WORLDS3D_LIGHT_TYPE_DISK = 6 };

// What the intensity of a light counts.
enum HaylenGraphics3DRenderWorlds3DIntensityUnit { HAYLEN_GRAPHICS3D_RENDER_WORLDS3D_INTENSITY_UNIT_STANDARD = 0, HAYLEN_GRAPHICS3D_RENDER_WORLDS3D_INTENSITY_UNIT_LUMENS = 1 };

// How the edges of shadows soften.
enum HaylenGraphics3DRenderWorlds3DShadowFilter { HAYLEN_GRAPHICS3D_RENDER_WORLDS3D_SHADOW_FILTER_AUTOMATIC = 0, HAYLEN_GRAPHICS3D_RENDER_WORLDS3D_SHADOW_FILTER_PCF = 1, HAYLEN_GRAPHICS3D_RENDER_WORLDS3D_SHADOW_FILTER_PCSS = 2, HAYLEN_GRAPHICS3D_RENDER_WORLDS3D_SHADOW_FILTER_VSM = 3, HAYLEN_GRAPHICS3D_RENDER_WORLDS3D_SHADOW_FILTER_EVSM = 4 };

// How a light casts shadows.
enum HaylenGraphics3DRenderWorlds3DShadowMethod { HAYLEN_GRAPHICS3D_RENDER_WORLDS3D_SHADOW_METHOD_MAP = 0, HAYLEN_GRAPHICS3D_RENDER_WORLDS3D_SHADOW_METHOD_VOLUME = 1, HAYLEN_GRAPHICS3D_RENDER_WORLDS3D_SHADOW_METHOD_PLANAR = 2 };

// The body that a directional light shows as in a sky.
enum HaylenGraphics3DRenderWorlds3DSkyBody { HAYLEN_GRAPHICS3D_RENDER_WORLDS3D_SKY_BODY_AUTO = 0, HAYLEN_GRAPHICS3D_RENDER_WORLDS3D_SKY_BODY_SUN = 1, HAYLEN_GRAPHICS3D_RENDER_WORLDS3D_SKY_BODY_MOON = 2, HAYLEN_GRAPHICS3D_RENDER_WORLDS3D_SKY_BODY_NONE = 3 };

// The channel of the baked shadow masks that holds the shadows of a light.
enum HaylenGraphics3DRenderWorlds3DShadowMask { HAYLEN_GRAPHICS3D_RENDER_WORLDS3D_SHADOW_MASK_NONE = 0, HAYLEN_GRAPHICS3D_RENDER_WORLDS3D_SHADOW_MASK_RED = 1, HAYLEN_GRAPHICS3D_RENDER_WORLDS3D_SHADOW_MASK_GREEN = 2, HAYLEN_GRAPHICS3D_RENDER_WORLDS3D_SHADOW_MASK_BLUE = 3, HAYLEN_GRAPHICS3D_RENDER_WORLDS3D_SHADOW_MASK_ALPHA = 4 };

// How a world starts. A struct of zeros is a world around the origin.
typedef struct HaylenGraphics3DRenderWorlds3DWorldOptions {
    HaylenStruct header;
    HaylenDVec3 origin;
} HaylenGraphics3DRenderWorlds3DWorldOptions;

// The id of the type of `HaylenGraphics3DRenderWorlds3DWorldOptions`, the hash of `haylen.graphics3d.RenderWorlds3D.WorldOptions`.
static const uint64_t HAYLEN_GRAPHICS3D_RENDER_WORLDS3D_WORLD_OPTIONS_TYPE = 0x5DD55E4B9AE7A65CULL;

// A line of one width around the silhouette of an instance, such as the mark of a picked object.
typedef struct HaylenGraphics3DRenderWorlds3DOutline {
    HaylenStruct header;
    bool enabled;
    HaylenColor color;
    float width;
    float hiddenOpacity;
    bool setsHiddenColor;
    HaylenColor hiddenColor;
    float glow;
    float pulse;
} HaylenGraphics3DRenderWorlds3DOutline;

// The id of the type of `HaylenGraphics3DRenderWorlds3DOutline`, the hash of `haylen.graphics3d.RenderWorlds3D.Outline`.
static const uint64_t HAYLEN_GRAPHICS3D_RENDER_WORLDS3D_OUTLINE_TYPE = 0x4BEB14B4ABA5F3F0ULL;

// How an instance draws. A plugin starts from the options of `getDefaults` and changes what it needs.
typedef struct HaylenGraphics3DRenderWorlds3DOptions {
    HaylenStruct header;
    const HaylenHandle* materials;
    size_t materialsCount;
    HaylenColor tint;
    HaylenVec4 customData;
    const float* attributes;
    size_t attributesCount;
    HaylenVec4 lightMapPlace;
    uint32_t layers;
    uint32_t stencil;
    bool castsShadows;
    bool receivesShadows;
    bool shadowOnly;
    bool visible;
    float minDistance;
    float maxDistance;
    float lodBias;
    bool setsSortPoint;
    HaylenVec3 sortPoint;
    bool culled;
    HaylenGraphics3DRenderWorlds3DOutline outline;
    bool dualQuaternions;
} HaylenGraphics3DRenderWorlds3DOptions;

// The id of the type of `HaylenGraphics3DRenderWorlds3DOptions`, the hash of `haylen.graphics3d.RenderWorlds3D.Options`.
static const uint64_t HAYLEN_GRAPHICS3D_RENDER_WORLDS3D_OPTIONS_TYPE = 0x7AD067EB9949E0F0ULL;

// What each copy of an instance has of its own beside its transform, each one a list for every copy or nothing.
typedef struct HaylenGraphics3DRenderWorlds3DCopies {
    HaylenStruct header;
    varn_dataview* tints;
    varn_dataview* customData;
    varn_dataview* attributes;
    varn_dataview* lightMapPlaces;
    varn_dataview* visible;
} HaylenGraphics3DRenderWorlds3DCopies;

// The id of the type of `HaylenGraphics3DRenderWorlds3DCopies`, the hash of `haylen.graphics3d.RenderWorlds3D.Copies`.
static const uint64_t HAYLEN_GRAPHICS3D_RENDER_WORLDS3D_COPIES_TYPE = 0x976BD8DA2F4DE833ULL;

// A light of a render world. A plugin starts from the light of `getDefaultLight` and changes what it needs. A light with a measured profile is the component `light3d` of a node in the tree of the world.
typedef struct HaylenGraphics3DRenderWorlds3DLight {
    HaylenStruct header;
    uint32_t type;
    HaylenColor color;
    HaylenColor groundColor;
    float temperature;
    float intensity;
    uint32_t intensityUnit;
    float specular;
    float fogIntensity;
    uint32_t layers;
    HaylenVec3 position;
    HaylenVec3 direction;
    float range;
    float maxDistance;
    float fadeDistance;
    float innerConeAngle;
    float outerConeAngle;
    HaylenVec2 size;
    HaylenVec3 widthAxis;
    HaylenHandle profile;
    HaylenHandle cookie;
    bool castsShadows;
    uint32_t shadowMethod;
    HaylenVec3 shadowPlaneNormal;
    float shadowPlaneDistance;
    uint32_t shadowMapSize;
    uint32_t shadowCascades;
    float shadowDistance;
    float shadowCascadeSplit;
    float shadowCascadeBlend;
    float shadowDistanceFade;
    float shadowBias;
    float shadowNormalBias;
    uint32_t shadowFilter;
    float sourceRadius;
    float sourceAngle;
    uint32_t skyBody;
    float shadowBlur;
    float shadowLeakReduction;
    float shadowIntensity;
    uint32_t shadowMask;
    bool contactShadows;
    bool lensFlare;
    bool lightShafts;
    bool visible;
} HaylenGraphics3DRenderWorlds3DLight;

// The id of the type of `HaylenGraphics3DRenderWorlds3DLight`, the hash of `haylen.graphics3d.RenderWorlds3D.Light`.
static const uint64_t HAYLEN_GRAPHICS3D_RENDER_WORLDS3D_LIGHT_TYPE = 0xF36389E10B0C94E2ULL;

// The light that the grids of light probes give a point.
typedef struct HaylenGraphics3DRenderWorlds3DLightSample {
    HaylenStruct header;
    HaylenVec3 illuminance;
    float share;
    bool complete;
} HaylenGraphics3DRenderWorlds3DLightSample;

// The id of the type of `HaylenGraphics3DRenderWorlds3DLightSample`, the hash of `haylen.graphics3d.RenderWorlds3D.LightSample`.
static const uint64_t HAYLEN_GRAPHICS3D_RENDER_WORLDS3D_LIGHT_SAMPLE_TYPE = 0xD2DB625F51CDD838ULL;

// Where a view draws. A struct of zeros draws into the screen, or into the capture that is open.
typedef struct HaylenGraphics3DViews3DOptions {
    HaylenStruct header;
    HaylenHandle target;
    HaylenColor clear;
    int32_t order;
    HaylenHandle without;
    bool feedsWorld;
} HaylenGraphics3DViews3DOptions;

// The id of the type of `HaylenGraphics3DViews3DOptions`, the hash of `haylen.graphics3d.Views3D.Options`.
static const uint64_t HAYLEN_GRAPHICS3D_VIEWS3D_OPTIONS_TYPE = 0x863EDAE3E1063287ULL;

// A way of a plugin to smooth the edges of the 3D views whose cameras name it, after a view drew its light and before its exposure, its effects and its output read it, as the built-in methods `temporal`, `fxaa` and `smaa` do, such as an upscaler of a maker of GPUs that gathers the samples of many frames. The method records its work through the native scopes of `haylen.gpu.NativeInterop` between the passes of the view, reading and writing the images that the frame names by their ids. Every function runs on the frame thread, and a function that fails ends the frame as a draw that fails does.
typedef struct HaylenGraphics3DAntialiasing3DTable {
    // Returns what the method reads of a view, which the renderer asks once when the method is added.
    HaylenResult (*getNeeds)(void* self, HaylenGraphics3DAntialiasing3DNeeds* result, HaylenError* error);
    // Returns the offset of the samples of a view in a frame, in pixels right and down, within half a pixel of the center.
    // The pointer may be null. The samples of the view stand at the center of each pixel in every frame.
    HaylenResult (*getJitter)(void* self, uint64_t frame, float enlargement, HaylenVec2* result, HaylenError* error);
    // Smooths the light of the view between the passes of its frame and returns the images that hold the result.
    HaylenResult (*render)(void* self, const HaylenGraphics3DAntialiasing3DFrame* frame, HaylenGraphics3DAntialiasing3DResult* result, HaylenError* error);
} HaylenGraphics3DAntialiasing3DTable;

// One run of a node of a behavior graph, through which its operation reads the inputs, writes the outputs and activates the flows, each by its place among the sockets of its kind that the operation declared. It stays valid for the call alone.
typedef struct HaylenGraphics3DBehaviorCall3DTable {
    // Returns the value of an input.
    HaylenResult (*getInput)(void* self, uint32_t input, HaylenGraphics3DBehaviorCall3DValue* result, HaylenError* error);
    // Writes an output, which the nodes that take it read from then on.
    HaylenResult (*setOutput)(void* self, uint32_t output, const HaylenGraphics3DBehaviorCall3DValue* value, HaylenError* error);
    // Activates an output flow once the call returns. Several flows run in the order of their calls, each to its end before the next one.
    HaylenResult (*follow)(void* self, uint32_t flow, HaylenError* error);
    // Runs the node again with a step once every flow that the call activated ended, such as for the next round of a loop.
    HaylenResult (*resume)(void* self, uint32_t step, HaylenError* error);
    // Activates an output flow after a time.
    HaylenResult (*delay)(void* self, uint32_t flow, double seconds, bool* result, HaylenError* error);
    // Forgets the flows of the node that wait for their time.
    void (*cancelDelays)(void* self);
    // Returns a number that the graph keeps for the node between its runs.
    HaylenResult (*getState)(void* self, uint32_t index, int64_t* result, HaylenError* error);
    // Sets a number that the graph keeps for the node.
    HaylenResult (*setState)(void* self, uint32_t index, int64_t value, HaylenError* error);
    // Reads a property of the model by its pointer in the object model of the file.
    HaylenResult (*getProperty)(void* self, HaylenString pointer, HaylenGraphics3DBehaviorCall3DValue* result, HaylenError* error);
    // Sets a property of the model and ends the motion that the graph gives it. Fails with `invalid` for a property that only the engine sets and for a value of another type.
    HaylenResult (*setProperty)(void* self, HaylenString pointer, const HaylenGraphics3DBehaviorCall3DValue* value, HaylenError* error);
    // Returns the seconds that the graph ran.
    double (*getTime)(void* self);
} HaylenGraphics3DBehaviorCall3DTable;

// An operation of the nodes of behavior graphs that a glTF extension defines, such as one that spawns an enemy. The engine asks it once for each node of a graph that names it, and every copy of the model that runs the graph shares the answer, so what a node remembers lives in the numbers that the graph keeps for it.
typedef struct HaylenGraphics3DBehaviorOperation3DTable {
    // Declares the sockets of a node, in the order that the operation names them by when it runs. A node whose file declares other sockets for the operation does nothing. Fails with `invalid` for a configuration that breaks the rules of the operation, which stops the graph with the sentence, and with `unsupported` for one that the operation does not know, whose node does nothing.
    HaylenResult (*create)(void* self, HaylenSink sockets, const HaylenGraphics3DBehaviorOperation3DOptions* options, HaylenGraphics3DBehaviorOperation3DNode* result, HaylenError* error);
    // Writes the outputs of a node without entries and without a trigger from its inputs, whenever the graph reads them after something changed.
    // The pointer may be null. A call then fails with `HAYLEN_RESULT_UNSUPPORTED`: "The operation computes no outputs of a node without entries and without a trigger."
    HaylenResult (*evaluate)(void* self, uint64_t node, HaylenObject call, HaylenError* error);
    // Runs a node that a flow or its trigger activates.
    // The pointer may be null. A call then fails with `HAYLEN_RESULT_UNSUPPORTED`: "The operation runs no node that a flow or a trigger activates."
    HaylenResult (*activate)(void* self, uint64_t node, HaylenObject call, const HaylenGraphics3DBehaviorOperation3DActivation* activation, HaylenError* error);
    // Lets go of a node once no graph runs it.
    // The pointer may be null. A call then does nothing.
    void (*destroy)(void* self, uint64_t node);
} HaylenGraphics3DBehaviorOperation3DTable;

// A kind of camera control of a plugin, which makes one control for each camera that an app moves with it. Every function runs on the frame thread, and a function that fails reaches the caller of the control as an error.
typedef struct HaylenGraphics3DCameraControl3DTable {
    // Makes a control for a camera. Fails with `invalid` for settings that the kind does not take.
    HaylenResult (*create)(void* self, const HaylenGraphics3DCameraControl3DPose* pose, const HaylenGraphics3DCameraControl3DOptions* options, uint64_t* result, HaylenError* error);
    // Takes a new place and turn of the camera of a control as its own, such as after the app placed the camera.
    HaylenResult (*attach)(void* self, uint64_t control, const HaylenGraphics3DCameraControl3DPose* pose, HaylenError* error);
    // Moves the points of the world that a control keeps, such as its position, to an origin moved by the offset, so each one becomes smaller by it, as the origin of a tree of 3D nodes moves.
    HaylenResult (*shiftOrigin)(void* self, uint64_t control, HaylenDVec3 offset, HaylenError* error);
    // Moves the camera of a control by the input of the frame.
    HaylenResult (*update)(void* self, uint64_t control, const HaylenGraphics3DCameraControl3DPose* pose, const HaylenGraphics3DCameraControl3DInput* input, float deltaTime, HaylenGraphics3DCameraControl3DPose* result, HaylenError* error);
    // Lets go of a control that its app no longer holds.
    // The pointer may be null. A call then does nothing.
    void (*destroy)(void* self, uint64_t control);
} HaylenGraphics3DCameraControl3DTable;

// The images of its own that an effect or an antialiasing of a plugin draws into for the view of a frame, which the renderer keeps for the view from frame to frame, as it keeps those of the built-in effects. The effect asks for each one in every frame that uses it. An image that it stopped asking for, such as once the camera names the effect no more, leaves after 60 frames of the view, and all of them leave with the view, so an effect holds no image of a view itself. The object stays valid for the call that hands it over alone.
typedef struct HaylenGraphics3DEffectImages3DTable {
    // Returns the image of a name in this frame, the same one for every request of the frame. Fails with `invalid` for an empty name, for a size that the device cannot make, for a format that it does not draw into and for a name that the frame already asked for with another shape or through the other function.
    HaylenResult (*get)(void* self, HaylenString name, const HaylenGraphics3DEffectImages3DShape* shape, HaylenGraphics3DEffectImages3DImage* result, HaylenError* error);
    // Returns the two images of a name, which change places once in each frame that asks for them. Fails with `invalid` as `get` does.
    HaylenResult (*getTurns)(void* self, HaylenString name, const HaylenGraphics3DEffectImages3DShape* shape, HaylenGraphics3DEffectImages3DTurns* result, HaylenError* error);
    // Returns the image of a pair that the frame before of the view drew into, for an effect that shows it again without drawing, such as in a view that holds still. The pair keeps its places until a frame calls `getTurns`. Fails with `invalid` for a name or a shape that `get` refuses.
    HaylenResult (*getLast)(void* self, HaylenString name, const HaylenGraphics3DEffectImages3DShape* shape, HaylenGraphics3DEffectImages3DImage* result, HaylenError* error);
} HaylenGraphics3DEffectImages3DTable;

// An effect of the screen that a plugin runs on the surfaces of the 3D views whose cameras name it, before those surfaces light themselves, as the built-in ambient occlusion, contact shadows, reflections and global illumination do. A view draws its opaque and masked surfaces into a depth image and an image of their normals and roughness, and then runs its effects, which write the light of the screen that the lit surfaces read: how much of the light of the sky reaches each pixel, the contact shadows, the reflections and the indirect light. The effect records its work between the passes of the view on the device that `getGraphicsDevice` of `haylen.gpu.Device` hands out, or through the native scopes of `haylen.gpu.NativeInterop`, and both take the images that the frame names by their ids. Every function runs on the frame thread, and a function that fails ends the frame as a draw that fails does.
typedef struct HaylenGraphics3DViewEffect3DTable {
    // Returns how the effect runs on the device. The renderer asks it, `getNeeds` and `getOutputs` in every frame of every view that names the effect, so an effect whose options change answers with the new ones.
    // The pointer may be null. The effect runs in full on every device.
    HaylenResult (*getSupport)(void* self, uint32_t tier, HaylenGraphics3DViewEffect3DSupport* result, HaylenError* error);
    // Returns what the effect reads of a view beyond its depth and normals.
    // The pointer may be null. The view draws nothing more for the effect than its depth and its normals.
    HaylenResult (*getNeeds)(void* self, uint32_t tier, HaylenGraphics3DViewEffect3DNeeds* result, HaylenError* error);
    // Returns the images that the effect writes.
    HaylenResult (*getOutputs)(void* self, uint32_t tier, HaylenGraphics3DViewEffect3DOutputs* result, HaylenError* error);
    // Draws the effect into every pixel of the images that `getOutputs` names, between the passes of the view.
    HaylenResult (*render)(void* self, const HaylenGraphics3DViewEffect3DFrame* frame, bool* result, HaylenError* error);
    // Writes the sentences that say how the effect draws in the tiles of a capture, or none where it draws there as it draws a whole view.
    // The pointer may be null. A call then does nothing.
    HaylenResult (*listTileChanges)(void* self, uint32_t reach, HaylenSink changes, HaylenError* error);
} HaylenGraphics3DViewEffect3DTable;

// A source of picks of a plugin, which places the instances that the plugin moves by itself. Every function runs on the frame thread, and only in development, while the inspector picks or shows a selection.
typedef struct HaylenGraphics3DPickSource3DTable {
    // Tells where an instance stands. The inspector asks about the instance under a press, and about the selected one in every frame that draws it.
    HaylenResult (*place)(void* self, HaylenHandle instance, HaylenGraphics3DPickSource3DPlacement* result, HaylenError* error);
    // Gives an instance that `place` told as movable another place, as a drag of the gizmo left it. A failure shows in the inspector.
    HaylenResult (*move)(void* self, HaylenHandle instance, HaylenMat4 transform, HaylenError* error);
} HaylenGraphics3DPickSource3DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenGraphics3DAntialiasings3DTable`.
static const char HAYLEN_GRAPHICS3D_ANTIALIASINGS3D_SERVICE[] = "haylen.graphics3d.Antialiasings3D";

// The antialiasing methods of plugins, which the 3D views whose cameras name them run in place of the built-in ones, until they are removed or their owners end.
typedef struct HaylenGraphics3DAntialiasings3DTable {
    // Adds a method under a name that the `antialiasing` of a camera names, until its owner ends or it is removed. Fails with `invalid` for an empty name or a name that another method has.
    HaylenResult (*add)(void* self, HaylenString name, HaylenObject method, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a method.
    HaylenResult (*remove)(void* self, HaylenHandle method, HaylenError* error);
} HaylenGraphics3DAntialiasings3DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenGraphics3DBehaviorOperations3DTable`.
static const char HAYLEN_GRAPHICS3D_BEHAVIOR_OPERATIONS3D_SERVICE[] = "haylen.graphics3d.BehaviorOperations3D";

// The operations that the nodes of the behavior graphs of models run for the glTF extensions that plugins implement, beside those of `KHR_interactivity`, `KHR_node_selectability` and `KHR_node_hoverability` that the engine runs itself.
typedef struct HaylenGraphics3DBehaviorOperations3DTable {
    // Adds an operation of a glTF extension until its owner ends or it is removed. The graphs that start later run it, and a graph that runs keeps the operations it started with.
    HaylenResult (*add)(void* self, HaylenString extension, HaylenString name, HaylenObject operation, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes an operation, whose nodes then do nothing in the graphs that still run them.
    HaylenResult (*remove)(void* self, HaylenHandle operation, HaylenError* error);
} HaylenGraphics3DBehaviorOperations3DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenGraphics3DCameraControls3DTable`.
static const char HAYLEN_GRAPHICS3D_CAMERA_CONTROLS3D_SERVICE[] = "haylen.graphics3d.CameraControls3D";

// The kinds of camera control that plugins add by name, such as the dolly of a film set or the camera of a kind of vehicle, which an app makes beside the orbit, the fly, the follow and the rail of the engine.
typedef struct HaylenGraphics3DCameraControls3DTable {
    // Adds a kind of control under a name and an owner, whose end removes it.
    HaylenResult (*add)(void* self, HaylenString name, HaylenObject control, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a kind, whose controls then move their cameras no more.
    HaylenResult (*remove)(void* self, HaylenHandle control, HaylenError* error);
    // Finds the kind of a name.
    HaylenResult (*find)(void* self, HaylenString name, HaylenObject* result, HaylenError* error);
} HaylenGraphics3DCameraControls3DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenGraphics3DCameras3DTable`.
static const char HAYLEN_GRAPHICS3D_CAMERAS3D_SERVICE[] = "haylen.graphics3d.Cameras3D";

// The cameras of plugins, each one a view of a render world, which `Views3D.render` draws through and which lives until it is released or its owner ends. An option that `Options` leaves out, such as the grading, the depth of field of a physical camera or the resolution scale, is a property of the registered type `Camera3D`, which `haylen.core.Types` reads and writes on the object of `getInstance`.
typedef struct HaylenGraphics3DCameras3DTable {
    // Returns the options of the camera that every camera of the app starts from, with the values of `graphics3d.camera` of `haylen.json`.
    HaylenResult (*getDefaults)(void* self, HaylenGraphics3DCameras3DOptions* result, HaylenError* error);
    // Makes a camera.
    HaylenResult (*create)(void* self, HaylenOwner owner, const HaylenGraphics3DCameras3DOptions* options, HaylenHandle* result, HaylenError* error);
    // Changes the options of a camera, which keeps every option that `Options` leaves out.
    HaylenResult (*setOptions)(void* self, HaylenHandle camera, const HaylenGraphics3DCameras3DOptions* options, HaylenError* error);
    // Moves a camera, which allocates nothing.
    HaylenResult (*setPose)(void* self, HaylenHandle camera, HaylenVec3 position, HaylenQuat rotation, HaylenError* error);
    // Tells the next view through a camera that it shows another place at once, such as after a cut of a film, so nothing of the frames before it blurs or lingers in the image.
    HaylenResult (*cut)(void* self, HaylenHandle camera, HaylenError* error);
    // Returns a camera as an object of the registered type `Camera3D`, which reaches a script as a camera of `haylen.graphics3d`. The object is valid while the handle is, and a script keeps the camera itself for as long as it needs it.
    HaylenResult (*getInstance)(void* self, HaylenHandle camera, HaylenInstance* result, HaylenError* error);
    // Returns a handle of a camera that a script or another plugin hands over as an object of the registered type `Camera3D`, which both sides then share. The object of a script is valid only during the call that hands it over, so a plugin that keeps the camera takes its handle here.
    HaylenResult (*fromInstance)(void* self, HaylenInstance instance, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Lets a camera go.
    HaylenResult (*release)(void* self, HaylenHandle camera, HaylenError* error);
} HaylenGraphics3DCameras3DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenGraphics3DGuiPanels3DTable`.
static const char HAYLEN_GRAPHICS3D_GUI_PANELS3D_SERVICE[] = "haylen.graphics3d.GuiPanels3D";

// The panels of 3D worlds that show GUIs, such as the screen of a machine or a menu in the room of the player. A panel is the component `guiPanel3d` of a node, which `haylen.nodes.Trees` adds with its size in meters and moves with its node, and its GUIs mount on the surface of the panel through `haylen.ui.Guis`. The panel hands its surface the pointers that the camera of the view and the hands of XR aim at it.
typedef struct HaylenGraphics3DGuiPanels3DTable {
    // Returns the surface of the panel of a node. The surface closes with the component. Fails with `notFound` for a node without the component `guiPanel3d` and in an app without the UI.
    HaylenResult (*getSurface)(void* self, uint64_t tree, uint64_t node, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Returns the point of the surface where a ray of the world meets the front of a panel, for a pointer that a plugin aims itself, which `sendPointer` of `haylen.ui.Surfaces` takes.
    HaylenResult (*findPoint)(void* self, uint64_t tree, uint64_t node, HaylenVec3 origin, HaylenVec3 direction, HaylenGraphics3DGuiPanels3DHit* result, HaylenError* error);
    // Returns where a point of the surface of a panel lies in the world, in meters.
    HaylenResult (*getWorldPoint)(void* self, uint64_t tree, uint64_t node, HaylenVec2 point, HaylenVec3* result, HaylenError* error);
} HaylenGraphics3DGuiPanels3DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenGraphics3DMaterials3DTable`.
static const char HAYLEN_GRAPHICS3D_MATERIALS3D_SERVICE[] = "haylen.graphics3d.Materials3D";

// The materials of plugins, each one how a surface of a mesh draws, kept until it is released or its owner ends, which the instances of `RenderWorlds3D` and the passes of `Passes3D` draw with. A material with a surface shader of its own draws through it in place of the standard surface, with the values that `set` and `setTexture` give its uniforms and textures. An option that `Options` leaves out, such as the transmission, the clear coat and the fade over the distance, is a property of the registered type `Material3D`, which `haylen.core.Types` reads and writes on the object of `getInstance`.
typedef struct HaylenGraphics3DMaterials3DTable {
    // Makes a material, kept until it is released or the owner ends.
    HaylenResult (*create)(void* self, HaylenOwner owner, const HaylenGraphics3DMaterials3DOptions* options, HaylenHandle* result, HaylenError* error);
    // Returns the options of a white, lit, opaque material, which a plugin changes before it makes one.
    void (*getDefaults)(void* self, HaylenGraphics3DMaterials3DOptions* result);
    // Changes the options of a material, which every instance that draws with it shows from the next frame. The material keeps its shader with the values of its uniforms and every option that `Options` leaves out, so `shader` stays empty. Options equal to those that it holds change nothing.
    HaylenResult (*setOptions)(void* self, HaylenHandle material, const HaylenGraphics3DMaterials3DOptions* options, HaylenError* error);
    // Sets a uniform of the shader of a material by name: one number fills a `float` or an `int`, two a `vec2`, three a `vec3`, four a `vec4`, and every number at once an array or a matrix in column order.
    HaylenResult (*set)(void* self, HaylenHandle material, HaylenString name, const float* values, size_t valuesCount, HaylenError* error);
    // Sets a texture of the shader of a material by its name, which the material keeps after the handle of the texture is released.
    HaylenResult (*setTexture)(void* self, HaylenHandle material, HaylenString name, HaylenHandle texture, HaylenError* error);
    // Returns a material as an object of the registered type `Material3D`, which reaches a script as a material of `haylen.graphics3d`. The object is valid while the handle is, and a script keeps the material itself for as long as it needs it.
    HaylenResult (*getInstance)(void* self, HaylenHandle material, HaylenInstance* result, HaylenError* error);
    // Returns a handle of a material that a script or another plugin hands over as an object of the registered type `Material3D`, which both sides then share. The object of a script is valid only during the call that hands it over, so a plugin that keeps the material takes its handle here.
    HaylenResult (*fromInstance)(void* self, HaylenInstance instance, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Lets go of a material. A pass that draws with it keeps it while the pass lasts.
    HaylenResult (*release)(void* self, HaylenHandle material, HaylenError* error);
} HaylenGraphics3DMaterials3DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenGraphics3DMeshes3DTable`.
static const char HAYLEN_GRAPHICS3D_MESHES3D_SERVICE[] = "haylen.graphics3d.Meshes3D";

// The meshes of plugins, made of vertices and indices in memory, which the instances of `RenderWorlds3D` and the nodes of scripts draw. Each one lives until it is released or its owner ends, and as long as something that draws still holds it. When another GPU device replaces a lost one, a mesh comes back with its content, unless `discardContent` let go of it.
typedef struct HaylenGraphics3DMeshes3DTable {
    // Makes a mesh, whose memory the call reads and does not keep.
    HaylenResult (*create)(void* self, HaylenOwner owner, const HaylenGraphics3DMeshes3DOptions* options, HaylenHandle* result, HaylenError* error);
    // Writes the values of a range of the vertices of a dynamic mesh, which names every semantic that the mesh was made with. The bounds of the mesh stay, so a mesh that grows takes the box of `setBounds`.
    HaylenResult (*updateVertices)(void* self, HaylenHandle mesh, uint32_t firstVertex, uint32_t vertexCount, const HaylenGraphics3DMeshes3DAttribute* attributes, size_t attributesCount, HaylenError* error);
    // Writes a range of the indices of a dynamic mesh.
    HaylenResult (*updateIndices)(void* self, HaylenHandle mesh, uint32_t firstIndex, uint32_t indexType, HaylenBytes indices, HaylenError* error);
    // Draws only a range of the triangles of a mesh, such as a trail that grows.
    HaylenResult (*setDrawRange)(void* self, HaylenHandle mesh, uint32_t firstIndex, uint32_t indexCount, HaylenError* error);
    // Draws every triangle of a mesh again.
    HaylenResult (*clearDrawRange)(void* self, HaylenHandle mesh, HaylenError* error);
    // Sets the box that holds a mesh however it changes, by which the views leave it out.
    HaylenResult (*setBounds)(void* self, HaylenHandle mesh, HaylenBox3D bounds, HaylenError* error);
    // Returns what a mesh is now.
    HaylenResult (*describe)(void* self, HaylenHandle mesh, HaylenGraphics3DMeshes3DDescription* result, HaylenError* error);
    // Returns a mesh as an object of the registered type `Mesh3D`, which reaches a script as a mesh of `haylen.graphics3d`. The object is valid while the handle is, and a script keeps the mesh itself for as long as it needs it.
    HaylenResult (*getInstance)(void* self, HaylenHandle mesh, HaylenInstance* result, HaylenError* error);
    // Returns a handle of a mesh that a script or another plugin hands over as an object of the registered type `Mesh3D`, which both sides then share. The object of a script is valid only during the call that hands it over, so a plugin that keeps the mesh takes its handle here.
    HaylenResult (*fromInstance)(void* self, HaylenInstance instance, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Lets a mesh go, whose memory returns once nothing draws it.
    HaylenResult (*release)(void* self, HaylenHandle mesh, HaylenError* error);
    // Joins meshes into a new one on a worker thread, and welds, simplifies and gives levels of detail to what it joined. The new mesh holds every attribute that one of its parts has. Without `slots` it holds the material slots of each part one after another, so an instance names the materials of the first part, then those of the second, and parts whose `slots` name one slot draw there at once. The submeshes stand in the order of their slots, and a slot without triangles has none. The levels of detail and the morph targets of the parts stay behind, and the parts stay as they are. The callback runs once on the frame thread. The end of the owner gives the merge up and drops the callback.
    HaylenResult (*merge)(void* self, const HaylenGraphics3DMeshes3DMergePart* parts, size_t partsCount, const HaylenGraphics3DMeshes3DMergeOptions* options, HaylenOwner owner, HaylenCallback merged, HaylenError* error);
} HaylenGraphics3DMeshes3DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenGraphics3DModels3DTable`.
static const char HAYLEN_GRAPHICS3D_MODELS3D_SERVICE[] = "haylen.graphics3d.Models3D";

// The models of plugins: `create` makes one of meshes and materials, and `decode` reads the bytes of a glTF file that the plugin made, downloaded or converted from another format, which go through the same reader with the same limits as a file of the package. An asset type with the value `Model3D` hands one out as the asset `model3d` of a file of its own format. `RenderWorlds3D.addModel` draws one without nodes, and `instantiate` places it in a tree of nodes with its lights, cameras, skeleton and animations.
typedef struct HaylenGraphics3DModels3DTable {
    // Makes a model of nodes with meshes and materials at once, as a loader of a format of its own does in `finalize`. The model keeps its meshes and materials, so the handles may go. A mesh without a material and a parent that does not stand before its node fail with `invalid`.
    HaylenResult (*create)(void* self, HaylenOwner owner, const HaylenGraphics3DModels3DOptions* options, HaylenHandle* result, HaylenError* error);
    // Reads the bytes of a GLB file, or of a glTF file whose buffers and images lie inside it, on a worker thread, and makes a model of it. The callback runs once on the frame thread. The end of the owner gives the decode up and drops the callback.
    HaylenResult (*decode)(void* self, varn_dataview* encoded, const HaylenGraphics3DModels3DDecodeOptions* options, HaylenOwner owner, HaylenCallback decoded, HaylenError* error);
    // Returns what a model holds.
    HaylenResult (*describe)(void* self, HaylenHandle model, HaylenGraphics3DModels3DDescription* result, HaylenError* error);
    // Returns a handle of a mesh of a model, which stays after the model is released.
    HaylenResult (*getMesh)(void* self, HaylenHandle model, uint32_t mesh, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Returns a handle of a material of a model, whose changes every instance that draws with it shows.
    HaylenResult (*getMaterial)(void* self, HaylenHandle model, uint32_t material, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Returns the place of the material of a name in a model, which `getMaterial` takes. It fails with `notFound` for a name that the model lacks.
    HaylenResult (*findMaterial)(void* self, HaylenHandle model, HaylenString name, uint32_t* result, HaylenError* error);
    // Places a model in a tree of 3D nodes, with a node for each node of the file and its meshes, lights, cameras, skeleton, animations and sounds as components, as `model:instantiate` of scripts does. It fails with `failed` for an animated model in an app that leaves out the plugin `haylen.animation3d`.
    HaylenResult (*instantiate)(void* self, HaylenHandle model, uint64_t tree, uint64_t parent, uint64_t* result, HaylenError* error);
    // Returns a model as an object of the registered type `Model3D`, which reaches a script as a model of `haylen.graphics3d`. The object is valid while the handle is, and a script keeps the model itself for as long as it needs it.
    HaylenResult (*getInstance)(void* self, HaylenHandle model, HaylenInstance* result, HaylenError* error);
    // Returns a handle of a model that a script or another plugin hands over as an object of the registered type `Model3D`, which both sides then share. The object of a script is valid only during the call that hands it over, so a plugin that keeps the model takes its handle here.
    HaylenResult (*fromInstance)(void* self, HaylenInstance instance, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Lets a model go. The instances and the nodes that show it keep what they draw.
    HaylenResult (*release)(void* self, HaylenHandle model, HaylenError* error);
} HaylenGraphics3DModels3DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenGraphics3DParameters3DTable`.
static const char HAYLEN_GRAPHICS3D_PARAMETERS3D_SERVICE[] = "haylen.graphics3d.Parameters3D";

// The parameters of the scene, numbers that many materials share, kept by the name of a collection and the name of a uniform. The uniform block `scene_<collection>` of a surface shader, a raw shader or a post material reads its collection in every view from the next frame, such as the wind of `scene_wind`.
typedef struct HaylenGraphics3DParameters3DTable {
    // Sets a uniform of a collection, which starts with its first uniform, while the other uniforms keep their values: one number fills a `float` or an `int`, two a `vec2`, three a `vec3`, four a `vec4`, and every number at once an array or a matrix in column order.
    HaylenResult (*set)(void* self, HaylenString collection, HaylenString uniform, const float* values, size_t valuesCount, HaylenError* error);
    // Takes a collection away, so the blocks that read it hold zeros.
    bool (*remove)(void* self, HaylenString collection);
} HaylenGraphics3DParameters3DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenGraphics3DPasses3DTable`.
static const char HAYLEN_GRAPHICS3D_PASSES3D_SERVICE[] = "haylen.graphics3d.Passes3D";

// The passes that plugins add, which every view draws: the mesh instances whose layers share a bit with the layers of a pass draw once more with the material of the pass in place of their own, among the surfaces of the view, as a shell, a coat or a second look does, or over every surface without a test of depth, as a silhouette that shows through walls does.
typedef struct HaylenGraphics3DPasses3DTable {
    // Adds a pass under a name until its owner ends or it is removed.
    HaylenResult (*add)(void* self, HaylenString name, const HaylenGraphics3DPasses3DOptions* options, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a pass.
    HaylenResult (*remove)(void* self, HaylenHandle pass, HaylenError* error);
} HaylenGraphics3DPasses3DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenGraphics3DPostEffects3DTable`.
static const char HAYLEN_GRAPHICS3D_POST_EFFECTS3D_SERVICE[] = "haylen.graphics3d.PostEffects3D";

// The effects of the post chain that plugins add, each a shader that runs at a stage of the chain of the views whose cameras name it in `post.effects`, such as a vignette or scanlines at the stage of the display or a glow made of passes on smaller images.
typedef struct HaylenGraphics3DPostEffects3DTable {
    // Adds an effect under a name until its owner ends or it is removed.
    HaylenResult (*add)(void* self, HaylenString name, const HaylenGraphics3DPostEffects3DOptions* options, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes an effect.
    HaylenResult (*remove)(void* self, HaylenHandle effect, HaylenError* error);
    // Sets a uniform of the shader of an effect by name: one number fills a `float` or an `int`, two a `vec2`, three a `vec3`, four a `vec4`, and every number at once an array or a matrix in column order.
    HaylenResult (*set)(void* self, HaylenHandle effect, HaylenString name, const float* values, size_t valuesCount, HaylenError* error);
} HaylenGraphics3DPostEffects3DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenGraphics3DRenderWorlds3DTable`.
static const char HAYLEN_GRAPHICS3D_RENDER_WORLDS3D_SERVICE[] = "haylen.graphics3d.RenderWorlds3D";

// What the 3D renderer draws: worlds of instances of meshes and models, placed in meters, with the lights that light them, which the views of `Views3D` and the views of scripts show. A plugin makes a world of its own or takes the one of the tree of a scene, whose nodes and instances then show together. The other parts of a world, such as its environment, decals, fog and probes, are components of nodes, which `haylen.nodes.Trees.addComponent` adds to the tree of that world. An instance and a light live until they are removed, their owner ends or their world is gone.
typedef struct HaylenGraphics3DRenderWorlds3DTable {
    // Makes an empty world, which shows once a view draws it.
    HaylenResult (*create)(void* self, HaylenOwner owner, const HaylenGraphics3DRenderWorlds3DWorldOptions* options, HaylenHandle* result, HaylenError* error);
    // Returns the world that shows the nodes of a tree of 3D nodes, which the tree makes the first time it is asked for, so what a plugin adds shows among the nodes of the scene. The world ends with its tree, whatever the handle.
    HaylenResult (*getOfTree)(void* self, uint64_t tree, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Returns the options of an instance that draws with its shadows on every layer, which a plugin changes before it adds one.
    void (*getDefaults)(void* self, HaylenGraphics3DRenderWorlds3DOptions* result);
    // Returns a white directional light of 1 lux from above without shadows, which a plugin changes before it adds one.
    void (*getDefaultLight)(void* self, HaylenGraphics3DRenderWorlds3DLight* result);
    // Adds an instance of a mesh to a world.
    HaylenResult (*addMesh)(void* self, HaylenHandle world, HaylenHandle mesh, HaylenMat4 transform, const HaylenGraphics3DRenderWorlds3DOptions* options, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Adds the scene that the file of a model shows to a world, at rest, as one instance: every mesh, cloud of splats and copy of its nodes, which move together. Its lights, cameras, lines, points and animations need nodes, which `Models3D.instantiate` places.
    HaylenResult (*addModel)(void* self, HaylenHandle world, HaylenHandle model, HaylenMat4 transform, const HaylenGraphics3DRenderWorlds3DOptions* options, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Changes how an instance draws, from the next frame.
    HaylenResult (*setOptions)(void* self, HaylenHandle instance, const HaylenGraphics3DRenderWorlds3DOptions* options, HaylenError* error);
    // Moves many instances of one or several worlds in one call, which allocates nothing once it held as many. It fails before it moves any instance.
    HaylenResult (*setTransforms)(void* self, const HaylenHandle* instances, size_t instancesCount, varn_dataview* values, HaylenError* error);
    // Moves many instances in one call by their positions and rotations, as 3D physics bodies and 3D nodes write them, while each instance keeps its scale. It allocates nothing once it held as many, and it fails before it moves any instance.
    HaylenResult (*writeTransforms)(void* self, const HaylenHandle* instances, size_t instancesCount, varn_dataview* values, HaylenError* error);
    // Places an instance somewhere else at once, so no blur of motion joins both places.
    HaylenResult (*teleport)(void* self, HaylenHandle instance, HaylenMat4 transform, HaylenError* error);
    // Draws an instance again.
    HaylenResult (*show)(void* self, HaylenHandle instance, HaylenError* error);
    // Stops drawing an instance, which keeps its place in its world.
    HaylenResult (*hide)(void* self, HaylenHandle instance, HaylenError* error);
    // Shows another mesh in an instance of a mesh. It fails with `invalid` for an instance of a model.
    HaylenResult (*setMesh)(void* self, HaylenHandle instance, HaylenHandle mesh, HaylenError* error);
    // Bends the skinned mesh of an instance by the matrices of its joints. It fails with `invalid` for an instance of a model, which bends through the skeleton of its nodes.
    HaylenResult (*setPalette)(void* self, HaylenHandle instance, varn_dataview* rows, HaylenError* error);
    // Blends the morph targets of the mesh of an instance. It fails with `invalid` for an instance of a model.
    HaylenResult (*setMorphWeights)(void* self, HaylenHandle instance, const float* weights, size_t weightsCount, HaylenError* error);
    // Draws the mesh of an instance once for each matrix, in one draw, such as the trees of a forest. It fails with `invalid` for an instance of a model.
    HaylenResult (*setCopies)(void* self, HaylenHandle instance, varn_dataview* matrices, const HaylenGraphics3DRenderWorlds3DCopies* copies, HaylenError* error);
    // Draws the mesh of an instance once again.
    HaylenResult (*clearCopies)(void* self, HaylenHandle instance, HaylenError* error);
    // Takes an instance out of its world.
    HaylenResult (*remove)(void* self, HaylenHandle instance, HaylenError* error);
    // Adds a light to a world.
    HaylenResult (*addLight)(void* self, HaylenHandle world, const HaylenGraphics3DRenderWorlds3DLight* light, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Changes a light, from the next frame.
    HaylenResult (*setLight)(void* self, HaylenHandle light, const HaylenGraphics3DRenderWorlds3DLight* value, HaylenError* error);
    // Takes a light out of its world.
    HaylenResult (*removeLight)(void* self, HaylenHandle light, HaylenError* error);
    // Tells a world that a plugin still makes what belongs in it, such as the tiles of a map that come from a server, for which a capture of the world waits within its bound of frames. Each hold counts by itself, and nothing else waits for it.
    HaylenResult (*holdLoading)(void* self, HaylenHandle world, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Ends a hold once the plugin added what the world lacked.
    HaylenResult (*releaseLoading)(void* self, HaylenHandle hold, HaylenError* error);
    // Reads the light that the baked grids of light probes give a point, as the renderer reads them for a surface, such as to light what a plugin draws itself or to tell how well a character is seen.
    HaylenResult (*sampleLightProbes)(void* self, HaylenHandle world, HaylenVec3 point, HaylenVec3 normal, uint32_t layers, varn_dataview* harmonics, HaylenGraphics3DRenderWorlds3DLightSample* result, HaylenError* error);
    // Returns a render world as an object of the registered type `RenderWorld3D`, which reaches a script as a world of `haylen.graphics3d`. The object is valid while the handle is, and a script keeps the render world itself for as long as it needs it.
    HaylenResult (*getInstance)(void* self, HaylenHandle world, HaylenInstance* result, HaylenError* error);
    // Returns a handle of a render world that a script or another plugin hands over as an object of the registered type `RenderWorld3D`, which both sides then share. The object of a script is valid only during the call that hands it over, so a plugin that keeps the render world takes its handle here.
    HaylenResult (*fromInstance)(void* self, HaylenInstance instance, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Lets a world go with the instances and the lights that plugins added to it, once nothing else holds it. A world of a tree keeps what was added until its owners end.
    HaylenResult (*release)(void* self, HaylenHandle world, HaylenError* error);
} HaylenGraphics3DRenderWorlds3DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenGraphics3DToneMappings3DTable`.
static const char HAYLEN_GRAPHICS3D_TONE_MAPPINGS3D_SERVICE[] = "haylen.graphics3d.ToneMappings3D";

// The tone mappings that plugins add, each a shader that maps the light of the views whose cameras name it to the colors of the display.
typedef struct HaylenGraphics3DToneMappings3DTable {
    // Adds a tone mapping under a name until its owner ends or it is removed.
    HaylenResult (*add)(void* self, HaylenString name, HaylenBytes shader, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a tone mapping.
    HaylenResult (*remove)(void* self, HaylenHandle toneMapping, HaylenError* error);
} HaylenGraphics3DToneMappings3DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenGraphics3DViewEffects3DTable`.
static const char HAYLEN_GRAPHICS3D_VIEW_EFFECTS3D_SERVICE[] = "haylen.graphics3d.ViewEffects3D";

// The effects of the screen of plugins, which the 3D views whose cameras name them run on their surfaces before they light themselves, in the order that the camera names them with the built-in ones, until they are removed or their owners end.
typedef struct HaylenGraphics3DViewEffects3DTable {
    // Adds an effect under a name that the `effects` of a camera names, until its owner ends or it is removed. Fails with `invalid` for an empty name or a name that another effect has.
    HaylenResult (*add)(void* self, HaylenString name, HaylenObject effect, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes an effect.
    HaylenResult (*remove)(void* self, HaylenHandle effect, HaylenError* error);
} HaylenGraphics3DViewEffects3DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenGraphics3DPickSources3DTable`.
static const char HAYLEN_GRAPHICS3D_PICK_SOURCES3D_SERVICE[] = "haylen.graphics3d.PickSources3D";

// The sources of picks of plugins, which tell the inspector where the instances of render worlds stand and move them. While a person picks on the screen in development, the inspector selects the instance under the press and shows a gizmo at its place. An instance that a plugin places itself, such as a car that its simulation drives, stands where its source says, and a drag of the gizmo reaches the source, which moves what it keeps, so the next frame does not take the edit back. An instance that no source places stands at its place in the world, and the gizmo moves it there.
typedef struct HaylenGraphics3DPickSources3DTable {
    // Adds a source under a name, until its owner ends or it is removed. Fails with `invalid` for an empty name or a name that another source has. The sources are asked in the order of their names, and the first one that places an instance has it.
    HaylenResult (*add)(void* self, HaylenString name, HaylenObject source, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a source, whose instances then stand at their places in the world.
    HaylenResult (*remove)(void* self, HaylenHandle source, HaylenError* error);
} HaylenGraphics3DPickSources3DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenGraphics3DViews3DTable`.
static const char HAYLEN_GRAPHICS3D_VIEWS3D_SERVICE[] = "haylen.graphics3d.Views3D";

// The views of render worlds that plugins draw in a frame, into the screen, into a render target of `haylen.graphics.RenderTargets` or, through the texture of such a target, into anything that shows a texture, such as an image of the UI, a sprite of 2D or a material of 3D.
typedef struct HaylenGraphics3DViews3DTable {
    // Draws a world through a camera in this frame, as the world is once the frame ends. A plugin calls it in every frame that shows the view, in a stage from `haylen.stage.update` to `haylen.stage.overlay`.
    HaylenResult (*render)(void* self, HaylenHandle world, HaylenHandle camera, const HaylenGraphics3DViews3DOptions* options, HaylenError* error);
} HaylenGraphics3DViews3DTable;

#ifdef __cplusplus
}
#endif
