// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `e1e406029fa80bd8c4cb13ea1ad5d26d4876c7192b236f0e4f8227861a745b06`.
#pragma once

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The kernel, which every plugin reaches and none removes: the stages of the frame, the plugin set, the log, the accounting of memory, the process, the owners of registrations, the types, the events, the jobs, the requests of frames, the profiler, the holds of the start of the app and the snapshots of the state of a simulation.

// Runs first in every frame: the covers of native screens, the viewport and the safe area, the news of the window and the devices, the events that plugins of the process published and the replies of the platform.
static const char HAYLEN_STAGE_PLATFORM[] = "haylen.stage.platform";

// Runs in every frame after `platform`: the input of the player reaches the listeners of the input in the order it arrived, then the gamepads, the action map and the gestures update.
static const char HAYLEN_STAGE_INPUT[] = "haylen.stage.input";

// Runs in every frame of an app in the foreground after `input`, also in a frame that an app that redraws on change skips: the start of the app once its holds ended, the assets that finished loading and the event loop of the scheduler.
static const char HAYLEN_STAGE_PRE_UPDATE[] = "haylen.stage.preUpdate";

// Runs once for each fixed step that the clock owes, with the seconds of the step, before the scenes take the same step.
static const char HAYLEN_STAGE_FIXED_UPDATE[] = "haylen.stage.fixedUpdate";

// Runs once in each frame that updates the app, after the timers and the tweens and before the scenes update.
static const char HAYLEN_STAGE_UPDATE[] = "haylen.stage.update";

// Runs after the scenes updated, such as for the transforms of nodes that the scenes moved.
static const char HAYLEN_STAGE_LATE_UPDATE[] = "haylen.stage.lateUpdate";

// Runs once in each frame that draws, before any view draws, once the views of the frame are known.
static const char HAYLEN_STAGE_PREPARE_RENDER[] = "haylen.stage.prepareRender";

// Runs once for each view of the frame, after the scenes of the view drew, with the view. A frame has several views during a transition or under a loading view, so a drawing of the current scenes belongs in the view that is current.
static const char HAYLEN_STAGE_RENDER[] = "haylen.stage.render";

// Runs once for each view of the frame, after the interface of its scenes, with the view. An interface of the current scenes belongs in the view that is current, as a drawing does.
static const char HAYLEN_STAGE_UI[] = "haylen.stage.ui";

// Runs once in each frame that draws, above every view, the error screen and the status bar.
static const char HAYLEN_STAGE_OVERLAY[] = "haylen.stage.overlay";

// Runs once at the end of each frame, after a frame that draws was submitted to the GPU. The context tells whether the frame drew.
static const char HAYLEN_STAGE_END_FRAME[] = "haylen.stage.endFrame";

// How something behaves while the engine is paused. Scenes, autoloads, timers, tweens and sounds each have one. The mode `inherit` takes the mode of the parent, such as the scene below on the stack or the scene that owns a tween, and resolves to `pausable` at the root.
enum HaylenCoreProcessMode { HAYLEN_CORE_PROCESS_MODE_INHERIT = 0, HAYLEN_CORE_PROCESS_MODE_PAUSABLE = 1, HAYLEN_CORE_PROCESS_MODE_WHEN_PAUSED = 2, HAYLEN_CORE_PROCESS_MODE_ALWAYS = 3, HAYLEN_CORE_PROCESS_MODE_DISABLED = 4 };

// What a tween or a scene transition does while the system asks for reduced motion: it keeps playing as it is, plays in a quarter of its time, or skips to its end.
enum HaylenCoreMotionReduction { HAYLEN_CORE_MOTION_REDUCTION_KEEP = 0, HAYLEN_CORE_MOTION_REDUCTION_SHORTEN = 1, HAYLEN_CORE_MOTION_REDUCTION_SKIP = 2 };

// The error that stopped the app.
typedef struct HaylenCoreErrorScreenError {
    HaylenStruct header;
    HaylenString message;
    HaylenString file;
    int32_t line;
    HaylenString stack;
    HaylenString report;
    HaylenString phase;
    bool resumable;
    bool canGoBack;
    bool canClose;
} HaylenCoreErrorScreenError;

// The id of the type of `HaylenCoreErrorScreenError`, the hash of `haylen.core.ErrorScreen.Error`.
static const uint64_t HAYLEN_CORE_ERROR_SCREEN_ERROR_TYPE = 0x227F57679A8E1A69ULL;

// What a run of a hook receives.
typedef struct HaylenCoreStageHookContext {
    HaylenStruct header;
    HaylenName stage;
    uint64_t frame;
    double delta;
    double step;
    bool drawing;
} HaylenCoreStageHookContext;

// The id of the type of `HaylenCoreStageHookContext`, the hash of `haylen.core.StageHook.Context`.
static const uint64_t HAYLEN_CORE_STAGE_HOOK_CONTEXT_TYPE = 0x1DE3850E63814D03ULL;

// What the reload of a changed source did.
enum HaylenCoreApplicationChange { HAYLEN_CORE_APPLICATION_CHANGE_IN_PLACE = 0, HAYLEN_CORE_APPLICATION_CHANGE_NEXT_LOAD = 1, HAYLEN_CORE_APPLICATION_CHANGE_RESTART = 2 };

// What the entry that starts an app holds.
enum HaylenCoreApplicationForm { HAYLEN_CORE_APPLICATION_FORM_SOURCE = 0, HAYLEN_CORE_APPLICATION_FORM_COMPILED = 1 };

// Whether a plugin starts with each engine or once for the process.
enum HaylenCorePluginsScope { HAYLEN_CORE_PLUGINS_SCOPE_ENGINE = 0, HAYLEN_CORE_PLUGINS_SCOPE_PROCESS = 1 };

// What the plugin set knows of a plugin, whose texts stay valid while its engine lives, or while the process lives for a plugin of the process.
typedef struct HaylenCorePluginsInfo {
    HaylenStruct header;
    HaylenString id;
    HaylenString name;
    HaylenString version;
    uint32_t scope;
    bool started;
} HaylenCorePluginsInfo;

// The id of the type of `HaylenCorePluginsInfo`, the hash of `haylen.core.Plugins.Info`.
static const uint64_t HAYLEN_CORE_PLUGINS_INFO_TYPE = 0x7175892B14356917ULL;

// The colors of the panel that shows while the person holds the gesture that leaves a launched app.
typedef struct HaylenCoreAppReturnOverlay {
    HaylenStruct header;
    bool restyled;
    HaylenColor panel;
    HaylenColor border;
    HaylenColor text;
    HaylenColor track;
    HaylenColor progress;
} HaylenCoreAppReturnOverlay;

// The id of the type of `HaylenCoreAppReturnOverlay`, the hash of `haylen.core.App.ReturnOverlay`.
static const uint64_t HAYLEN_CORE_APP_RETURN_OVERLAY_TYPE = 0xF15A869B8ABA4CFCULL;

// The gestures whose hold leaves a launched app, which that app turns on or off in `input.returnHold` of its `haylen.json`.
typedef struct HaylenCoreAppReturnHold {
    HaylenStruct header;
    bool chosen;
    bool escape;
    bool playPause;
    bool gamepad;
    bool fingers;
    bool back;
} HaylenCoreAppReturnHold;

// The id of the type of `HaylenCoreAppReturnHold`, the hash of `haylen.core.App.ReturnHold`.
static const uint64_t HAYLEN_CORE_APP_RETURN_HOLD_TYPE = 0xCE069EAEB4A1B4E9ULL;

// An app that runs in place of this one.
typedef struct HaylenCoreAppLaunch {
    HaylenStruct header;
    HaylenString path;
    HaylenString address;
    HaylenString developmentServer;
    bool withholdNativeAccess;
    HaylenCoreAppReturnOverlay returnOverlay;
    HaylenCoreAppReturnHold returnHold;
} HaylenCoreAppLaunch;

// The id of the type of `HaylenCoreAppLaunch`, the hash of `haylen.core.App.Launch`.
static const uint64_t HAYLEN_CORE_APP_LAUNCH_TYPE = 0x55AF59B185E2559DULL;

