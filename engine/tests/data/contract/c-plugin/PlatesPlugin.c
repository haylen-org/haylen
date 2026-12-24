#include "PlatesPlugin.h"

#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenGraphics2D.h"

// The services that the plugin requires.
enum { PLATES_REQUIREMENTS = 3 };

// What the plugin keeps for one engine, which its definition points to: the service that it provides, the ones that it requires and the path with the list that draws it.
typedef struct PlatesState {
    HaylenServiceProvision provisions[1];
    HaylenServiceRequirement requirements[PLATES_REQUIREMENTS];
    HaylenObject paths;
    HaylenObject lists;
    HaylenObject canvases;
    HaylenHandle path;
    HaylenHandle list;
} PlatesState;

// The outlines and points that a sink counted.
typedef struct PlatesCount {
    size_t outlines;
    size_t points;
} PlatesCount;

static HaylenString platesText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

// Fills the commands of a plate of 120 by 80 units, whose right side bulges and whose hole is the one arc.
static void platesShape(HaylenGraphics2DPaths2DCommands* commands, HaylenGraphics2DPaths2DArc* hole, float radius) {
    static const uint32_t verbs[7] = {
        HAYLEN_GRAPHICS2D_PATHS2D_VERB_MOVE, HAYLEN_GRAPHICS2D_PATHS2D_VERB_LINE, HAYLEN_GRAPHICS2D_PATHS2D_VERB_CUBIC, HAYLEN_GRAPHICS2D_PATHS2D_VERB_QUADRATIC, HAYLEN_GRAPHICS2D_PATHS2D_VERB_CLOSE, HAYLEN_GRAPHICS2D_PATHS2D_VERB_ARC, HAYLEN_GRAPHICS2D_PATHS2D_VERB_CLOSE,
    };
    static const HaylenVec2 points[7] = {{0.0F, 0.0F}, {100.0F, 0.0F}, {140.0F, 20.0F}, {140.0F, 60.0F}, {100.0F, 80.0F}, {50.0F, 100.0F}, {0.0F, 80.0F}};
    const HaylenVec2 middle = {55.0F, 40.0F};
    memset(hole, 0, sizeof *hole);
    hole->header.type = HAYLEN_GRAPHICS2D_PATHS2D_ARC_TYPE;
    hole->center = middle;
    hole->radius = radius;
    hole->sweep = 6.2831853F;
    memset(commands, 0, sizeof *commands);
    commands->header.type = HAYLEN_GRAPHICS2D_PATHS2D_COMMANDS_TYPE;
    commands->verbs = verbs;
    commands->verbsCount = 7;
    commands->points = points;
    commands->pointsCount = 7;
    commands->arcs = hole;
    commands->arcsCount = 1;
}

static HaylenResult platesFill(const PlatesState* state, HaylenError* error) {
    const HaylenGraphics2DDrawLists2DTable* lists = (const HaylenGraphics2DDrawLists2DTable*)state->lists.table;
    const HaylenColor steel = {0.4F, 0.5F, 0.6F, 1.0F};
    const HaylenVec2 place = {40.0F, 30.0F};
    const HaylenVec2 whole = {1.0F, 1.0F};
    HaylenGraphics2DDrawLists2DPathFill fill;
    memset(&fill, 0, sizeof fill);
    fill.header.type = HAYLEN_GRAPHICS2D_DRAW_LISTS2D_PATH_FILL_TYPE;
    fill.color = steel;
    fill.fillRule = HAYLEN_GRAPHICS2D_DRAW_LISTS2D_FILL_RULE_EVEN_ODD;
    fill.position = place;
    fill.scale = whole;
    return lists->addPathFill(state->lists.self, state->list, state->path, &fill, error);
}

static HaylenResult platesStroke(const PlatesState* state, HaylenError* error) {
    static const float dashes[2] = {8.0F, 4.0F};
    const HaylenGraphics2DDrawLists2DTable* lists = (const HaylenGraphics2DDrawLists2DTable*)state->lists.table;
    const HaylenColor white = {1.0F, 1.0F, 1.0F, 1.0F};
    const HaylenVec2 place = {40.0F, 30.0F};
    const HaylenVec2 whole = {1.0F, 1.0F};
    HaylenGraphics2DDrawLists2DPathStroke stroke;
    memset(&stroke, 0, sizeof stroke);
    stroke.header.type = HAYLEN_GRAPHICS2D_DRAW_LISTS2D_PATH_STROKE_TYPE;
    stroke.width = 3.0F;
    stroke.color = white;
    stroke.join = HAYLEN_GRAPHICS2D_DRAW_LISTS2D_JOIN_ROUND;
    stroke.cap = HAYLEN_GRAPHICS2D_DRAW_LISTS2D_CAP_ROUND;
    stroke.dashes = dashes;
    stroke.dashesCount = 2;
    stroke.position = place;
    stroke.scale = whole;
    return lists->addPathStroke(state->lists.self, state->list, state->path, &stroke, error);
}

