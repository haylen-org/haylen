// The command "haylen engine contract" generates this file from `engine/contract/debug.json`, and the digest of the rest of the file is `8db19844e02731dba634b095fc3aa7118e9bbdad3f3c324881641e6402ebd9e7`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContractVersion.h"

#ifdef __cplusplus
extern "C" {
#endif

// The debug tools of the app, which the built-in plugin `haylen.debug` provides: the debug drawings over every canvas and view, the monitors that the statistics graph, the developer console with its commands, the inspector of values and the windows of the debug tools.

// The kind of the canvas or view that a debug drawing draws into, which a drawer reads to draw only where it belongs, such as the shapes of a world never on the screen.
enum HaylenDebugDrawingDestination { HAYLEN_DEBUG_DRAWING_DESTINATION_WORLD = 0, HAYLEN_DEBUG_DRAWING_DESTINATION_SCREEN = 1, HAYLEN_DEBUG_DRAWING_DESTINATION_TARGET = 2 };

// Where a debug drawing draws, which knows no dimension: the canvas or view that is open, in its own coordinates, where a renderer of 2D reads `x` and `y` and a renderer of 3D reads every axis. Each renderer implements it for what it draws into, and the drawings hand it to every drawer of a drawing that is on.
typedef struct HaylenDebugDebugDrawTable {
    // Returns the kind of the canvas or view that the drawing draws into.
    uint32_t (*getDestination)(void* self);
    // Returns the length in the coordinates of the destination of one unit of what shows it, a design unit of the screen or a pixel of a target, so lines keep their thickness at any zoom.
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
} HaylenDebugDebugDrawTable;

// A part of a debug drawing, such as the shapes of the physics worlds, which draws while its drawing is on.
typedef struct HaylenDebugDrawerTable {
    // Draws into the debug drawing of the canvas or view that is about to close.
    HaylenResult (*draw)(void* self, HaylenObject target, HaylenError* error);
} HaylenDebugDrawerTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenDebugDrawingsTable`.
static const char HAYLEN_DEBUG_DRAWINGS_SERVICE[] = "haylen.debug.Drawings";

// The debug drawings, which draw over every canvas and view of the app by name while they are on, such as `physics2d` for the bodies of the physics worlds and `bounds2d` for the outlines of the sprites. A drawing is on or off by its name, and the drawers that plugins add draw it.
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
} HaylenDebugDrawingsTable;

#ifdef __cplusplus
}
#endif