// An argument that the launch of the process gave the app.
typedef struct HaylenCoreAppArgument {
    HaylenStruct header;
    HaylenString text;
} HaylenCoreAppArgument;

// The id of the type of `HaylenCoreAppArgument`, the hash of `haylen.core.App.Argument`.
static const uint64_t HAYLEN_CORE_APP_ARGUMENT_TYPE = 0xD2090FF37471CED5ULL;

// How serious a record is.
enum HaylenCoreLogLevel { HAYLEN_CORE_LOG_LEVEL_DEBUG = 0, HAYLEN_CORE_LOG_LEVEL_INFO = 1, HAYLEN_CORE_LOG_LEVEL_WARNING = 2, HAYLEN_CORE_LOG_LEVEL_ERROR = 3 };

// One record of the log.
typedef struct HaylenCoreLogRecord {
    HaylenStruct header;
    uint32_t level;
    HaylenString message;
} HaylenCoreLogRecord;

// The id of the type of `HaylenCoreLogRecord`, the hash of `haylen.core.Log.Record`.
static const uint64_t HAYLEN_CORE_LOG_RECORD_TYPE = 0xF5476F33AC7C9F28ULL;

// Chains to a record the plugin that writes it, whose id the log puts in brackets in front of the message.
typedef struct HaylenCoreLogContext {
    HaylenStruct header;
    HaylenString plugin;
} HaylenCoreLogContext;

// The id of the type of `HaylenCoreLogContext`, the hash of `haylen.core.Log.Context`.
static const uint64_t HAYLEN_CORE_LOG_CONTEXT_TYPE = 0x627E997C55931A40ULL;

// How a sink receives the records.
typedef struct HaylenCoreLogSinkOptions {
    HaylenStruct header;
    HaylenOwner owner;
} HaylenCoreLogSinkOptions;

// The id of the type of `HaylenCoreLogSinkOptions`, the hash of `haylen.core.Log.SinkOptions`.
static const uint64_t HAYLEN_CORE_LOG_SINK_OPTIONS_TYPE = 0x7A0BAEB55F97B1B0ULL;

// The memory of one category.
typedef struct HaylenCoreMemoryUsage {
    HaylenStruct header;
    int64_t bytes;
    int64_t peak;
} HaylenCoreMemoryUsage;

// The id of the type of `HaylenCoreMemoryUsage`, the hash of `haylen.core.Memory.Usage`.
static const uint64_t HAYLEN_CORE_MEMORY_USAGE_TYPE = 0x67FD1D12DDCB7D03ULL;

// The memory of one category, with its name.
typedef struct HaylenCoreMemoryCategory {
    HaylenStruct header;
    HaylenName name;
    int64_t bytes;
    int64_t peak;
} HaylenCoreMemoryCategory;

// The id of the type of `HaylenCoreMemoryCategory`, the hash of `haylen.core.Memory.Category`.
static const uint64_t HAYLEN_CORE_MEMORY_CATEGORY_TYPE = 0x02D97AD2708F8684ULL;

// How an owner is made.
typedef struct HaylenCoreLifetimesOptions {
    HaylenStruct header;
    HaylenOwner parent;
} HaylenCoreLifetimesOptions;

// The id of the type of `HaylenCoreLifetimesOptions`, the hash of `haylen.core.Lifetimes.Options`.
static const uint64_t HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE = 0x3E4F661C9143748BULL;

// An owner that ended, which a callback of `addEndAction` receives.
typedef struct HaylenCoreLifetimesEnded {
    HaylenStruct header;
    HaylenOwner target;
} HaylenCoreLifetimesEnded;

// The id of the type of `HaylenCoreLifetimesEnded`, the hash of `haylen.core.Lifetimes.Ended`.
static const uint64_t HAYLEN_CORE_LIFETIMES_ENDED_TYPE = 0x6059AA98F41E6CADULL;

// What a type describes.
enum HaylenCoreTypesCategory { HAYLEN_CORE_TYPES_CATEGORY_OBJECT = 0, HAYLEN_CORE_TYPES_CATEGORY_EVENT = 1 };

// The kind of the values of a property.
enum HaylenCoreTypesKind { HAYLEN_CORE_TYPES_KIND_BOOLEAN = 0, HAYLEN_CORE_TYPES_KIND_INTEGER = 1, HAYLEN_CORE_TYPES_KIND_NUMBER = 2, HAYLEN_CORE_TYPES_KIND_STRING = 3, HAYLEN_CORE_TYPES_KIND_VEC2 = 4, HAYLEN_CORE_TYPES_KIND_VEC3 = 5, HAYLEN_CORE_TYPES_KIND_VEC4 = 6, HAYLEN_CORE_TYPES_KIND_QUAT = 7, HAYLEN_CORE_TYPES_KIND_COLOR = 8, HAYLEN_CORE_TYPES_KIND_LIST = 9, HAYLEN_CORE_TYPES_KIND_MAP = 10, HAYLEN_CORE_TYPES_KIND_DVEC3 = 11, HAYLEN_CORE_TYPES_KIND_OBJECT = 12 };

// Whether tools write a property.
enum HaylenCoreTypesAccess { HAYLEN_CORE_TYPES_ACCESS_READ_WRITE = 0, HAYLEN_CORE_TYPES_ACCESS_READ_ONLY = 1 };

// What tools do with a property.
enum HaylenCoreTypesMark { HAYLEN_CORE_TYPES_MARK_SERIALIZE = 0, HAYLEN_CORE_TYPES_MARK_ANIMATE = 1, HAYLEN_CORE_TYPES_MARK_INSPECT = 2, HAYLEN_CORE_TYPES_MARK_ASSET = 3 };

// The values that a number property takes, which an editor offers as a slider. A range whose ends are both 0 is no range, and a step of 0 takes any value between the ends.
typedef struct HaylenCoreTypesRange {
    HaylenStruct header;
    double min;
    double max;
    double step;
} HaylenCoreTypesRange;

// The id of the type of `HaylenCoreTypesRange`, the hash of `haylen.core.Types.Range`.
static const uint64_t HAYLEN_CORE_TYPES_RANGE_TYPE = 0x7F565D1DDB3F9945ULL;

// A property of a type.
typedef struct HaylenCoreTypesProperty {
    HaylenStruct header;
    HaylenString name;
    uint32_t kind;
    uint32_t access;
    const uint32_t* marks;
    size_t marksCount;
    HaylenString unit;
    HaylenCoreTypesRange range;
    HaylenVariant defaultValue;
    HaylenString group;
    HaylenString hint;
} HaylenCoreTypesProperty;

// The id of the type of `HaylenCoreTypesProperty`, the hash of `haylen.core.Types.Property`.
static const uint64_t HAYLEN_CORE_TYPES_PROPERTY_TYPE = 0x40E1FC5BC8B88B19ULL;

// A method of a type that the console calls.
typedef struct HaylenCoreTypesMethod {
    HaylenStruct header;
    HaylenString name;
    uint32_t arity;
} HaylenCoreTypesMethod;

// The id of the type of `HaylenCoreTypesMethod`, the hash of `haylen.core.Types.Method`.
static const uint64_t HAYLEN_CORE_TYPES_METHOD_TYPE = 0x481C30319B25D791ULL;

// Everything that a type declares when it registers.
typedef struct HaylenCoreTypesDefinition {
    HaylenStruct header;
    HaylenString name;
    uint32_t category;
    const HaylenCoreTypesProperty* properties;
    size_t propertiesCount;
    const HaylenCoreTypesMethod* methods;
    size_t methodsCount;
} HaylenCoreTypesDefinition;

// The id of the type of `HaylenCoreTypesDefinition`, the hash of `haylen.core.Types.Definition`.
static const uint64_t HAYLEN_CORE_TYPES_DEFINITION_TYPE = 0x7E864D9A6161E711ULL;

// A value of an enum that a property holds.
typedef struct HaylenCoreTypesEnumValue {
    HaylenStruct header;
    HaylenString name;
    int64_t value;
} HaylenCoreTypesEnumValue;

// The id of the type of `HaylenCoreTypesEnumValue`, the hash of `haylen.core.Types.EnumValue`.
static const uint64_t HAYLEN_CORE_TYPES_ENUM_VALUE_TYPE = 0xC076676389466812ULL;

