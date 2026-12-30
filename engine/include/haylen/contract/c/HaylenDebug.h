// The command "haylen engine contract" generates this file from `engine/contract/debug.json`, and the digest of the rest of the file is `308b7bddb2c7b8299fac28d9080e67147b72e0f5c82404c1316d65a0fbaec5d6`.
#pragma once

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The debug tools of the app, which the built-in plugin `haylen.debug` provides: the debug drawings over every canvas and view, the monitors that the statistics graph, the statistics of the engine, the developer console with its commands, the inspector of values and the windows of the debug tools.

// The kind of the canvas or view that a debug drawing draws into, which a drawer reads to draw only where it belongs, such as the shapes of a world never on the screen.
enum HaylenDebugDrawingDestination { HAYLEN_DEBUG_DRAWING_DESTINATION_WORLD = 0, HAYLEN_DEBUG_DRAWING_DESTINATION_SCREEN = 1, HAYLEN_DEBUG_DRAWING_DESTINATION_TARGET = 2, HAYLEN_DEBUG_DRAWING_DESTINATION_VIEW = 3 };

// What the number of a value counts.
enum HaylenDebugStatisticsUnit { HAYLEN_DEBUG_STATISTICS_UNIT_COUNT = 0, HAYLEN_DEBUG_STATISTICS_UNIT_SECONDS = 1, HAYLEN_DEBUG_STATISTICS_UNIT_BYTES = 2, HAYLEN_DEBUG_STATISTICS_UNIT_FRAMES_PER_SECOND = 3, HAYLEN_DEBUG_STATISTICS_UNIT_FLAG = 4 };

// One number of the statistics.
typedef struct HaylenDebugStatisticsValue {
    HaylenStruct header;
    HaylenString name;
    double number;
    uint32_t unit;
} HaylenDebugStatisticsValue;

// The id of the type of `HaylenDebugStatisticsValue`, the hash of `haylen.debug.Statistics.Value`.
static const uint64_t HAYLEN_DEBUG_STATISTICS_VALUE_TYPE = 0x456FC074EB3843D1ULL;

// What a line of the console did.
typedef struct HaylenDebugConsoleResult {
    HaylenStruct header;
    bool ok;
    HaylenString output;
} HaylenDebugConsoleResult;

// The id of the type of `HaylenDebugConsoleResult`, the hash of `haylen.debug.Console.Result`.
static const uint64_t HAYLEN_DEBUG_CONSOLE_RESULT_TYPE = 0xDBC703925B8164A1ULL;

// Where a debug drawing draws, which knows no dimension: the canvas or view that is open, in its own coordinates, where a renderer of 2D reads `x` and `y` and a renderer of 3D reads every axis. Each renderer implements it for what it draws into, and the drawings hand it to every drawer of a drawing that is on.
typedef struct HaylenDebugDebugDrawTable {
    // Returns the kind of the canvas or view that the drawing draws into.
    uint32_t (*getDestination)(void* self);
    // Returns the thickness of one unit of what shows the destination, a design unit of the screen or a pixel of a target, in the unit that the thicknesses of the lines take, so lines keep their thickness at any zoom. It is 1 in a view of 3D, whose thicknesses count in points of the screen.
    float (*getUnitSize)(void* self);
    // Draws a line.
    void (*drawLine)(void* self, HaylenVec3 from, HaylenVec3 to, float thickness, HaylenColor color);
    // Draws the lines between the points in order.
    void (*drawPolyline)(void* self, const HaylenVec3* points, size_t pointsCount, float thickness, HaylenColor color);
    // Draws the lines between the points in order and back to the first, such as the outline of a shape.
    void (*drawOutline)(void* self, const HaylenVec3* points, size_t pointsCount, float thickness, HaylenColor color);
    // Draws a filled circle.
    void (*drawCircle)(void* self, HaylenVec3 center, float radius, HaylenColor color);
    // Draws the outline of a circle.
    void (*drawRing)(void* self, HaylenVec3 center, float radius, float thickness, HaylenColor color);
    // Draws the part of a ring from one angle to the other, in radians, in the plane where the ring draws.
    void (*drawArc)(void* self, HaylenVec3 center, float radius, float thickness, float startAngle, float endAngle, HaylenColor color);
    // Draws a label of text at a point: in a canvas of 2D at the point in its coordinates, and in a view of 3D over the screen above the point in the world, where surfaces never hide it.
    void (*drawText)(void* self, HaylenVec3 position, HaylenString text, float size, HaylenColor color);
    // Sets whether what the drawer draws after the call hides behind the surfaces of a view of 3D, which starts on for every drawer. A canvas of 2D draws over everything it holds and ignores it.
    void (*setDepthTest)(void* self, bool enabled);
} HaylenDebugDebugDrawTable;

// A part of a debug drawing, such as the shapes of the physics worlds, which draws while its drawing is on.
typedef struct HaylenDebugDrawerTable {
    // Draws into the debug drawing of the canvas or view that is about to close.
    HaylenResult (*draw)(void* self, HaylenObject target, HaylenError* error);
} HaylenDebugDrawerTable;

