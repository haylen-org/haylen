#include "MarkersPlugin.h"

#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenDebug.h"

// What the plugin keeps for one engine, which its definition points to.
typedef struct MarkersState {
    HaylenServiceRequirement requirements[1];
    HaylenObject drawings;
    HaylenHandle drawer;
} MarkersState;

static HaylenString markersText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

static HaylenResult markersDraw(void* self, HaylenObject target, HaylenError* error) {
    static const HaylenVec3 corners[4] = {{-1.0F, 0.0F, -1.0F}, {1.0F, 0.0F, -1.0F}, {1.0F, 0.0F, 1.0F}, {-1.0F, 0.0F, 1.0F}};
    static const HaylenColor color = {1.0F, 0.8F, 0.2F, 1.0F};
    const HaylenDebugDebugDrawTable* draw = (const HaylenDebugDebugDrawTable*)target.table;
    (void)self;
    (void)error;
    if (draw->getDestination(target.self) != HAYLEN_DEBUG_DRAWING_DESTINATION_VIEW) {
        return HAYLEN_RESULT_OK;
    }

    draw->setDepthTest(target.self, false);
    draw->drawOutline(target.self, corners, 4, 2.0F * draw->getUnitSize(target.self), color);
    return HAYLEN_RESULT_OK;
}

static HaylenResult markersStart(void* self, const HaylenKernel* kernel, HaylenError* error) {
    static const HaylenDebugDrawerTable drawerTable = {markersDraw};
    MarkersState* state = (MarkersState*)self;
    const HaylenDebugDrawingsTable* drawings = (const HaylenDebugDrawingsTable*)state->drawings.table;
    const HaylenObject drawer = {&drawerTable, state};
    (void)kernel;
    return drawings->add(state->drawings.self, markersText("goals"), drawer, 0, &state->drawer, error);
}

static void markersStop(void* self) {
    const MarkersState* state = (const MarkersState*)self;
    const HaylenDebugDrawingsTable* drawings = (const HaylenDebugDrawingsTable*)state->drawings.table;
    drawings->remove(state->drawings.self, state->drawer, NULL);
}

HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_markers(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    MarkersState* state = (MarkersState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->requirements[0].service = markersText(HAYLEN_DEBUG_DRAWINGS_SERVICE);
    state->requirements[0].resolved = &state->drawings;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = markersText("c-markers");
    definition->name = markersText("Markers of C");
    definition->version = markersText("1.0.0");
    definition->requirements = state->requirements;
    definition->requirementCount = 1;
    definition->self = state;
    definition->start = markersStart;
    definition->stop = markersStop;
    definition->release = free;
    return HAYLEN_RESULT_OK;
}