// A property of a registered type with what a tool or a binding needs to show and convert its values.
typedef struct HaylenCoreTypesPropertyDescription {
    HaylenStruct header;
    HaylenCoreTypesProperty property;
    bool nullable;
    bool hasItemKind;
    uint32_t itemKind;
    HaylenString objectType;
    const HaylenCoreTypesEnumValue* enumValues;
    size_t enumValuesCount;
    const HaylenString* choices;
    size_t choicesCount;
} HaylenCoreTypesPropertyDescription;

// The id of the type of `HaylenCoreTypesPropertyDescription`, the hash of `haylen.core.Types.PropertyDescription`.
static const uint64_t HAYLEN_CORE_TYPES_PROPERTY_DESCRIPTION_TYPE = 0x42AD2151AE6AE2CDULL;

// What a registered type declares, with its own properties and methods and the name of the base type whose members it takes too.
typedef struct HaylenCoreTypesDescription {
    HaylenStruct header;
    HaylenString name;
    uint32_t category;
    HaylenString base;
    HaylenString eventName;
    const HaylenCoreTypesPropertyDescription* properties;
    size_t propertiesCount;
    const HaylenCoreTypesMethod* methods;
    size_t methodsCount;
} HaylenCoreTypesDescription;

// The id of the type of `HaylenCoreTypesDescription`, the hash of `haylen.core.Types.Description`.
static const uint64_t HAYLEN_CORE_TYPES_DESCRIPTION_TYPE = 0x3F606D44716DEF1AULL;

// An event that reaches a listener, valid while the listener runs.
typedef struct HaylenCoreEventsDelivery {
    HaylenStruct header;
    HaylenInstance event;
    HaylenString channel;
} HaylenCoreEventsDelivery;

// The id of the type of `HaylenCoreEventsDelivery`, the hash of `haylen.core.Events.Delivery`.
static const uint64_t HAYLEN_CORE_EVENTS_DELIVERY_TYPE = 0xC1AA276A7A1E087AULL;

// How a listener hears an event.
typedef struct HaylenCoreEventsListenOptions {
    HaylenStruct header;
    HaylenOwner owner;
    int32_t priority;
    HaylenString channel;
} HaylenCoreEventsListenOptions;

// The id of the type of `HaylenCoreEventsListenOptions`, the hash of `haylen.core.Events.ListenOptions`.
static const uint64_t HAYLEN_CORE_EVENTS_LISTEN_OPTIONS_TYPE = 0x5197D76ED1AB2E7DULL;

// The pool of a job.
enum HaylenCoreJobsPool { HAYLEN_CORE_JOBS_POOL_TASK = 0, HAYLEN_CORE_JOBS_POOL_IO = 1 };

// How a job ended.
enum HaylenCoreJobsOutcome { HAYLEN_CORE_JOBS_OUTCOME_COMPLETED = 0, HAYLEN_CORE_JOBS_OUTCOME_FAILED = 1, HAYLEN_CORE_JOBS_OUTCOME_CANCELLED = 2 };

// What the work of a job receives on the thread of its pool.
typedef struct HaylenCoreJobsRun {
    HaylenStruct header;
    HaylenHandle job;
} HaylenCoreJobsRun;

// The id of the type of `HaylenCoreJobsRun`, the hash of `haylen.core.Jobs.Run`.
static const uint64_t HAYLEN_CORE_JOBS_RUN_TYPE = 0x5DC1F5BA15CF8492ULL;

// How a job ended, which its completion receives on the frame thread.
typedef struct HaylenCoreJobsCompletion {
    HaylenStruct header;
    HaylenHandle job;
    uint32_t outcome;
    HaylenString message;
} HaylenCoreJobsCompletion;

// The id of the type of `HaylenCoreJobsCompletion`, the hash of `haylen.core.Jobs.Completion`.
static const uint64_t HAYLEN_CORE_JOBS_COMPLETION_TYPE = 0x976B94458B9D940FULL;

// How a job runs.
typedef struct HaylenCoreJobsOptions {
    HaylenStruct header;
    uint32_t pool;
    HaylenHandle queue;
    const HaylenHandle* after;
    size_t afterCount;
    HaylenOwner owner;
    HaylenCallback completion;
} HaylenCoreJobsOptions;

// The id of the type of `HaylenCoreJobsOptions`, the hash of `haylen.core.Jobs.Options`.
static const uint64_t HAYLEN_CORE_JOBS_OPTIONS_TYPE = 0x7FAF48DEE6A68AFDULL;

// How a serial queue runs its jobs.
typedef struct HaylenCoreJobsQueueOptions {
    HaylenStruct header;
    uint32_t pool;
} HaylenCoreJobsQueueOptions;

// The id of the type of `HaylenCoreJobsQueueOptions`, the hash of `haylen.core.Jobs.QueueOptions`.
static const uint64_t HAYLEN_CORE_JOBS_QUEUE_OPTIONS_TYPE = 0x8C0B4C6EC679DB0EULL;

// What a turn of a pool receives on the thread of the executor that runs it.
typedef struct HaylenCoreExecutorTurn {
    HaylenStruct header;
    uint32_t pool;
} HaylenCoreExecutorTurn;

// The id of the type of `HaylenCoreExecutorTurn`, the hash of `haylen.core.Executor.Turn`.
static const uint64_t HAYLEN_CORE_EXECUTOR_TURN_TYPE = 0x2692A0AD48D41959ULL;

// What the person asks of the app that stopped.
enum HaylenCoreErrorScreensAction { HAYLEN_CORE_ERROR_SCREENS_ACTION_RESTART = 0, HAYLEN_CORE_ERROR_SCREENS_ACTION_BACK = 1, HAYLEN_CORE_ERROR_SCREENS_ACTION_CLOSE = 2 };

// Where the engine is in its frames.
typedef struct HaylenCoreFramesMarker {
    HaylenStruct header;
    uint64_t frame;
    HaylenName stage;
    uint64_t drawn;
} HaylenCoreFramesMarker;

// The id of the type of `HaylenCoreFramesMarker`, the hash of `haylen.core.Frames.Marker`.
static const uint64_t HAYLEN_CORE_FRAMES_MARKER_TYPE = 0x1B845E28F7C46A35ULL;

// A zone that closed.
typedef struct HaylenCoreProfilerZone {
    HaylenStruct header;
    HaylenString name;
    uint32_t depth;
    double start;
    double seconds;
} HaylenCoreProfilerZone;

// The id of the type of `HaylenCoreProfilerZone`, the hash of `haylen.core.Profiler.Zone`.
static const uint64_t HAYLEN_CORE_PROFILER_ZONE_TYPE = 0x00F15F02A9C042A4ULL;

// How a sink receives the zones.
typedef struct HaylenCoreProfilerSinkOptions {
    HaylenStruct header;
    HaylenOwner owner;
} HaylenCoreProfilerSinkOptions;

// The id of the type of `HaylenCoreProfilerSinkOptions`, the hash of `haylen.core.Profiler.SinkOptions`.
static const uint64_t HAYLEN_CORE_PROFILER_SINK_OPTIONS_TYPE = 0x45DAD4ADFFFCE131ULL;

// How a hold keeps the start of the app.
typedef struct HaylenCoreStartHoldsOptions {
    HaylenStruct header;
    HaylenOwner owner;
    double seconds;
    HaylenString reason;
} HaylenCoreStartHoldsOptions;

// The id of the type of `HaylenCoreStartHoldsOptions`, the hash of `haylen.core.StartHolds.Options`.
static const uint64_t HAYLEN_CORE_START_HOLDS_OPTIONS_TYPE = 0xC59DD80028E36473ULL;

// The hash of one part in a step.
typedef struct HaylenCoreSnapshotsPartHash {
    HaylenStruct header;
    HaylenString name;
    uint64_t hash;
} HaylenCoreSnapshotsPartHash;

// The id of the type of `HaylenCoreSnapshotsPartHash`, the hash of `haylen.core.Snapshots.PartHash`.
static const uint64_t HAYLEN_CORE_SNAPSHOTS_PART_HASH_TYPE = 0x1C00A8322CF88879ULL;