static HaylenResult platesMake(void* self, HaylenOwner owner, float hole, HaylenError* error) {
    PlatesState* state = (PlatesState*)self;
    const HaylenGraphics2DPaths2DTable* paths = (const HaylenGraphics2DPaths2DTable*)state->paths.table;
    const HaylenGraphics2DDrawLists2DTable* lists = (const HaylenGraphics2DDrawLists2DTable*)state->lists.table;
    HaylenGraphics2DPaths2DArc arc;
    HaylenGraphics2DPaths2DCommands commands;
    HaylenGraphics2DDrawLists2DOptions options;
    HaylenResult result = HAYLEN_RESULT_OK;
    platesShape(&commands, &arc, hole);
    result = paths->create(state->paths.self, owner, &commands, &state->path, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_GRAPHICS2D_DRAW_LISTS2D_OPTIONS_TYPE;
    options.capacity = 2;
    result = lists->create(state->lists.self, owner, &options, &state->list, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    result = platesFill(state, error);
    return result == HAYLEN_RESULT_OK ? platesStroke(state, error) : result;
}

static HaylenResult platesDraw(void* self, HaylenError* error) {
    const PlatesState* state = (const PlatesState*)self;
    const HaylenGraphics2DCanvases2DTable* canvases = (const HaylenGraphics2DCanvases2DTable*)state->canvases.table;
    HaylenGraphics2DCanvases2DCanvas canvas;
    HaylenResult result = HAYLEN_RESULT_OK;
    memset(&canvas, 0, sizeof canvas);
    canvas.header.type = HAYLEN_GRAPHICS2D_CANVASES2D_CANVAS_TYPE;
    result = canvases->beginScreen(state->canvases.self, &canvas, error);
    return result == HAYLEN_RESULT_OK ? canvases->draw(state->canvases.self, state->list, error) : result;
}

static HaylenResult platesCut(void* self, float hole, HaylenError* error) {
    const PlatesState* state = (const PlatesState*)self;
    const HaylenGraphics2DPaths2DTable* paths = (const HaylenGraphics2DPaths2DTable*)state->paths.table;
    HaylenGraphics2DPaths2DArc arc;
    HaylenGraphics2DPaths2DCommands commands;
    platesShape(&commands, &arc, hole);
    return paths->setCommands(state->paths.self, state->path, &commands, error);
}

static HaylenResult platesMeasure(void* self, HaylenRect* bounds, HaylenError* error) {
    const PlatesState* state = (const PlatesState*)self;
    const HaylenGraphics2DPaths2DTable* paths = (const HaylenGraphics2DPaths2DTable*)state->paths.table;
    return paths->getBounds(state->paths.self, state->path, bounds, error);
}

static void platesAdd(void* user, const void* item) {
    PlatesCount* count = (PlatesCount*)user;
    const HaylenGraphics2DPaths2DOutline* outline = (const HaylenGraphics2DPaths2DOutline*)item;
    count->outlines += outline->closed ? 1U : 0U;
    count->points += outline->pointsCount;
}

static HaylenResult platesCount(void* self, float tolerance, size_t* outlines, size_t* points, HaylenError* error) {
    const PlatesState* state = (const PlatesState*)self;
    const HaylenGraphics2DPaths2DTable* paths = (const HaylenGraphics2DPaths2DTable*)state->paths.table;
    PlatesCount count = {0, 0};
    HaylenSink sink;
    HaylenResult result = HAYLEN_RESULT_OK;
    memset(&sink, 0, sizeof sink);
    sink.write = platesAdd;
    sink.user = &count;
    result = paths->readOutlines(state->paths.self, state->path, tolerance, sink, error);
    *outlines = count.outlines;
    *points = count.points;
    return result;
}

static HaylenHandle platesTake(void* self) {
    return ((const PlatesState*)self)->path;
}

// The state of each definition holds everything that the definition points to, which its release frees.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_plates(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static const TestPlatesTable table = {platesMake, platesDraw, platesCut, platesMeasure, platesCount, platesTake};
    PlatesState* state = (PlatesState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->provisions[0].service = platesText(TEST_PLATES_SERVICE);
    state->provisions[0].object.table = &table;
    state->provisions[0].object.self = state;

    state->requirements[0].service = platesText(HAYLEN_GRAPHICS2D_PATHS2D_SERVICE);
    state->requirements[0].resolved = &state->paths;
    state->requirements[1].service = platesText(HAYLEN_GRAPHICS2D_DRAW_LISTS2D_SERVICE);
    state->requirements[1].resolved = &state->lists;
    state->requirements[2].service = platesText(HAYLEN_GRAPHICS2D_CANVASES2D_SERVICE);
    state->requirements[2].resolved = &state->canvases;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = platesText("c-plates");
    definition->name = platesText("Plates of C");
    definition->version = platesText("1.0.0");
    definition->provisions = state->provisions;
    definition->provisionCount = 1;
    definition->requirements = state->requirements;
    definition->requirementCount = PLATES_REQUIREMENTS;
    definition->self = state;
    definition->release = free;
    return HAYLEN_RESULT_OK;
}
