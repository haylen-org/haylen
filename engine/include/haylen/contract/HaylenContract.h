#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// The boundary of the plugin contract, which every plugin binary crosses whatever language and compiler built it. Every value crosses as one of the value kinds below, no C++ exception, jump or unwinding ever crosses, and the generated headers of each context describe the services in these terms.

// The result of every function that can fail, 0 on success and one of the negative codes below otherwise.
typedef int32_t HaylenResult;

enum HaylenResultCode { HAYLEN_RESULT_OK = 0, HAYLEN_RESULT_INVALID = -1, HAYLEN_RESULT_NOT_FOUND = -2, HAYLEN_RESULT_UNSUPPORTED = -3, HAYLEN_RESULT_DENIED = -4, HAYLEN_RESULT_CANCELLED = -5, HAYLEN_RESULT_TIMEOUT = -6, HAYLEN_RESULT_STALE = -7, HAYLEN_RESULT_WRONG_THREAD = -8, HAYLEN_RESULT_OUT_OF_MEMORY = -9, HAYLEN_RESULT_FAILED = -10, HAYLEN_RESULT_WAITING = -11 };

// Text in UTF-8, not terminated, which the receiver borrows for the call.
typedef struct HaylenString {
    const char* data;
    size_t size;
} HaylenString;

// Bytes that the receiver borrows for the call.
typedef struct HaylenBytes {
    const void* data;
    size_t size;
} HaylenBytes;

// A name that `HaylenKernel::intern` interned, valid in the process and never stored in files, so a hot path compares integers.
typedef uint32_t HaylenName;

// An object that a service owns, 32 bits of index and 32 bits of generation, so a handle of an object that ended fails with `HAYLEN_RESULT_STALE` instead of reading freed memory.
typedef uint64_t HaylenHandle;

// A lifetime that `haylen.core.Lifetimes` makes, which ends every registration, callback, task and listener made under it.
typedef uint64_t HaylenOwner;

// An object of a type of the type registry that a call hands out for its duration: the id of its type and its address, which only the accessors of its type read through the service `haylen.core.Types`. An object changes only through `Types.write` and `Types.invoke`, whose setters and methods check it, and never through its address, also when a read handed it out.
typedef struct HaylenInstance {
    uint32_t type;
    void* pointer;
} HaylenInstance;

// An implementation of an interface that a plugin hands over: the table of its functions and its own pointer, which the receiver never reads inside.
typedef struct HaylenObject {
    const void* table;
    void* self;
} HaylenObject;

// The flags of a struct header. A reader that meets a struct it does not know skips it, unless the writer marks it required, and then it fails with `HAYLEN_RESULT_UNSUPPORTED` and names it.
enum HaylenStructFlags { HAYLEN_STRUCT_REQUIRED = 1 };

// The header that every struct that crosses starts with: the id of its type, which is the 64-bit FNV-1a hash of its qualified name, its flags, and the structs that other plugins chain to it, such as the settings that a plugin adds to the options of a service it does not own.
typedef struct HaylenStruct {
    uint64_t type;
    uint32_t flags;
    const struct HaylenStruct* next;
} HaylenStruct;

typedef struct HaylenVec2 {
    float x;
    float y;
} HaylenVec2;

typedef struct HaylenVec3 {
    float x;
    float y;
    float z;
} HaylenVec3;

// A point of 3D in numbers of 64 bits, such as a place in a world of many kilometers.
typedef struct HaylenDVec3 {
    double x;
    double y;
    double z;
} HaylenDVec3;

typedef struct HaylenVec4 {
    float x;
    float y;
    float z;
    float w;
} HaylenVec4;

// A rotation as a normalized quaternion, where only zeros stand for no turn.
typedef struct HaylenQuat {
    float x;
    float y;
    float z;
    float w;
} HaylenQuat;

// A matrix stored by columns.
typedef struct HaylenMat3 {
    float values[9];
} HaylenMat3;

// A matrix stored by columns.
typedef struct HaylenMat4 {
    float values[16];
} HaylenMat4;

typedef struct HaylenRect {
    float x;
    float y;
    float width;
    float height;
} HaylenRect;

// A color in linear space, where only zeros are transparent.
typedef struct HaylenColor {
    float r;
    float g;
    float b;
    float a;
} HaylenColor;

// A 2D affine transform, which maps a point to `(a * x + c * y + tx, b * x + d * y + ty)`.
typedef struct HaylenTransform2D {
    float a;
    float b;
    float c;
    float d;
    float tx;
    float ty;
} HaylenTransform2D;

// A box of 3D between its smallest and its largest corner, in meters.
typedef struct HaylenBox3D {
    HaylenVec3 min;
    HaylenVec3 max;
} HaylenBox3D;