// How a store is made.
typedef struct HaylenCoreSnapshotStoresOptions {
    HaylenStruct header;
    uint32_t capacity;
} HaylenCoreSnapshotStoresOptions;

// The id of the type of `HaylenCoreSnapshotStoresOptions`, the hash of `haylen.core.SnapshotStores.Options`.
static const uint64_t HAYLEN_CORE_SNAPSHOT_STORES_OPTIONS_TYPE = 0x733D37C04444794BULL;

// What the player reports about the app that plays.
enum HaylenCoreEmbeddingReportKind { HAYLEN_CORE_EMBEDDING_REPORT_KIND_STARTED = 0, HAYLEN_CORE_EMBEDDING_REPORT_KIND_START_FAILED = 1, HAYLEN_CORE_EMBEDDING_REPORT_KIND_STOPPED = 2, HAYLEN_CORE_EMBEDDING_REPORT_KIND_FRAME_FINISHED = 3, HAYLEN_CORE_EMBEDDING_REPORT_KIND_DEVICE_CHANGED = 4 };

// A launch phase of the process.
enum HaylenCoreEmbeddingPhase { HAYLEN_CORE_EMBEDDING_PHASE_EARLY = 0, HAYLEN_CORE_EMBEDDING_PHASE_PLATFORM = 1, HAYLEN_CORE_EMBEDDING_PHASE_READY = 2 };

// How the player of the process starts, and what the runtime that drives it allows.
typedef struct HaylenCoreEmbeddingOptions {
    HaylenStruct header;
    const HaylenString* arguments;
    size_t argumentsCount;
    bool audioDevice;
    bool keepsWindowAfterFailure;
    bool overlaysEveryPackage;
    bool canHaltFrames;
    bool unseen;
} HaylenCoreEmbeddingOptions;

// The id of the type of `HaylenCoreEmbeddingOptions`, the hash of `haylen.core.Embedding.Options`.
static const uint64_t HAYLEN_CORE_EMBEDDING_OPTIONS_TYPE = 0xD28BA5BF6994602EULL;

// What the player tells the embedder about the app that plays. The empty screen of a player that the embedder stopped reports no start and no stop, while every frame reports its end.
typedef struct HaylenCoreEmbeddingReport {
    HaylenStruct header;
    uint32_t kind;
    HaylenString failure;
} HaylenCoreEmbeddingReport;

// The id of the type of `HaylenCoreEmbeddingReport`, the hash of `haylen.core.Embedding.Report`.
static const uint64_t HAYLEN_CORE_EMBEDDING_REPORT_TYPE = 0x78E5074CA60106AAULL;

// How a listener hears the reports.
typedef struct HaylenCoreEmbeddingListenOptions {
    HaylenStruct header;
    HaylenOwner owner;
} HaylenCoreEmbeddingListenOptions;

// The id of the type of `HaylenCoreEmbeddingListenOptions`, the hash of `haylen.core.Embedding.ListenOptions`.
static const uint64_t HAYLEN_CORE_EMBEDDING_LISTEN_OPTIONS_TYPE = 0x540BD94320DFA18FULL;

// What a background task is.
typedef struct HaylenCoreBackgroundTasksDescription {
    HaylenStruct header;
    HaylenString name;
    float seconds;
} HaylenCoreBackgroundTasksDescription;

// The id of the type of `HaylenCoreBackgroundTasksDescription`, the hash of `haylen.core.BackgroundTasks.Description`.
static const uint64_t HAYLEN_CORE_BACKGROUND_TASKS_DESCRIPTION_TYPE = 0xD69ED5C4A6A71269ULL;

// Where a hook runs among the other hooks of its stage.
typedef struct HaylenCoreStageHooksPlacement {
    HaylenStruct header;
    HaylenString plugin;
    const HaylenString* before;
    size_t beforeCount;
    const HaylenString* after;
    size_t afterCount;
} HaylenCoreStageHooksPlacement;

// The id of the type of `HaylenCoreStageHooksPlacement`, the hash of `haylen.core.StageHooks.Placement`.
static const uint64_t HAYLEN_CORE_STAGE_HOOKS_PLACEMENT_TYPE = 0x7BBA9657AA1C8242ULL;

// What a kind of apps is.
typedef struct HaylenCoreApplicationsDescription {
    HaylenStruct header;
    HaylenString kind;
    HaylenString entry;
    HaylenString code;
} HaylenCoreApplicationsDescription;

// The id of the type of `HaylenCoreApplicationsDescription`, the hash of `haylen.core.Applications.Description`.
static const uint64_t HAYLEN_CORE_APPLICATIONS_DESCRIPTION_TYPE = 0xDA4639D824D4179AULL;

// The accessors of the objects of a type that a plugin registers through `Types.add`, which the engine calls with the object in `target`, such as the inspector that lists a property or a tween that animates it. A property and a method are named by their place in the definition of the type.
typedef struct HaylenCoreTypeAccessorsTable {
    // Reads a property of the object.
    HaylenResult (*read)(void* self, HaylenInstance target, uint32_t property, HaylenVariant* result, HaylenError* error);
    // Writes a property of the object, which the engine calls only for a property that is not read-only, with a value of the kind of the property.
    HaylenResult (*write)(void* self, HaylenInstance target, uint32_t property, HaylenVariant value, HaylenError* error);
    // Calls a method of the object with as many arguments as the method takes.
    HaylenResult (*invoke)(void* self, HaylenInstance target, uint32_t method, const HaylenVariant* arguments, size_t argumentsCount, HaylenVariant* result, HaylenError* error);
    // Tells whether the object is still usable, such as an object whose resource went away, and nothing else of it is read when it is not.
    bool (*isValid)(void* self, HaylenInstance target);
} HaylenCoreTypeAccessorsTable;

// A part of the state of an app that the steps of its simulation change, such as the bodies of a physics world or the state of a game, which a plugin adds to `Snapshots` under a name. The part keeps its own states by the number of their steps, so it holds whatever it needs to come back, such as the objects that a step destroyed.
typedef struct HaylenCoreSnapshotPartTable {
    // Keeps the state of the part as the state of a step, in place of what it kept for the same step, and answers the hash of that state, which every machine that holds the same state computes alike.
    HaylenResult (*save)(void* self, uint64_t step, uint64_t* result, HaylenError* error);
    // Takes the part back to the state that it kept for a step.
    HaylenResult (*restore)(void* self, uint64_t step, HaylenError* error);
    // Forgets the states of the steps before one, which no restore asks for again.
    void (*discard)(void* self, uint64_t before);
} HaylenCoreSnapshotPartTable;

// A task that the system runs the app for in the background, which the plugin that scheduled it starts, and which tells the system how the app finished it.
typedef struct HaylenCoreBackgroundTaskTable {
    // Tells the system that the app finished the task, such as with `setTaskCompleted` of `BGTask` or the result of a worker of WorkManager, once the app finished it or its seconds passed.
    HaylenResult (*finish)(void* self, bool succeeded, HaylenError* error);
} HaylenCoreBackgroundTaskTable;

// A screen that a plugin implements, which shows the error that stopped the app with its message, its place in the code, its stack and the actions of the person, such as a screen in the art of a studio or one that sends the report to a server of the app.
typedef struct HaylenCoreErrorScreenTable {
    // Shows an error, in place of the error that showed before when one did.
    HaylenResult (*show)(void* self, const HaylenCoreErrorScreenError* stopped, HaylenError* error);
    // Runs once in each frame while the screen shows, after the input of the frame.
    // The pointer may be null. A call then does nothing.
    HaylenResult (*update)(void* self, HaylenError* error);
    // Draws the screen in each frame that draws while it shows, through `haylen.graphics2d.Canvases2D`, in place of the views of the app.
    HaylenResult (*render)(void* self, HaylenError* error);
    // Hides the screen, once the app goes back, restarts or stops, or the screen leaves the registry.
    void (*hide)(void* self);
} HaylenCoreErrorScreenTable;

// A hook of a stage of the frame that a plugin adds while the app runs.
typedef struct HaylenCoreStageHookTable {
    // Runs the hook in a run of its stage.
    HaylenResult (*run)(void* self, const HaylenCoreStageHookContext* context, HaylenError* error);
} HaylenCoreStageHookTable;

