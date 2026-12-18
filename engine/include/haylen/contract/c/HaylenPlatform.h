// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `dd11fa2b6b7584af2446423ed216737f77f27502b19e73d9064cce2b98a66f39`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContractVersion.h"

#ifdef __cplusplus
extern "C" {
#endif

// The services of the platform of the engine, which the runtime of each platform provides for the capabilities it has and plugins extend: the reports of native crashes and the displays that plugins show the app on.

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
    float scale;
    float refreshRate;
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

// The displays that plugins add to the displays of the engine, such as the car display of CarPlay or of Android Auto. A display of a plugin is listed and published like a display of the system, the app opens an output on it, and its input reaches the input of the engine with the id of the display. The displays of a plugin last for the whole process until the plugin removes them.
typedef struct HaylenPlatformDisplaysTable {
    // Adds a display, which the engine lists and publishes as connected in its next frame.
    HaylenResult (*add)(void* self, const HaylenPlatformDisplaysDescription* description, HaylenError* error);
    // Changes what a display tells, such as its size, its work area or its appearance, which the engine publishes as changed in its next frame.
    HaylenResult (*update)(void* self, const HaylenPlatformDisplaysDescription* description, HaylenError* error);
    // Tells whether a display shows the app now.
    HaylenResult (*setPresence)(void* self, HaylenString id, uint32_t presence, HaylenError* error);
    // Hands the engine an input that a display received, which reaches the input of the engine in its next frame.
    HaylenResult (*postInput)(void* self, HaylenString id, const HaylenPlatformDisplaysInput* input, HaylenError* error);
    // Removes a display, which ends its output as `disconnected` in the next frame of the engine.
    void (*remove)(void* self, HaylenString id);
} HaylenPlatformDisplaysTable;

#ifdef __cplusplus
}
#endif