// A value that the statistics sample once per frame and show with a graph of its recent history, such as the number of enemies or the size of a queue.
typedef struct HaylenDebugMonitorTable {
    // Returns the value of this frame.
    HaylenResult (*sample)(void* self, double* result, HaylenError* error);
} HaylenDebugMonitorTable;

// The handler of a command of the developer console.
typedef struct HaylenDebugConsoleCommandTable {
    // Runs the command with the arguments that the console checked and converted, and returns the text that the console prints. A failure fails the command with its message.
    HaylenResult (*run)(void* self, HaylenString arguments, HaylenString* result, HaylenError* error);
} HaylenDebugConsoleCommandTable;

// A root of the inspector that a plugin adds, such as the values of the runtime of a language, which lists and edits the values under it by the keys of a path after the name of the root.
typedef struct HaylenDebugInspectorRootTable {
    // Returns the short text that the list of the roots shows next to the name of the root, such as `3 objects`.
    HaylenResult (*summarize)(void* self, HaylenString* result, HaylenError* error);
    // Lists the values under a path inside the root. A path that leads nowhere fails with `invalid` and the sentence that says so.
    HaylenResult (*list)(void* self, HaylenString path, HaylenString* result, HaylenError* error);
    // Sets the value at a path inside the root from text. A path that leads nowhere or a text that the value cannot take fails with `invalid` and the sentence that says so.
    // The pointer may be null. A call then fails with `HAYLEN_RESULT_UNSUPPORTED`: "The value is read only."
    HaylenResult (*set)(void* self, HaylenString path, HaylenString value, HaylenError* error);
    // Shows on the screen the value at a path inside the root, which the person selected in the inspector, until another path follows, such as the box of an object of the scene. A root whose values show nowhere does nothing.
    // The pointer may be null. A call then does nothing.
    void (*highlight)(void* self, HaylenString path);
} HaylenDebugInspectorRootTable;

// A window of the debug tools, which shows in the debug layer of the UI, over every other layer, with the look of the debug theme, a title bar that moves it and closes it and a body that scrolls. The window gives the nodes of its body as the trees of `haylen.ui` and hears what they report.
typedef struct HaylenDebugWindowTable {
    // Returns the title of the window.
    HaylenString (*getTitle)(void* self);
    // Returns whether the window shows in this frame.
    bool (*isShown)(void* self);
    // Returns the revision of the body, which grows whenever the body changes, so the window builds its nodes again only then, and the nodes of the same ids keep what the person did to them, such as the place of a scroll.
    uint64_t (*getRevision)(void* self);
    // Returns the nodes of the body.
    HaylenResult (*getBody)(void* self, HaylenString* result, HaylenError* error);
    // Hears an event that a node of the body reported, such as the `click` of a button.
    HaylenResult (*hear)(void* self, HaylenString node, HaylenString event, HaylenError* error);
    // Hears that the person closed the window, which stops showing it.
    void (*close)(void* self);
} HaylenDebugWindowTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenDebugDrawingsTable`.
static const char HAYLEN_DEBUG_DRAWINGS_SERVICE[] = "haylen.debug.Drawings";

// The debug drawings, which draw over every canvas and view of the app by name while they are on, such as `physics2d` for the bodies of the physics worlds of 2D, `bounds2d` for the outlines of the sprites and `navigation3d` for the navigation meshes of 3D. A drawing is on or off by its name, and the drawers that plugins add draw it.
typedef struct HaylenDebugDrawingsTable {
    // Adds a drawer to a drawing by name, which several drawers may share, under an owner whose end removes it.
    HaylenResult (*add)(void* self, HaylenString name, HaylenObject drawer, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a drawer.
    HaylenResult (*remove)(void* self, HaylenHandle drawer, HaylenError* error);
    // Turns a drawing on by its name.
    void (*enable)(void* self, HaylenString name);
    // Turns a drawing off by its name.
    void (*disable)(void* self, HaylenString name);
    // Returns whether a drawing is on.
    bool (*isEnabled)(void* self, HaylenString name);
    // Turns every drawing off while any is on, and otherwise turns on every drawing that has a drawer, as the key of the drawings does.
    void (*toggle)(void* self);
    // Hands a debug drawing that a renderer opens, such as the one of a view of 3D, to every drawer of every drawing that is on, as the debug plugin does for each canvas of 2D, so a renderer of a plugin shows the drawings too.
    HaylenResult (*draw)(void* self, HaylenObject target, HaylenError* error);
    // Draws a label of text over the screen in the frame, which a renderer posts for each label of the debug drawing of a view that it projected onto the screen, so the debug plugin draws the labels over every canvas in the stage `haylen.stage.overlay` with the font of its windows.
    void (*drawLabel)(void* self, HaylenVec2 position, HaylenString text, float size, HaylenColor color);
} HaylenDebugDrawingsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenDebugInspectorRootsTable`.
static const char HAYLEN_DEBUG_INSPECTOR_ROOTS_SERVICE[] = "haylen.debug.InspectorRoots";

