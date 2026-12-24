#include "LevelPlugin.h"

#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenGraphics2D.h"
#include "haylen/contract/c/HaylenTiled.h"

// The services that the plugin requires and the stages of the frame that it hooks.
enum { LEVELS_REQUIREMENTS = 3, LEVELS_STAGES = 2 };

// What the plugin keeps for one engine, which its definition points to: the services that it provides and requires, its hooks, the drawing of its map, the layer that draws and the place of the camera.
typedef struct LevelsState {
    HaylenServiceProvision provisions[1];
    HaylenServiceRequirement requirements[LEVELS_REQUIREMENTS];
    HaylenStageHook stages[LEVELS_STAGES];
    HaylenObject maps;
    HaylenObject tileMaps;
    HaylenObject canvases;
    HaylenHandle drawing;
    const char* layer;
    HaylenVec2 camera;
} LevelsState;

static HaylenString levelsText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

// The drawing holds its map, so the plugin lets the handle of the map go at once.
static HaylenResult levelsOpen(void* self, const char* path, HaylenError* error) {
    LevelsState* state = (LevelsState*)self;
    const HaylenTiledMaps2DTable* maps = (const HaylenTiledMaps2DTable*)state->maps.table;
    const HaylenGraphics2DTileMaps2DTable* tileMaps = (const HaylenGraphics2DTileMaps2DTable*)state->tileMaps.table;
    HaylenGraphics2DTileMaps2DOptions options;
    HaylenResult result = HAYLEN_RESULT_OK;
    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_GRAPHICS2D_TILE_MAPS2D_OPTIONS_TYPE;
    result = maps->load(state->maps.self, levelsText(path), 0, &options.map, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    result = tileMaps->create(state->tileMaps.self, 0, &options, &state->drawing, error);
    maps->release(state->maps.self, options.map, NULL);
    return result;
}

static void levelsShow(void* self, const char* layer) {
    LevelsState* state = (LevelsState*)self;
    state->layer = layer;
}

static void levelsLook(void* self, float x, float y) {
    LevelsState* state = (LevelsState*)self;
    state->camera.x = x;
    state->camera.y = y;
}

static HaylenResult levelsUpdate(void* self, const HaylenStageContext* context, HaylenError* error) {
    const LevelsState* state = (const LevelsState*)self;
    const HaylenGraphics2DTileMaps2DTable* tileMaps = (const HaylenGraphics2DTileMaps2DTable*)state->tileMaps.table;
    return state->drawing == 0 ? HAYLEN_RESULT_OK : tileMaps->update(state->tileMaps.self, state->drawing, (float)context->delta, error);
}

static HaylenResult levelsRender(void* self, const HaylenStageContext* context, HaylenError* error) {
    const LevelsState* state = (const LevelsState*)self;
    const HaylenGraphics2DCanvases2DTable* canvases = (const HaylenGraphics2DCanvases2DTable*)state->canvases.table;
    const HaylenGraphics2DTileMaps2DTable* tileMaps = (const HaylenGraphics2DTileMaps2DTable*)state->tileMaps.table;
    HaylenGraphics2DCanvases2DCamera camera;
    HaylenGraphics2DCanvases2DCanvas canvas;
    HaylenGraphics2DTileMaps2DDraw draw;
    HaylenResult result = HAYLEN_RESULT_OK;
    (void)context;
    if (state->drawing == 0) {
        return HAYLEN_RESULT_OK;
    }

    memset(&camera, 0, sizeof camera);
    camera.header.type = HAYLEN_GRAPHICS2D_CANVASES2D_CAMERA_TYPE;
    camera.position = state->camera;
    camera.zoom = 1.0F;
    memset(&canvas, 0, sizeof canvas);
    canvas.header.type = HAYLEN_GRAPHICS2D_CANVASES2D_CANVAS_TYPE;
    result = canvases->beginWorld(state->canvases.self, &camera, &canvas, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    memset(&draw, 0, sizeof draw);
    draw.header.type = HAYLEN_GRAPHICS2D_TILE_MAPS2D_DRAW_TYPE;
    draw.mapLayer = levelsText(state->layer);
    return tileMaps->draw(state->tileMaps.self, state->drawing, &draw, error);
}

static HaylenResult levelsStart(void* self, const HaylenKernel* kernel, HaylenError* error) {
    (void)self;
    (void)kernel;
    (void)error;
    return HAYLEN_RESULT_OK;
}

static void levelsStop(void* self) {
    const LevelsState* state = (const LevelsState*)self;
    const HaylenGraphics2DTileMaps2DTable* tileMaps = (const HaylenGraphics2DTileMaps2DTable*)state->tileMaps.table;
    if (state->drawing != 0) {
        tileMaps->release(state->tileMaps.self, state->drawing, NULL);
    }
}

static void levelsRelease(void* self) {
    free(self);
}

// The state of each definition holds everything that the definition points to, which `levelsRelease` frees.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_levels(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static const TestLevelsTable table = {levelsOpen, levelsShow, levelsLook};
    LevelsState* state = (LevelsState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->layer = "";
    state->provisions[0].service = levelsText(TEST_LEVELS_SERVICE);
    state->provisions[0].object.table = &table;
    state->provisions[0].object.self = state;

    state->requirements[0].service = levelsText(HAYLEN_TILED_MAPS2D_SERVICE);
    state->requirements[0].resolved = &state->maps;
    state->requirements[1].service = levelsText(HAYLEN_GRAPHICS2D_TILE_MAPS2D_SERVICE);
    state->requirements[1].resolved = &state->tileMaps;
    state->requirements[2].service = levelsText(HAYLEN_GRAPHICS2D_CANVASES2D_SERVICE);
    state->requirements[2].resolved = &state->canvases;

    state->stages[0].stage = levelsText(HAYLEN_STAGE_UPDATE);
    state->stages[0].run = levelsUpdate;
    state->stages[1].stage = levelsText(HAYLEN_STAGE_RENDER);
    state->stages[1].run = levelsRender;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = levelsText("c-levels");
    definition->name = levelsText("Levels of C");
    definition->version = levelsText("1.0.0");
    definition->provisions = state->provisions;
    definition->provisionCount = 1;
    definition->requirements = state->requirements;
    definition->requirementCount = LEVELS_REQUIREMENTS;
    definition->stages = state->stages;
    definition->stageCount = LEVELS_STAGES;
    definition->self = state;
    definition->start = levelsStart;
    definition->stop = levelsStop;
    definition->release = levelsRelease;
    return HAYLEN_RESULT_OK;
}