// The kinds of value that a variant holds.
enum HaylenVariantKind { HAYLEN_VARIANT_NULL = 0, HAYLEN_VARIANT_BOOL = 1, HAYLEN_VARIANT_INTEGER = 2, HAYLEN_VARIANT_NUMBER = 3, HAYLEN_VARIANT_STRING = 4, HAYLEN_VARIANT_VEC2 = 5, HAYLEN_VARIANT_VEC3 = 6, HAYLEN_VARIANT_VEC4 = 7, HAYLEN_VARIANT_QUAT = 8, HAYLEN_VARIANT_COLOR = 9, HAYLEN_VARIANT_INSTANCE = 10, HAYLEN_VARIANT_LIST = 11, HAYLEN_VARIANT_MAP = 12, HAYLEN_VARIANT_DVEC3 = 13 };

struct HaylenVariant;

// The values of a list, in order.
typedef struct HaylenVariantList {
    const struct HaylenVariant* items;
    size_t count;
} HaylenVariantList;

// The entries of a map, with its keys in ascending byte order, no key twice, and the value of each key at the place of the key.
typedef struct HaylenVariantMap {
    const HaylenString* keys;
    const struct HaylenVariant* values;
    size_t count;
} HaylenVariantMap;

// Any value of the kinds of `HaylenVariantKind`, for generic access through the type registry and for the values that a call hands over as they are, such as the parameters of a scene. A text, a list and a map are borrowed like every value that crosses, with every value inside them. An instance is an object that only the reads, writes and calls of the type registry take, valid while the call runs, so nothing that keeps a value takes one, and a list or a map never holds one.
typedef struct HaylenVariant {
    uint32_t kind;
    union {
        bool boolean;
        int64_t integer;
        double number;
        HaylenString string;
        HaylenVec2 vec2;
        HaylenVec3 vec3;
        HaylenVec4 vec4;
        HaylenQuat quat;
        HaylenColor color;
        HaylenInstance instance;
        HaylenVariantList list;
        HaylenVariantMap map;
        HaylenDVec3 dvec3;
    } value;
} HaylenVariant;

// Memory that the engine and a plugin share without a copy, the data view of Varn, whose references keep it alive.
typedef struct varn_dataview varn_dataview;

// Receives the sentence of a failure and the name of a detailed code that a plugin may add, such as `maps.offline`, or an empty name. A function that fails writes into the error that its caller passes, when the caller passes one.
typedef struct HaylenError {
    void* user;
    void (*write)(void* user, HaylenString message, HaylenString code);
} HaylenError;

// A function that the host calls with one struct, its user pointer, and the function that releases the user pointer, which the host calls exactly once on the frame thread when the registration ends. Every callback runs on the thread that its registration documents. A callback that fails returns its result and writes its sentence into the error, as every function of the contract does. The code that invoked it hears the failure, and the engine reports a failure that no caller hears, such as that of a listener or of a job, on the frame thread.
typedef struct HaylenCallback {
    HaylenResult (*invoke)(void* user, const HaylenStruct* arguments, HaylenError* error);
    void* user;
    void (*release)(void* user);
} HaylenCallback;

// Receives the items of an output one by one during the call that writes them, so no side frees what the other side allocated.
typedef struct HaylenSink {
    void (*write)(void* user, const void* item);
    void* user;
} HaylenSink;

// The scope of a plugin: one that starts and stops with each engine, or one that starts once per process and outlives every engine.
enum HaylenPluginScope { HAYLEN_PLUGIN_SCOPE_ENGINE = 0, HAYLEN_PLUGIN_SCOPE_PROCESS = 1 };

// The flags of a provision. A provision that wraps the provider it stands in front of receives that provider before it starts, so it changes a detail and forwards the rest. A provision of a source-only service hands a C++ object of the build of the engine without a table, which only plugins that the engine builds from source reach, such as the Lua layer.
enum HaylenProvisionFlags { HAYLEN_PROVISION_WRAPS = 1, HAYLEN_PROVISION_SOURCE_ONLY = 2 };

// The flags of a requirement. The plugin set may leave an optional one without a provider, which leaves its object empty. A plugin of the process marks the services that its part of each engine uses, such as `haylen.net.Transports`, as those of the engine: each engine writes its own before the `start` of that part, which then runs after the start of their providers, and the object is empty while no engine runs.
enum HaylenRequirementFlags { HAYLEN_REQUIREMENT_OPTIONAL = 1, HAYLEN_REQUIREMENT_ENGINE = 2 };

// A list of names, such as the plugin ids of `before` and `after`.
typedef struct HaylenNames {
    const HaylenString* items;
    size_t count;
} HaylenNames;

// A service that a plugin provides: its qualified name, its object, its flags and, for a wrapper, where the host writes the provider it wraps before the plugin starts. Wrappers of one service stack in the order of the plugin set, the latest outermost, except that a wrapper stands outside the wrappers of the plugins that `after` names and inside those of the plugins that `before` names.
typedef struct HaylenServiceProvision {
    HaylenString service;
    HaylenObject object;
    uint32_t flags;
    HaylenObject* wrapped;
    HaylenNames before;
    HaylenNames after;
} HaylenServiceProvision;

// A service that a plugin uses: its qualified name, its flags, and where the host writes the provider before the plugin starts.
typedef struct HaylenServiceRequirement {
    HaylenString service;
    uint32_t flags;
    HaylenObject* resolved;
} HaylenServiceRequirement;

