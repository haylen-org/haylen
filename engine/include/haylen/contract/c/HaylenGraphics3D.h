// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `e546b116bec7704b29533f4d21334573e9e15fb317c26ef96092846964710635`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContractVersion.h"

#ifdef __cplusplus
extern "C" {
#endif

// The 3D renderer of the engine, which the built-in plugin `haylen.graphics3d` provides: the materials, the effects of the post chain, the tone mappings and the passes that plugins of every language add to the views.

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

// Where a ray meets a panel.
typedef struct HaylenGraphics3DGuiPanels3DHit {
    HaylenStruct header;
    bool hit;
    HaylenVec2 point;
} HaylenGraphics3DGuiPanels3DHit;

// The id of the type of `HaylenGraphics3DGuiPanels3DHit`, the hash of `haylen.graphics3d.GuiPanels3D.Hit`.
static const uint64_t HAYLEN_GRAPHICS3D_GUI_PANELS3D_HIT_TYPE = 0x9F9C2DE80CED5A46ULL;

// How light reaches a surface.
enum HaylenGraphics3DMaterials3DModel { HAYLEN_GRAPHICS3D_MATERIALS3D_MODEL_LIT = 0, HAYLEN_GRAPHICS3D_MATERIALS3D_MODEL_UNLIT = 1, HAYLEN_GRAPHICS3D_MATERIALS3D_MODEL_LAMBERT = 2, HAYLEN_GRAPHICS3D_MATERIALS3D_MODEL_BLINN_PHONG = 3, HAYLEN_GRAPHICS3D_MATERIALS3D_MODEL_TOON = 4, HAYLEN_GRAPHICS3D_MATERIALS3D_MODEL_HAIR = 5, HAYLEN_GRAPHICS3D_MATERIALS3D_MODEL_SHADOW_ONLY = 6, HAYLEN_GRAPHICS3D_MATERIALS3D_MODEL_NORMAL = 7, HAYLEN_GRAPHICS3D_MATERIALS3D_MODEL_DEPTH = 8, HAYLEN_GRAPHICS3D_MATERIALS3D_MODEL_DISTANCE = 9 };

// How the alpha of a surface draws, which also picks the queue it draws in.
enum HaylenGraphics3DMaterials3DAlphaMode { HAYLEN_GRAPHICS3D_MATERIALS3D_ALPHA_MODE_OPAQUE = 0, HAYLEN_GRAPHICS3D_MATERIALS3D_ALPHA_MODE_MASK = 1, HAYLEN_GRAPHICS3D_MATERIALS3D_ALPHA_MODE_HASHED = 2, HAYLEN_GRAPHICS3D_MATERIALS3D_ALPHA_MODE_BLEND = 3 };

// How a blended surface lays its light over what lies behind it.
enum HaylenGraphics3DMaterials3DBlend { HAYLEN_GRAPHICS3D_MATERIALS3D_BLEND_NORMAL = 0, HAYLEN_GRAPHICS3D_MATERIALS3D_BLEND_ADDITIVE = 1, HAYLEN_GRAPHICS3D_MATERIALS3D_BLEND_SUBTRACTIVE = 2, HAYLEN_GRAPHICS3D_MATERIALS3D_BLEND_MULTIPLY = 3, HAYLEN_GRAPHICS3D_MATERIALS3D_BLEND_PREMULTIPLIED = 4, HAYLEN_GRAPHICS3D_MATERIALS3D_BLEND_CUSTOM = 5 };

// What the width of the contour of a material counts.
enum HaylenGraphics3DMaterials3DContourUnit { HAYLEN_GRAPHICS3D_MATERIALS3D_CONTOUR_UNIT_METERS = 0, HAYLEN_GRAPHICS3D_MATERIALS3D_CONTOUR_UNIT_POINTS = 1 };

// Which depth that a view holds lets a point of a surface draw.
enum HaylenGraphics3DMaterials3DDepthTest { HAYLEN_GRAPHICS3D_MATERIALS3D_DEPTH_TEST_NEARER = 0, HAYLEN_GRAPHICS3D_MATERIALS3D_DEPTH_TEST_NEARER_OR_EQUAL = 1, HAYLEN_GRAPHICS3D_MATERIALS3D_DEPTH_TEST_EQUAL = 2, HAYLEN_GRAPHICS3D_MATERIALS3D_DEPTH_TEST_FARTHER = 3, HAYLEN_GRAPHICS3D_MATERIALS3D_DEPTH_TEST_FARTHER_OR_EQUAL = 4, HAYLEN_GRAPHICS3D_MATERIALS3D_DEPTH_TEST_NOT_EQUAL = 5, HAYLEN_GRAPHICS3D_MATERIALS3D_DEPTH_TEST_ALWAYS = 6, HAYLEN_GRAPHICS3D_MATERIALS3D_DEPTH_TEST_NEVER = 7 };

// What a blend multiplies the light of a surface or what lies behind it by. A material holds no blend color, so it refuses the two factors of the blend color.
enum HaylenGraphics3DMaterials3DBlendFactor { HAYLEN_GRAPHICS3D_MATERIALS3D_BLEND_FACTOR_ZERO = 0, HAYLEN_GRAPHICS3D_MATERIALS3D_BLEND_FACTOR_ONE = 1, HAYLEN_GRAPHICS3D_MATERIALS3D_BLEND_FACTOR_SOURCE_COLOR = 2, HAYLEN_GRAPHICS3D_MATERIALS3D_BLEND_FACTOR_ONE_MINUS_SOURCE_COLOR = 3, HAYLEN_GRAPHICS3D_MATERIALS3D_BLEND_FACTOR_SOURCE_ALPHA = 4, HAYLEN_GRAPHICS3D_MATERIALS3D_BLEND_FACTOR_ONE_MINUS_SOURCE_ALPHA = 5, HAYLEN_GRAPHICS3D_MATERIALS3D_BLEND_FACTOR_DESTINATION_COLOR = 6, HAYLEN_GRAPHICS3D_MATERIALS3D_BLEND_FACTOR_ONE_MINUS_DESTINATION_COLOR = 7, HAYLEN_GRAPHICS3D_MATERIALS3D_BLEND_FACTOR_DESTINATION_ALPHA = 8, HAYLEN_GRAPHICS3D_MATERIALS3D_BLEND_FACTOR_ONE_MINUS_DESTINATION_ALPHA = 9, HAYLEN_GRAPHICS3D_MATERIALS3D_BLEND_FACTOR_SOURCE_ALPHA_SATURATED = 10, HAYLEN_GRAPHICS3D_MATERIALS3D_BLEND_FACTOR_BLEND_COLOR = 11, HAYLEN_GRAPHICS3D_MATERIALS3D_BLEND_FACTOR_ONE_MINUS_BLEND_COLOR = 12 };

// How a blend combines the light of a surface with what lies behind it, each multiplied by its factor.
enum HaylenGraphics3DMaterials3DBlendOperation { HAYLEN_GRAPHICS3D_MATERIALS3D_BLEND_OPERATION_ADD = 0, HAYLEN_GRAPHICS3D_MATERIALS3D_BLEND_OPERATION_SUBTRACT = 1, HAYLEN_GRAPHICS3D_MATERIALS3D_BLEND_OPERATION_REVERSE_SUBTRACT = 2, HAYLEN_GRAPHICS3D_MATERIALS3D_BLEND_OPERATION_MINIMUM = 3, HAYLEN_GRAPHICS3D_MATERIALS3D_BLEND_OPERATION_MAXIMUM = 4 };

// Which stencil of a pixel lets a surface draw, with the reference of the surface on the left of the comparison.
enum HaylenGraphics3DMaterials3DCompareFunction { HAYLEN_GRAPHICS3D_MATERIALS3D_COMPARE_FUNCTION_NEVER = 0, HAYLEN_GRAPHICS3D_MATERIALS3D_COMPARE_FUNCTION_LESS = 1, HAYLEN_GRAPHICS3D_MATERIALS3D_COMPARE_FUNCTION_EQUAL = 2, HAYLEN_GRAPHICS3D_MATERIALS3D_COMPARE_FUNCTION_LESS_EQUAL = 3, HAYLEN_GRAPHICS3D_MATERIALS3D_COMPARE_FUNCTION_GREATER = 4, HAYLEN_GRAPHICS3D_MATERIALS3D_COMPARE_FUNCTION_NOT_EQUAL = 5, HAYLEN_GRAPHICS3D_MATERIALS3D_COMPARE_FUNCTION_GREATER_EQUAL = 6, HAYLEN_GRAPHICS3D_MATERIALS3D_COMPARE_FUNCTION_ALWAYS = 7 };

// What becomes of the stencil of a pixel.
enum HaylenGraphics3DMaterials3DStencilOperation { HAYLEN_GRAPHICS3D_MATERIALS3D_STENCIL_OPERATION_KEEP = 0, HAYLEN_GRAPHICS3D_MATERIALS3D_STENCIL_OPERATION_ZERO = 1, HAYLEN_GRAPHICS3D_MATERIALS3D_STENCIL_OPERATION_REPLACE = 2, HAYLEN_GRAPHICS3D_MATERIALS3D_STENCIL_OPERATION_INCREMENT_CLAMP = 3, HAYLEN_GRAPHICS3D_MATERIALS3D_STENCIL_OPERATION_DECREMENT_CLAMP = 4, HAYLEN_GRAPHICS3D_MATERIALS3D_STENCIL_OPERATION_INVERT = 5, HAYLEN_GRAPHICS3D_MATERIALS3D_STENCIL_OPERATION_INCREMENT_WRAP = 6, HAYLEN_GRAPHICS3D_MATERIALS3D_STENCIL_OPERATION_DECREMENT_WRAP = 7 };

// The factors and operations that a material of the blend `custom` blends by, on the light of the surface multiplied by its alpha.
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

// The stencil test of the faces of one side of a surface and what it does to the stencil.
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

// How a material draws.
typedef struct HaylenGraphics3DMaterials3DOptions {
    HaylenStruct header;
    HaylenBytes shader;
    uint32_t model;
    HaylenColor baseColor;
    float metallic;
    float roughness;
    HaylenColor emissiveColor;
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
} HaylenGraphics3DMaterials3DOptions;

// The id of the type of `HaylenGraphics3DMaterials3DOptions`, the hash of `haylen.graphics3d.Materials3D.Options`.
static const uint64_t HAYLEN_GRAPHICS3D_MATERIALS3D_OPTIONS_TYPE = 0xB13D89E1E850C96BULL;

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

// A way of a plugin to smooth the edges of the 3D views whose cameras name it, after a view drew its light and before its exposure, its effects and its output read it, as the built-in methods `temporal`, `fxaa` and `smaa` do, such as an upscaler of a maker of GPUs that gathers the samples of many frames. The method records its work through the native scopes of `haylen.gpu.NativeInterop` between the passes of the view, reading and writing the images that the frame names by their ids. Every function runs on the frame thread, and a function that fails ends the frame as a draw that fails does.
typedef struct HaylenGraphics3DAntialiasing3DTable {
    // Returns what the method reads of a view, which the renderer asks once when the method is added.
    HaylenResult (*getNeeds)(void* self, HaylenGraphics3DAntialiasing3DNeeds* result, HaylenError* error);
    // Returns the offset of the samples of a view in a frame, in pixels right and down, within half a pixel of the center.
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
    HaylenResult (*evaluate)(void* self, uint64_t node, HaylenObject call, HaylenError* error);
    // Runs a node that a flow or its trigger activates.
    HaylenResult (*activate)(void* self, uint64_t node, HaylenObject call, const HaylenGraphics3DBehaviorOperation3DActivation* activation, HaylenError* error);
    // Lets go of a node once no graph runs it.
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
    void (*destroy)(void* self, uint64_t control);
} HaylenGraphics3DCameraControl3DTable;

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

// The materials of plugins, each one how a surface of a mesh draws, kept until it is released or its owner ends, which the passes of `Passes3D` draw with. A material with a surface shader of its own draws through it in place of the standard surface, with the values that `set` gives its uniforms.
typedef struct HaylenGraphics3DMaterials3DTable {
    // Makes a material, kept until it is released or the owner ends.
    HaylenResult (*create)(void* self, HaylenOwner owner, const HaylenGraphics3DMaterials3DOptions* options, HaylenHandle* result, HaylenError* error);
    // Lets go of a material. A pass that draws with it keeps it while the pass lasts.
    HaylenResult (*release)(void* self, HaylenHandle material, HaylenError* error);
    // Sets a uniform of the shader of a material by name: one number fills a `float` or an `int`, two a `vec2`, three a `vec3`, four a `vec4`, and every number at once an array or a matrix in column order.
    HaylenResult (*set)(void* self, HaylenHandle material, HaylenString name, const float* values, size_t valuesCount, HaylenError* error);
} HaylenGraphics3DMaterials3DTable;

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
    // Sets a uniform of the shader of a effect by name: one number fills a `float` or an `int`, two a `vec2`, three a `vec3`, four a `vec4`, and every number at once an array or a matrix in column order.
    HaylenResult (*set)(void* self, HaylenHandle effect, HaylenString name, const float* values, size_t valuesCount, HaylenError* error);
} HaylenGraphics3DPostEffects3DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenGraphics3DToneMappings3DTable`.
static const char HAYLEN_GRAPHICS3D_TONE_MAPPINGS3D_SERVICE[] = "haylen.graphics3d.ToneMappings3D";

// The tone mappings that plugins add, each a shader that maps the light of the views whose cameras name it to the colors of the display.
typedef struct HaylenGraphics3DToneMappings3DTable {
    // Adds a tone mapping under a name until its owner ends or it is removed.
    HaylenResult (*add)(void* self, HaylenString name, HaylenBytes shader, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a tone mapping.
    HaylenResult (*remove)(void* self, HaylenHandle toneMapping, HaylenError* error);
} HaylenGraphics3DToneMappings3DTable;

#ifdef __cplusplus
}
#endif
