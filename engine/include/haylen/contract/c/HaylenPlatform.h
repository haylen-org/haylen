// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `d99366ba85baef878d6795e9bdd1af71f8040f6aa36d389bfb7af09686820c39`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContractVersion.h"

#ifdef __cplusplus
extern "C" {
#endif

// The services of the platform of the engine, which the runtime of each platform provides for the capabilities it has and plugins extend: the audio of apps in the background, the network of the app, the screen that asks the person to turn the device, the size of a window without a desktop, the links that later processes of the app forward, the fonts of the system, the reports of native crashes and the displays that plugins show the app on.

// The orientation that the person turns the device to.
enum HaylenPlatformTurnScreenOrientation { HAYLEN_PLATFORM_TURN_SCREEN_ORIENTATION_LANDSCAPE = 0, HAYLEN_PLATFORM_TURN_SCREEN_ORIENTATION_PORTRAIT = 1 };

// What the screen shows.
typedef struct HaylenPlatformTurnScreenRequest {
    HaylenStruct header;
    uint32_t orientation;
    HaylenColor background;
    HaylenColor darkBackground;
} HaylenPlatformTurnScreenRequest;

// The id of the type of `HaylenPlatformTurnScreenRequest`, the hash of `haylen.platform.TurnScreen.Request`.
static const uint64_t HAYLEN_PLATFORM_TURN_SCREEN_REQUEST_TYPE = 0x14697359E56452A9ULL;

// A face of a font of the system.
typedef struct HaylenPlatformSystemFontsFace {
    HaylenStruct header;
    HaylenString name;
    HaylenString file;
    uint32_t index;
} HaylenPlatformSystemFontsFace;

// The id of the type of `HaylenPlatformSystemFontsFace`, the hash of `haylen.platform.SystemFonts.Face`.
static const uint64_t HAYLEN_PLATFORM_SYSTEM_FONTS_FACE_TYPE = 0xC5AFCC93430EFFE1ULL;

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

// The qualified name by which plugins provide and require the service whose table is `HaylenPlatformBackgroundAudioTable`.
static const char HAYLEN_PLATFORM_BACKGROUND_AUDIO_SERVICE[] = "haylen.platform.BackgroundAudio";

// The audio of an app in the background, on a platform that halts apps in the background unless they declare to the system that they play audio there, such as iOS and Android. The runtime of such a platform runs the frames of an app that plays there, so the mixer keeps its streams full.
typedef struct HaylenPlatformBackgroundAudioTable {
    // Answers whether the app declared to the system that it plays audio in the background, as its bundle or its manifest holds it.
    bool (*isDeclared)(void* self);
    // Keeps the frames of an app that plays audio in the background running there, or lets the system halt them, which the engine asks for only within what the app declared.
    void (*setEnabled)(void* self, bool value);
} HaylenPlatformBackgroundAudioTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPlatformNetworkTable`.
static const char HAYLEN_PLATFORM_NETWORK_SERVICE[] = "haylen.platform.Network";

// What the platform tells of the network of the app: why it blocked a connection and what the project of the app lacks for network access, which the failures of the sockets of the engine tell the person.
typedef struct HaylenPlatformNetworkTable {
    // Explains why the platform blocked the connection of a socket, such as one that Local Network Protection of Android drops, or answers an empty text.
    HaylenString (*explainBlockedSocket)(void* self, int64_t socket);
    // Answers the sentence that the network failures of the engine end with while the project of the app lacks what network access needs, or an empty text.
    HaylenString (*getRequirement)(void* self);
} HaylenPlatformNetworkTable;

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

// The qualified name by which plugins provide and require the service whose table is `HaylenPlatformWindowSizeTable`.
static const char HAYLEN_PLATFORM_WINDOW_SIZE_SERVICE[] = "haylen.platform.WindowSize";

// The size of a window that the app may ask for on a platform without a desktop to place it on, such as a window of visionOS in the space around the person.
typedef struct HaylenPlatformWindowSizeTable {
    // Asks the system for the size of the window, which the system may change within its own limits. The window reports the size it took as it resizes.
    void (*requestSize)(void* self, HaylenVec2 points);
} HaylenPlatformWindowSizeTable;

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