// The process mode that a timer or a tween of the mode `inherit` follows, such as the mode of the scene that owns it, which can change while the timer or the tween lives.
typedef struct HaylenCoreProcessModeSourceTable {
    // Returns the mode to follow now, where `inherit` counts as `pausable`.
    uint32_t (*getProcessMode)(void* self);
    // Lets go of the source, which its receiver calls once the timer or the tween ended.
    void (*release)(void* self);
} HaylenCoreProcessModeSourceTable;

// The application of the apps of one kind that a language runtime runs, which hears when the engine of such an app starts, with the entry of the app and the kernel of its engine, and when it stops. The runtime runs the code of the app in between through the services of the engine, such as the hooks of the stages of the frame. In development it reloads the changed sources of the app and takes the messages of the debugger client of `haylen app run --debugger-port`, which it answers through `haylen.platform.DebugChannel`.
typedef struct HaylenCoreApplicationTable {
    // Starts the app once the plugins of its engine started, such as by running its entry. A failure shows the error screen with its sentence.
    HaylenResult (*start)(void* self, HaylenBytes entry, uint32_t form, const HaylenKernel* engine, HaylenError* error);
    // Reloads a changed file of the folder of the entry in development, such as a source that the developer saved, and answers what the reload did. A failure, such as a source that does not compile, rejects the change with its sentence and keeps the app as it was, and a removed file restarts the app without a call.
    // The pointer may be null. Every changed source starts the app again.
    HaylenResult (*reload)(void* self, HaylenString path, HaylenBytes source, uint32_t* result, HaylenError* error);
    // Takes a message of the debugger client in development, the JSON text of a request of the Debug Adapter Protocol, such as `setBreakpoints` or `continue`. The runtime answers through `haylen.platform.DebugChannel`, and while it halts the app it pumps the channel, which hands it the messages that arrive meanwhile. A failure answers the request of the message with its sentence, so an editor that attaches to a runtime without a debugger says so.
    // The pointer may be null. A call then fails with `HAYLEN_RESULT_UNSUPPORTED`: "The runtime of the app has no debugger."
    HaylenResult (*receiveDebugMessage)(void* self, HaylenString message, HaylenError* error);
    // Tells the runtime that the debugger client left, so it forgets its breakpoints and lets a halt go.
    // The pointer may be null. A call then does nothing.
    void (*disconnectDebugger)(void* self);
    // Answers whether the runtime holds the code of the app halted, such as at a breakpoint, while the window of the platform keeps the platform responsive.
    // The pointer may be null. The frames of the app go on, since its code never halts.
    bool (*isHalted)(void* self);
    // Stops the app before the plugins of its engine stop, such as before a restart.
    void (*stop)(void* self);
} HaylenCoreApplicationTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenCorePluginsTable`.
static const char HAYLEN_CORE_PLUGINS_SERVICE[] = "haylen.core.Plugins";

// The plugins of the plugin set of the process and of the engine, in the order they start.
typedef struct HaylenCorePluginsTable {
    // Returns the number of plugins of the set.
    uint32_t (*getCount)(void* self);
    // Describes the plugin at a place of the start order.
    HaylenResult (*describe)(void* self, uint32_t index, HaylenCorePluginsInfo* result, HaylenError* error);
} HaylenCorePluginsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenCoreAppTable`.
static const char HAYLEN_CORE_APP_SERVICE[] = "haylen.core.App";

// The app that the engine plays, which plugins and language runtimes quit, restart, pause and slow down, and from which they launch other apps.
typedef struct HaylenCoreAppTable {
    // Stops the app and asks the platform to close it, so no more frames run. Where `canQuit` answers `false` the app only stops.
    HaylenResult (*quit)(void* self, uint32_t status, HaylenError* error);
    // Returns whether `quit` closes the app, which it does not on iPhones, iPads, Apple TVs, Mac Catalyst windows and web pages, which close only through the system or the browser.
    bool (*canQuit)(void* self);
    // Starts the app again from its package once the frame ends, with a new engine, such as after a purchase that changes what the app holds.
    void (*restart)(void* self);
    // Pauses the game or lets it run again: the scenes, autoloads, timers and tweens that a pause stops stop, those that run only while the game is paused start, and the engine publishes `Paused` or `Unpaused`.
    HaylenResult (*setPaused)(void* self, bool paused, HaylenError* error);
    // Returns whether the game is paused.
    bool (*isPaused)(void* self);
    // Sets how fast the time of the app runs, such as 0.5 for slow motion. A negative scale counts as 0, which freezes the time of the app.
    HaylenResult (*setTimeScale)(void* self, double scale, HaylenError* error);
    // Returns how fast the time of the app runs.
    double (*getTimeScale)(void* self);
    // Runs another app in place of this one once the frame ends, and starts this app again when that app quits. Fails with `notFound` when nothing is at the path and with `invalid` for an address that is none.
    HaylenResult (*launch)(void* self, const HaylenCoreAppLaunch* launch, HaylenError* error);
    // Returns whether another app launched this one, which then starts again when this one quits.
    bool (*isLaunched)(void* self);
    // Returns whether the scripts of the app reach native code, which those of an app that another app launched or runs without native access do not. A plugin whose functions hand scripts native code, such as the calls of a system library or the start of a program, refuses them to such an app.
    bool (*hasNativeAccess)(void* self);
    // Writes the arguments that the launch of the process gave the app, in their order. An app that another app launched has none.
    HaylenResult (*listArguments)(void* self, HaylenSink arguments, HaylenError* error);
} HaylenCoreAppTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenCoreAppConfigTable`.
static const char HAYLEN_CORE_APP_CONFIG_SERVICE[] = "haylen.core.AppConfig";

// The settings that `haylen.json` gives the plugins of the app, and its sections that the definitions of plugins read, as the engine read them when the app started.
typedef struct HaylenCoreAppConfigTable {
    // Returns the JSON text of the `settings` that the entry of a plugin in the `plugins` of `haylen.json` holds, or an empty text when the app gives the plugin none.
    HaylenString (*getSettings)(void* self, HaylenString plugin);
    // Returns the JSON text of a section of `haylen.json` that the definition of a plugin reads, such as the section of a part of the engine that the plugin takes the place of, or an empty text when `haylen.json` has no section of that name.
    HaylenString (*getSection)(void* self, HaylenString name);
} HaylenCoreAppConfigTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenCoreLogTable`.
static const char HAYLEN_CORE_LOG_SERVICE[] = "haylen.core.Log";

// The log of the engine, which writes every record to the log of the platform, the recent log of the debug tools and the sinks that plugins add.
typedef struct HaylenCoreLogTable {
    // Writes a record. A record may chain a `Context`.
    HaylenResult (*write)(void* self, const HaylenCoreLogRecord* record, HaylenError* error);
    // Adds a sink that receives every record that reaches the log from now on, of the engine, the scripts and the plugins, with its message as the log prints it, on the thread that writes the record, until its owner ends. The sink neither writes to the log nor adds or removes sinks.
    HaylenResult (*addSink)(void* self, HaylenCallback sink, const HaylenCoreLogSinkOptions* options, HaylenError* error);
} HaylenCoreLogTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenCoreMemoryTable`.
static const char HAYLEN_CORE_MEMORY_SERVICE[] = "haylen.core.Memory";

// The accounting of the memory that plugins allocate themselves by category, which the statistics of the engine show next to the memory of the engine.
typedef struct HaylenCoreMemoryTable {
    // Counts bytes that a plugin allocated, or released with a negative count, under a category, such as `maps.tiles`.
    void (*track)(void* self, HaylenName category, int64_t bytes);
    // Returns the memory of a category.
    HaylenResult (*getUsage)(void* self, HaylenName category, HaylenCoreMemoryUsage* result, HaylenError* error);
    // Hands the memory of every category that a plugin counted bytes under to the sink, one category at a time.
    void (*listUsages)(void* self, HaylenSink usages);
} HaylenCoreMemoryTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenCoreProcessTable`.
static const char HAYLEN_CORE_PROCESS_SERVICE[] = "haylen.core.Process";