// What a hook of a stage receives: the stage, the number of the frame, the seconds since the last frame in `delta`, the seconds of the fixed step in `step`, which is 0 outside `haylen.stage.fixedUpdate`, in the stages that run once per view the `HaylenScenesViewsView` of `haylen.scenes.Views` that the frame renders, and whether the frame draws the app, which a frame in the background, under an opaque screen of a plugin or of a dedicated server does not.
typedef struct HaylenStageContext {
    HaylenStruct header;
    HaylenName stage;
    uint64_t frame;
    double delta;
    double step;
    const void* view;
    bool drawing;
} HaylenStageContext;

// The id of the type of `HaylenStageContext`, the hash of `haylen.StageContext`.
static const uint64_t HAYLEN_STAGE_CONTEXT_TYPE = 0x7CC8D2702660457FULL;

// A hook of a stage of the frame, which runs after the hooks of the plugins that `after` names and before those that `before` names, and otherwise in the order of the plugin set.
typedef struct HaylenStageHook {
    HaylenString stage;
    HaylenNames before;
    HaylenNames after;
    HaylenResult (*run)(void* self, const HaylenStageContext* context, HaylenError* error);
} HaylenStageHook;

// A stage that a plugin adds to the frame, which runs inside the stage `parent`, after the hooks of the plugins that `after` names and before those that `before` names.
typedef struct HaylenStageDeclaration {
    HaylenString stage;
    HaylenString parent;
    HaylenNames before;
    HaylenNames after;
} HaylenStageDeclaration;

struct HaylenKernel;

// A hook of a launch phase of the process, such as `haylen.launch.early`, ordered like the hooks of a stage.
typedef struct HaylenLaunchHook {
    HaylenString phase;
    HaylenNames before;
    HaylenNames after;
    HaylenResult (*run)(void* self, const struct HaylenKernel* kernel, HaylenError* error);
} HaylenLaunchHook;

// What the entry of a plugin fills, with the version of the contract it was built for first, so the host refuses a plugin of another version before it reads anything else. Every pointer stays valid until `release`, so the texts and the lists may live in the object of the plugin. The functions run on the frame thread, and `startProcess`, `stopProcess` and `release` of a plugin of the process scope on the main thread of the platform.
// The host calls `release` exactly once for each definition that an entry filled with `HAYLEN_RESULT_OK` and whose version it accepted, also when it refuses the set or a plugin fails to start: after `stop` or `stopProcess` of a plugin that started, once every plugin let go of the objects of the others and the last callback of the engine that holds `self` ended. It frees what the entry made. The services of the engine are gone by then, so it reaches the host only to end an owner through `haylen.core.Lifetimes`, such as the one that a failed `start` left. A plugin without anything to free leaves it null.
typedef struct HaylenPluginDefinition {
    uint32_t contractVersion;
    uint32_t scope;
    HaylenString id;
    HaylenString name;
    HaylenString version;
    const HaylenServiceProvision* provisions;
    size_t provisionCount;
    const HaylenServiceRequirement* requirements;
    size_t requirementCount;
    HaylenNames configSections;
    const HaylenStageDeclaration* declaredStages;
    size_t declaredStageCount;
    const HaylenStageHook* stages;
    size_t stageCount;
    const HaylenLaunchHook* launchHooks;
    size_t launchHookCount;
    void* self;
    HaylenResult (*start)(void* self, const struct HaylenKernel* kernel, HaylenError* error);
    void (*stop)(void* self);
    HaylenResult (*startProcess)(void* self, const struct HaylenKernel* kernel, HaylenError* error);
    void (*stopProcess)(void* self);
    void (*release)(void* self);
} HaylenPluginDefinition;

// What the host hands a plugin: the version of the contract of the engine, the interning of names and the lookup of a service by its qualified name, which fails with `HAYLEN_RESULT_NOT_FOUND` for a service without a provider.
typedef struct HaylenKernel {
    uint32_t contractVersion;
    void* self;
    HaylenName (*intern)(void* self, HaylenString name);
    HaylenResult (*findService)(void* self, HaylenString service, HaylenObject* found, HaylenError* error);
} HaylenKernel;

// Exports the entry of a plugin from the library that holds it, whatever symbols the build of the library hides, so a player that loads the library finds the entry by its name. Every declaration of the entry carries it.
#if defined(_MSC_VER)
#define HAYLEN_PLUGIN_EXPORT __declspec(dllexport)
#else
#define HAYLEN_PLUGIN_EXPORT __attribute__((visibility("default")))
#endif

// The entry of a plugin, exported with `HAYLEN_PLUGIN_EXPORT` as `haylen_plugin_` followed by its id with underscores, such as `haylen_plugin_camera_scanner` for the id `camera-scanner`. It runs once for every engine that takes the plugin, or for the process, and two engines of one process hold the same plugin at the same time, such as those of an app and of an app embedded in it, so it makes a new object for each definition that it fills, keeps no state outside that object and does nothing else.
typedef HaylenResult (*HaylenPluginEntry)(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