// The roots that plugins add to the inspector, which list after the roots of the scripts and before `objects`, and each of which takes the place of a root of the scripts with the same name while it lasts.
typedef struct HaylenDebugInspectorRootsTable {
    // Adds a root under a name and an owner whose end removes it.
    HaylenResult (*add)(void* self, HaylenString name, HaylenObject root, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a root.
    HaylenResult (*remove)(void* self, HaylenHandle root, HaylenError* error);
} HaylenDebugInspectorRootsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenDebugMonitorsTable`.
static const char HAYLEN_DEBUG_MONITORS_SERVICE[] = "haylen.debug.Monitors";

// The monitors that the statistics sample once per frame, at the end of the frame, and show by name with their history.
typedef struct HaylenDebugMonitorsTable {
    // Adds a monitor under a name, replacing the monitor of the same name, under an owner whose end removes it.
    HaylenResult (*add)(void* self, HaylenString name, HaylenObject monitor, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a monitor.
    HaylenResult (*remove)(void* self, HaylenHandle monitor, HaylenError* error);
} HaylenDebugMonitorsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenDebugConsoleCommandsTable`.
static const char HAYLEN_DEBUG_CONSOLE_COMMANDS_SERVICE[] = "haylen.debug.ConsoleCommands";

// The commands of the developer console, which the console checks and converts the arguments of before their handlers run.
typedef struct HaylenDebugConsoleCommandsTable {
    // Adds a command under an owner whose end removes it, which takes the place of the command of the same name until it leaves, so the command that it replaced answers again.
    HaylenResult (*add)(void* self, HaylenString name, HaylenString help, const HaylenString* parameters, size_t parametersCount, HaylenObject command, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a command.
    HaylenResult (*remove)(void* self, HaylenHandle command, HaylenError* error);
} HaylenDebugConsoleCommandsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenDebugStatisticsTable`.
static const char HAYLEN_DEBUG_STATISTICS_SERVICE[] = "haylen.debug.Statistics";

// The statistics of the engine, the numbers that the statistics window shows and that `debug.stats` hands scripts, such as the draw calls, the memory of the GPU and the slowest frames, which a plugin that follows the performance on the devices of the players reads when it needs them.
typedef struct HaylenDebugStatisticsTable {
    // Hands every number of the statistics to the sink, whose texts stay valid for the call of the sink. The numbers of rendering describe the last frame that the frame composer finished. A number that the app has nothing to tell of, such as the age of the input on a device that does not report it, is left out.
    HaylenResult (*read)(void* self, HaylenSink values, HaylenError* error);
} HaylenDebugStatisticsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenDebugConsoleTable`.
static const char HAYLEN_DEBUG_CONSOLE_SERVICE[] = "haylen.debug.Console";

// The developer console, which runs the commands of the engine, the plugins and the app from a line of text, such as `gold 50` or `say "Hello there"`, for the terminal of the development server, the web page and the app.
typedef struct HaylenDebugConsoleTable {
    // Runs one line and returns whether it worked and what it printed.
    void (*run)(void* self, HaylenString line, HaylenDebugConsoleResult* result);
} HaylenDebugConsoleTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenDebugInspectorTable`.
static const char HAYLEN_DEBUG_INSPECTOR_SERVICE[] = "haylen.debug.Inspector";

// The inspector, which lists and edits the values of the scenes, the autoloads, the watched values, the globals, the selection and the native objects of the app by path, such as `scenes.1`, and shows them in its window, in development runs and wherever the setting `debug.console` of `haylen.json` turns it on.
typedef struct HaylenDebugInspectorTable {
    // Shows or hides the window of the inspector, which only development runs and the setting `debug.console` of `haylen.json` allow.
    HaylenResult (*setVisible)(void* self, bool visible, HaylenError* error);
    // Returns whether the window of the inspector shows.
    bool (*isVisible)(void* self);
    // Lists the values at a path, or the roots for an empty path.
    HaylenResult (*list)(void* self, HaylenString path, HaylenString* result, HaylenError* error);
    // Sets the value at a path from text, through the same setter as the scripts, which may refuse it.
    HaylenResult (*set)(void* self, HaylenString path, HaylenString value, HaylenError* error);
} HaylenDebugInspectorTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenDebugWindowsTable`.
static const char HAYLEN_DEBUG_WINDOWS_SERVICE[] = "haylen.debug.Windows";

// The windows of the debug tools, such as the statistics and the inspector, which show in the debug layer of the UI in the order they were added.
typedef struct HaylenDebugWindowsTable {
    // Adds a window under an owner whose end removes it.
    HaylenResult (*add)(void* self, HaylenObject window, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a window.
    HaylenResult (*remove)(void* self, HaylenHandle window, HaylenError* error);
} HaylenDebugWindowsTable;

#ifdef __cplusplus
}
#endif