// The process that plays the apps, which outlives every engine that it makes.
typedef struct HaylenCoreProcessTable {
    // Ends the process before its first engine starts, with the exit status and the reason that the log keeps, such as a store client that starts the app again through itself. Only the start of a plugin of the process and the hooks of the launch phases end the process, which ends once the hook that asked returns.
    HaylenResult (*exit)(void* self, int32_t status, HaylenString reason, HaylenError* error);
    // Keeps an engine running until the owner ends, and starts one when none runs, such as for the car display of CarPlay, a media service that a car connects to or a message from a watch. The engine runs while a hold or a window lasts, also without a window, and the app reads the reason of the oldest hold that lasts as the reason it started. A hold never keeps a process that the system ends.
    HaylenResult (*holdEngine)(void* self, HaylenString reason, HaylenOwner owner, HaylenError* error);
} HaylenCoreProcessTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenCorePluginParametersTable`.
static const char HAYLEN_CORE_PLUGIN_PARAMETERS_SERVICE[] = "haylen.core.PluginParameters";

// The values of the parameters of the plugins whose engine parts the program of the process holds, which the kernel provides from the start of the process, before any package opens, so a plugin of the process reads them in its start as a plugin of an engine does.
typedef struct HaylenCorePluginParametersTable {
    // Returns the values of the parameters of a plugin, a map of each name to its value over the defaults of `plugin.json`, with the secret parameters that the plugin ships in the program of the app, and an empty map for a plugin without parameters.
    HaylenResult (*get)(void* self, HaylenString plugin, HaylenVariant* result, HaylenError* error);
} HaylenCorePluginParametersTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenCoreLifetimesTable`.
static const char HAYLEN_CORE_LIFETIMES_SERVICE[] = "haylen.core.Lifetimes";

// The owners of what plugins register, each one a lifetime of the kernel. When an owner ends, every registration, listener, sink, task and hold made under it ends and its callbacks are released once, on the frame thread. An owner of 0 belongs to nothing and never ends.
typedef struct HaylenCoreLifetimesTable {
    // Makes an owner, which lasts until it is ended or its parent ends.
    HaylenResult (*create)(void* self, const HaylenCoreLifetimesOptions* options, HaylenOwner* result, HaylenError* error);
    // Ends an owner with the owners made under it, which releases the callbacks of everything registered under them. Ending an owner that ended already does nothing.
    void (*end)(void* self, HaylenOwner target);
    // Marks an owner that is about to end, such as the owner of a script while the code that takes its place runs. A registry that holds one entry for each name lets another entry take a name of an owner that retires, whose own entry answers again if the other one leaves first. Marking an owner that ended does nothing.
    void (*retire)(void* self, HaylenOwner target);
    // Takes the mark of `retire` back from an owner that stays, such as the owner of a script whose new code failed. It does nothing for an owner without the mark or one that ended.
    void (*cancelRetirement)(void* self, HaylenOwner target);
    // Tells whether an owner ended.
    bool (*isEnded)(void* self, HaylenOwner target);
    // Tells whether an owner carries the mark of `retire`, which a registry of a plugin asks before it refuses a name that an entry of the owner holds.
    bool (*isRetiring)(void* self, HaylenOwner target);
    // Calls a callback once on the frame thread when an owner ends and releases it then, so the provider of a registry ends the entries of an owner with it.
    HaylenResult (*addEndAction)(void* self, HaylenOwner target, HaylenCallback callback, HaylenHandle* result, HaylenError* error);
    // Removes an action before its owner ends and releases its callback at once, so an owner that lives long keeps nothing of a registration that left before it. Removing an action that ran or left does nothing.
    void (*removeEndAction)(void* self, HaylenHandle action);
} HaylenCoreLifetimesTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenCoreTypesTable`.
static const char HAYLEN_CORE_TYPES_SERVICE[] = "haylen.core.Types";

// The type registry of the engine, which the inspector, tweens by property, serializers and the bindings of every language read: a plugin registers its types with their properties, methods and events, and reads and writes the properties of any registered type by their names, found once.
typedef struct HaylenCoreTypesTable {
    // Registers a type for the engine that runs, whose properties and methods the accessors read, write and call, and returns its id. The type lasts as long as the engine.
    HaylenResult (*add)(void* self, const HaylenCoreTypesDefinition* definition, HaylenObject accessors, uint32_t* result, HaylenError* error);
    // Finds a registered type by its name, such as `Camera2D` or `maps.MapView`.
    HaylenResult (*find)(void* self, HaylenString name, uint32_t* result, HaylenError* error);
    // Describes a registered type, so a binding turns the fields of an event into a table of its language and a tool lists what an object has. The texts and the lists stay valid until the next call of the service.
    HaylenResult (*describe)(void* self, uint32_t type, HaylenCoreTypesDescription* result, HaylenError* error);
    // Finds a property of a type or of one of its bases once, so later reads and writes name it by its id without looking it up.
    HaylenResult (*findProperty)(void* self, uint32_t type, HaylenString name, uint32_t* result, HaylenError* error);
    // Finds a method of a type or of one of its bases once.
    HaylenResult (*findMethod)(void* self, uint32_t type, HaylenString name, uint32_t* result, HaylenError* error);
    // Reads a property of an object, whose text and whose object stay valid until the next call of the service. An object that it hands out changes only through `write` and `invoke`, which check it, never through its address.
    HaylenResult (*read)(void* self, HaylenInstance target, uint32_t property, HaylenVariant* result, HaylenError* error);
    // Writes a property of an object. The object that an event delivery hands out is read-only. A property that refers to an object takes null for none, and an object inside a list or a map fails with `invalid`, since nothing keeps an object.
    HaylenResult (*write)(void* self, HaylenInstance target, uint32_t property, HaylenVariant value, HaylenError* error);
    // Calls a method of an object, whose result, with its text and its object, stays valid until the next call of the service.
    HaylenResult (*invoke)(void* self, HaylenInstance target, uint32_t method, const HaylenVariant* arguments, size_t argumentsCount, HaylenVariant* result, HaylenError* error);
} HaylenCoreTypesTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenCoreEventsTable`.
static const char HAYLEN_CORE_EVENTS_SERVICE[] = "haylen.core.Events";

// The event bus of the engine: plugins hear the events of the engine, of other plugins and of the app by the ids of their types, with owners and priorities, and publish the events of their own types. One listener that fails keeps no other from hearing the event.
typedef struct HaylenCoreEventsTable {
    // Listens to the events of a registered event type, delivered on the frame thread.
    HaylenResult (*listen)(void* self, uint32_t type, HaylenCallback listener, const HaylenCoreEventsListenOptions* options, HaylenError* error);
    // Delivers an event of a type that a plugin registered right away.
    HaylenResult (*emit)(void* self, HaylenInstance event, HaylenString channel, bool* result, HaylenError* error);
    // Consumes the event that reaches the listener that calls it, so the listeners after it skip it.
    HaylenResult (*consume)(void* self, HaylenError* error);
} HaylenCoreEventsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenCoreJobsTable`.
static const char HAYLEN_CORE_JOBS_SERVICE[] = "haylen.core.Jobs";

// The job system of the engine, which runs the work of plugins on the task pool and the I/O pool, one job after another on serial queues and after the jobs it names, so a plugin never makes threads of its own for engine work. A job is an asynchronous operation: its completion reaches the frame thread once, and its handle cancels it.
typedef struct HaylenCoreJobsTable {
    // Runs work on a pool, which never runs on the frame thread except on the web, where one thread runs every job. The work of a job is released on the frame thread once the job ended.
    HaylenResult (*schedule)(void* self, HaylenCallback work, const HaylenCoreJobsOptions* options, HaylenHandle* result, HaylenError* error);
    // Fails the job whose work calls it, with the sentence of the failure, which its completion receives.
    HaylenResult (*fail)(void* self, HaylenString message, HaylenError* error);
    // Cancels a job that has not started, whose completion then receives `cancelled`. A job that started runs to its end.
    HaylenResult (*cancel)(void* self, HaylenHandle job, HaylenError* error);
    // Makes a serial queue, which runs its jobs one at a time in the order they were scheduled.
    HaylenResult (*createQueue)(void* self, const HaylenCoreJobsQueueOptions* options, HaylenHandle* result, HaylenError* error);
    // Lets a serial queue go once its jobs ended.
    HaylenResult (*destroyQueue)(void* self, HaylenHandle queue, HaylenError* error);
} HaylenCoreJobsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenCoreExecutorTable`.
static const char HAYLEN_CORE_EXECUTOR_SERVICE[] = "haylen.core.Executor";

// The threads that run the jobs of every engine of the process, which a plugin of the process provides where a platform or an app keeps pools of threads of its own, such as a console that gives each kind of work cores of its own. The job system of each engine keeps its queues, the order of its jobs and their cancellation, and hands the executor one turn of a pool at a time, in which a thread of the pool runs the next job that waits there.
typedef struct HaylenCoreExecutorTable {
    // Returns how many threads run the turns of a pool at once, which the job system splits parallel work by.
    uint32_t (*getWorkerCount)(void* self, uint32_t pool);
    // Runs a turn of a pool on one of its threads. The executor invokes the turn once on that thread and releases it there after the invocation returns, or releases it without invoking it once the executor stops, and the job system that posted it waits for that release before it stops, so the executor runs or releases every turn it took. A post that fails takes no turn, which stays with the caller.
    HaylenResult (*post)(void* self, uint32_t pool, HaylenCallback turn, HaylenError* error);
} HaylenCoreExecutorTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenCoreErrorScreensTable`.
static const char HAYLEN_CORE_ERROR_SCREENS_SERVICE[] = "haylen.core.ErrorScreens";

// The screens that plugins add, which show the error that stopped the app in place of the screen that the engine draws. The screen added last shows each error, the screen of the engine shows while no plugin added one, and it shows in place of a screen whose function fails, with the failure in the log. A screen hears the input of the player through `haylen.input.Filters` and copies the report through `haylen.platform.Clipboard`.
typedef struct HaylenCoreErrorScreensTable {
    // Adds a screen under an owner, whose end removes it. It shows the next error, and the error that shows while it comes keeps its screen.
    HaylenResult (*add)(void* self, HaylenObject screen, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a screen. A screen that shows hides first, and the screen added before it, or the screen of the engine, shows in its place.
    HaylenResult (*remove)(void* self, HaylenHandle screen, HaylenError* error);
    // Does what the person asked on the screen that shows. Fails with `unsupported` while no error shows, for `back` in an app that does not recover from its errors and for `close` in an app that no other app launched.
    HaylenResult (*perform)(void* self, uint32_t action, HaylenError* error);
} HaylenCoreErrorScreensTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenCoreFramesTable`.
static const char HAYLEN_CORE_FRAMES_SERVICE[] = "haylen.core.Frames";

// The frames of the engine: the requests of frames of an app that redraws on change, the completeness of the frame that draws, and the markers of the frame, which any thread reads, such as the profiler of a GPU that names its captures by frame.
typedef struct HaylenCoreFramesTable {
    // Asks an app that redraws on change for the next frame for an owner whose drawing moves by itself. The owner asks again in every frame while what it shows moves, and a request whose owner ended before the next frame lapses.
    HaylenResult (*requestFrame)(void* self, HaylenOwner target, HaylenError* error);
    // Asks an app that redraws on change for the frame that comes once the seconds passed, for an owner whose drawing changes at a known moment, such as a caret that blinks, so the frames between draw nothing. An owner holds one such request, at the earliest moment it asked for, which lapses once the frame comes or the owner ends. The seconds count only while the app could draw.
    HaylenResult (*requestFrameAfter)(void* self, HaylenOwner target, double seconds, HaylenError* error);
    // Marks the frame that draws as incomplete, from a hook of a stage that draws, so the platform keeps showing its splash screen and an app that redraws on change draws the next frame.
    void (*markIncomplete)(void* self);
    // Returns where the engine is in its frames.
    void (*getMarker)(void* self, HaylenCoreFramesMarker* result);
} HaylenCoreFramesTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenCoreProfilerTable`.
static const char HAYLEN_CORE_PROFILER_SERVICE[] = "haylen.core.Profiler";

// The profiler of the frame thread, whose zones the statistics of the engine show and whose sinks receive every zone that closes, such as a profiler of a plugin that sends them to a tool.
typedef struct HaylenCoreProfilerTable {
    // Opens a zone of the frame thread inside the zone that is open.
    HaylenResult (*beginZone)(void* self, HaylenString name, HaylenError* error);
    // Closes the zone that `beginZone` opened last.
    HaylenResult (*endZone)(void* self, HaylenError* error);
    // Adds a sink that receives every zone that closes on the frame thread, of the engine, the scripts and the plugins.
    HaylenResult (*addSink)(void* self, HaylenCallback sink, const HaylenCoreProfilerSinkOptions* options, HaylenError* error);
} HaylenCoreProfilerTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenCoreStartHoldsTable`.
static const char HAYLEN_CORE_START_HOLDS_SERVICE[] = "haylen.core.StartHolds";

// The holds of the start of the app: while a hold lasts, the engine and its plugins run frames and the app waits, such as while the content that it needs downloads or a plugin signs in, and the app starts in the first frame after the last hold ends.
typedef struct HaylenCoreStartHoldsTable {
    // Keeps the app from starting until the owner ends or the bound passes.
    HaylenResult (*hold)(void* self, const HaylenCoreStartHoldsOptions* options, HaylenError* error);
} HaylenCoreStartHoldsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenCoreSnapshotsTable`.
static const char HAYLEN_CORE_SNAPSHOTS_SERVICE[] = "haylen.core.Snapshots";

// The parts of the state of a simulation, which a network model, a replay or a tool saves at every step, takes back to a step it saved and compares between machines by the hash of each part. The engine plays no step itself: whoever runs the simulation names the steps. While it plays steps again after a restore, it marks the snapshots as resimulating, so the effects that cannot be taken back, such as sounds, do not repeat.
typedef struct HaylenCoreSnapshotsTable {
    // Adds a part under a name and an owner, whose end removes it. Every part that a step saved must still be there when the snapshots take the step back.
    HaylenResult (*add)(void* self, HaylenString name, HaylenObject part, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a part, so the snapshots no longer save it.
    HaylenResult (*remove)(void* self, HaylenHandle part, HaylenError* error);
    // Saves every part as the state of a step, in place of what the snapshots kept for the same step, and answers the hash of the whole state, which joins the hashes of the parts in the order of their names.
    HaylenResult (*save)(void* self, uint64_t step, uint64_t* result, HaylenError* error);
    // Takes every part back to the state that it saved for a step. It fails with `invalid` while a part that was added after the step holds no state of it.
    HaylenResult (*restore)(void* self, uint64_t step, HaylenError* error);
    // Forgets the states of the steps before one, such as the steps that every player confirmed, in the snapshots and in every part.
    HaylenResult (*discard)(void* self, uint64_t before, HaylenError* error);
    // Returns the hash of the whole state that the snapshots saved for a step.
    HaylenResult (*getHash)(void* self, uint64_t step, uint64_t* result, HaylenError* error);
    // Writes the hash of every part that the snapshots saved for a step, in the order of their names, which a model sends to another machine to find the parts that differ.
    HaylenResult (*getHashes)(void* self, uint64_t step, HaylenSink hashes, HaylenError* error);
    // Marks whether the steps that run now play again steps that already ran once, from a restore until the simulation caught up, so the effects that cannot be taken back, such as sounds, do not repeat. A change publishes `ResimulationChanged` on the event bus.
    HaylenResult (*setResimulating)(void* self, bool value, HaylenError* error);
    // Returns whether the steps that run now play again steps that already ran once, which a plugin that plays effects reads before it starts one.
    bool (*isResimulating)(void* self);
    // Marks whether the code that runs now is a step of the simulation, from its start to its end, so the checks of development tell where that code reads what differs between machines, such as the clock of the system or a random generator that no snapshot holds.
    void (*setSimulating)(void* self, bool value);
    // Returns whether the code that runs now is a step of the simulation, which a plugin reads before it hands out what differs between machines.
    bool (*isSimulating)(void* self);
} HaylenCoreSnapshotsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenCoreSnapshotStoresTable`.
static const char HAYLEN_CORE_SNAPSHOT_STORES_SERVICE[] = "haylen.core.SnapshotStores";

// The snapshots of further simulations of an app, each apart from those of `Snapshots`, which hold the one simulation of an ordinary game. A plugin that runs a second one, such as a match whose players all play in one app or a bot that tries its moves ahead, makes a store for it. The marks of `Snapshots` tell the engine about the steps of every simulation.
typedef struct HaylenCoreSnapshotStoresTable {
    // Makes a store without parts. It fails with `invalid` for more steps than a store keeps at once, which are 1024.
    HaylenResult (*create)(void* self, HaylenOwner owner, const HaylenCoreSnapshotStoresOptions* options, HaylenHandle* result, HaylenError* error);
    // Lets a store go with every part and every step that it holds.
    HaylenResult (*release)(void* self, HaylenHandle store, HaylenError* error);
    // Adds a part to a store under a name and an owner, whose end removes it, as the end of the store does.
    HaylenResult (*add)(void* self, HaylenHandle store, HaylenString name, HaylenObject part, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a part from a store, so the store no longer saves it.
    HaylenResult (*remove)(void* self, HaylenHandle store, HaylenHandle part, HaylenError* error);
    // Saves every part of a store as the state of a step, in place of what the store kept for the same step, and answers the hash of the whole state.
    HaylenResult (*save)(void* self, HaylenHandle store, uint64_t step, uint64_t* result, HaylenError* error);
    // Takes every part of a store back to the state that it saved for a step. It fails with `invalid` while a part that was added after the step holds no state of it.
    HaylenResult (*restore)(void* self, HaylenHandle store, uint64_t step, HaylenError* error);
    // Forgets the states of the steps before one in a store and in every part of it.
    HaylenResult (*discard)(void* self, HaylenHandle store, uint64_t before, HaylenError* error);
    // Returns the hash of the whole state that a store saved for a step.
    HaylenResult (*getHash)(void* self, HaylenHandle store, uint64_t step, uint64_t* result, HaylenError* error);
    // Writes the hash of every part that a store saved for a step, in the order of their names.
    HaylenResult (*getHashes)(void* self, HaylenHandle store, uint64_t step, HaylenSink hashes, HaylenError* error);
} HaylenCoreSnapshotStoresTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenCoreEmbeddingTable`.
static const char HAYLEN_CORE_EMBEDDING_SERVICE[] = "haylen.core.Embedding";

// The player of the process, which a platform runtime drives: it runs the launch phases, plays the package that the command line names or the bundled one, replaces the running app whenever a package restarts it, launches and returns from other apps, and plays one frame whenever the runtime asks. Every runtime of the engine and of a port calls it, and the events and the state of the platform reach the engine through the services of the platform.
typedef struct HaylenCoreEmbeddingTable {
    // Starts the plugins of the process and runs every launch phase up to this one that has not run, at the point of the platform that the phase names. Returns `false` once the process ends before its first app, because a plugin of the process asked for it or could not start, with the status of `getExitStatus`.
    bool (*launch)(void* self, uint32_t phase);
    // Creates the player of the process for the arguments of its command line, the first one being the program, once the window of the runtime exists.
    HaylenResult (*create)(void* self, const HaylenCoreEmbeddingOptions* options, HaylenError* error);
    // Starts the first app once the window is open and its graphics device started.
    HaylenResult (*start)(void* self, HaylenError* error);
    // Plays one frame of the seconds since the last one, which delivers the events that the platform posted since then first.
    void (*frame)(void* self, double seconds);
    // Pauses the app that plays because the embedder asks for it, such as the pause of a web editor. The app keeps its last frame on screen, and the engine sees it as suspended until `resume`. The background of the system reaches the engine as the `suspended` event of `haylen.platform.EventQueue` instead.
    void (*suspend)(void* self);
    // Resumes the app that `suspend` paused.
    void (*resume)(void* self);
    // Ends the app that plays and the player as the window closes.
    void (*destroy)(void* self);
    // Stops the plugins of the process in reverse order, where the platform reports the end of the process.
    void (*shutdown)(void* self);
    // Hands the listener every report of the player on the frame thread, from now on until its owner ends.
    HaylenResult (*listen)(void* self, HaylenCallback listener, const HaylenCoreEmbeddingListenOptions* options, HaylenError* error);
    // Returns the status that the last app quit with, or 1 when the engine could not start, which the process exits with.
    int32_t (*getExitStatus)(void* self);
} HaylenCoreEmbeddingTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenCoreBackgroundTasksTable`.
static const char HAYLEN_CORE_BACKGROUND_TASKS_SERVICE[] = "haylen.core.BackgroundTasks";

// The tasks that the system runs the app for in the background, such as a refresh that `BGTaskScheduler` of Apple platforms or WorkManager of Android scheduled. The plugin that scheduled a task adds it once the system wakes the app for it. Each task holds the engine for the reason `backgroundTask` until it ends, so an engine starts without a window for it when none runs and runs `source/background.lua` where the app has it, and the app hears `backgroundTaskStarted` and `backgroundTaskEnded`. A task ends when the app finishes it, when its seconds pass, which ends it as a failure before the system stops the app, when its plugin removes it because the system took its time back, or when its owner ends.
typedef struct HaylenCoreBackgroundTasksTable {
    // Starts a task under an owner, whose end expires it, and holds the engine for it.
    HaylenResult (*add)(void* self, HaylenObject task, const HaylenCoreBackgroundTasksDescription* description, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Ends a task whose time the system took back before the app finished it, such as from the expiration handler of `BGTask` or the stop of a worker of WorkManager, which the app hears as a task that expired. The system ended the task itself, so the task hears no finish.
    HaylenResult (*remove)(void* self, HaylenHandle task, HaylenError* error);
} HaylenCoreBackgroundTasksTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenCoreStageHooksTable`.
static const char HAYLEN_CORE_STAGE_HOOKS_SERVICE[] = "haylen.core.StageHooks";

// The hooks that plugins add to the stages of the frame while the app runs, such as the hooks of scripts, which run among the hooks that the definitions of plugins declare, placed by the same `before` and `after`. A hook runs from the next run of its stage on, and a hook that leaves runs no more, also within the run of its stage.
typedef struct HaylenCoreStageHooksTable {
    // Adds a hook to a stage under an owner, whose end removes it. Fails with `invalid` for a stage that the frame does not have and for a placement that contradicts the order of the other hooks of the stage, with a sentence that names the plugins.
    HaylenResult (*add)(void* self, HaylenString stage, const HaylenCoreStageHooksPlacement* placement, HaylenObject hook, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a hook, which runs no more.
    HaylenResult (*remove)(void* self, HaylenHandle hook, HaylenError* error);
} HaylenCoreStageHooksTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenCoreApplicationsTable`.
static const char HAYLEN_CORE_APPLICATIONS_SERVICE[] = "haylen.core.Applications";

// The kinds of apps that the language runtimes of the process run, such as an app of C# or of a small language of a plugin, which the kernel keeps. The `kind` of `haylen.json` names the kind of an app, and the player makes the application of an app whose kind a runtime added here, while the kinds `lua` and `cpp` are the applications that the program of the process makes itself.
typedef struct HaylenCoreApplicationsTable {
    // Adds the kind of the apps that a language runtime runs, under an owner whose end removes it, from the next app that the player starts on. Fails with `invalid` for a kind that is no name of lowercase letters and digits that starts with a letter, for `lua` and `cpp`, for a kind that another runtime added, for an entry that lies in no folder inside `source` of the package, and for a code that is no suffix of letters and digits after a dot or that is the suffix of the entry.
    HaylenResult (*add)(void* self, const HaylenCoreApplicationsDescription* description, HaylenObject application, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a kind of apps, so the apps of the kind that start from then on fail with a sentence that names it, while an app of the kind that runs keeps its application until it stops.
    HaylenResult (*remove)(void* self, HaylenHandle application, HaylenError* error);
} HaylenCoreApplicationsTable;

#ifdef __cplusplus
}
#endif
