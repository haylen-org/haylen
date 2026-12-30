#include "HazePlugin.h"

#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenGraphics2D.h"

// The services that the plugin requires.
enum { HAZE_REQUIREMENTS = 3 };

// What the plugin keeps for one engine, which its definition points to: the service that it provides, the ones that it requires, the material of the haze and the lists of the haze and of the puppet, which it records once.
typedef struct HazeState {
    HaylenServiceProvision provisions[1];
    HaylenServiceRequirement requirements[HAZE_REQUIREMENTS];
    HaylenObject materials;
    HaylenObject lists;
    HaylenObject canvases;
    HaylenHandle material;
    HaylenHandle haze;
    HaylenHandle puppet;
} HazeState;

static HaylenString hazeText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

static HaylenResult hazeAddGlass(HazeState* state, HaylenError* error) {
    const HaylenGraphics2DDrawLists2DTable* lists = (const HaylenGraphics2DDrawLists2DTable*)state->lists.table;
    const HaylenRect area = {32.0F, 8.0F, 64.0F, 32.0F};
    HaylenGraphics2DDrawLists2DShape shape;
    HaylenGraphics2DDrawLists2DGlass glass;
    memset(&shape, 0, sizeof shape);
    shape.header.type = HAYLEN_GRAPHICS2D_DRAW_LISTS2D_SHAPE_TYPE;
    shape.bounds = area;
    shape.sweep = 6.2831853F;
    shape.color.r = shape.color.g = shape.color.b = shape.color.a = 1.0F;
    shape.material = state->material;
    memset(&glass, 0, sizeof glass);
    glass.header.type = HAYLEN_GRAPHICS2D_DRAW_LISTS2D_GLASS_TYPE;
    glass.blurMap.header.type = HAYLEN_GRAPHICS2D_DRAW_LISTS2D_BLUR_MAP_TYPE;
    glass.saturation = 1.0F;
    glass.brightness = 1.0F;
    glass.refraction = 24.0F;
    return lists->addGlass(state->lists.self, state->haze, &shape, &glass, error);
}

static HaylenResult hazeAddImage(HazeState* state, HaylenHandle texture, HaylenHandle normalMap, HaylenRect area, HaylenError* error) {
    const HaylenGraphics2DDrawLists2DTable* lists = (const HaylenGraphics2DDrawLists2DTable*)state->lists.table;
    const HaylenColor white = {1.0F, 1.0F, 1.0F, 1.0F};
    HaylenGraphics2DDrawLists2DImage image;
    memset(&image, 0, sizeof image);
    image.header.type = HAYLEN_GRAPHICS2D_DRAW_LISTS2D_IMAGE_TYPE;
    image.area = area;
    image.tint = white;
    image.normalMap = normalMap;
    return lists->addImage(state->lists.self, state->puppet, texture, &image, error);
}

// The feet of the puppet stand at the origin of its list, so the hat lies far above the line that the whole puppet sorts by.
static HaylenResult hazeRecord(void* self, HaylenBytes shader, HaylenHandle body, HaylenHandle hat, HaylenHandle normalMap, HaylenError* error) {
    static const HaylenRect bodyArea = {-4.0F, -20.0F, 8.0F, 20.0F};
    static const HaylenRect hatArea = {-4.0F, -40.0F, 8.0F, 8.0F};
    HazeState* state = (HazeState*)self;
    const HaylenGraphics2DMaterials2DTable* materials = (const HaylenGraphics2DMaterials2DTable*)state->materials.table;
    const HaylenGraphics2DDrawLists2DTable* lists = (const HaylenGraphics2DDrawLists2DTable*)state->lists.table;
    HaylenGraphics2DMaterials2DOptions look;
    HaylenGraphics2DDrawLists2DOptions options;
    HaylenResult result = HAYLEN_RESULT_OK;
    memset(&look, 0, sizeof look);
    look.header.type = HAYLEN_GRAPHICS2D_MATERIALS2D_OPTIONS_TYPE;
    look.shader = shader;
    result = materials->create(state->materials.self, 0, &look, &state->material, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_GRAPHICS2D_DRAW_LISTS2D_OPTIONS_TYPE;
    result = lists->create(state->lists.self, 0, &options, &state->haze, error);
    result = result == HAYLEN_RESULT_OK ? hazeAddGlass(state, error) : result;
    result = result == HAYLEN_RESULT_OK ? lists->create(state->lists.self, 0, &options, &state->puppet, error) : result;
    result = result == HAYLEN_RESULT_OK ? hazeAddImage(state, body, normalMap, bodyArea, error) : result;
    return result == HAYLEN_RESULT_OK ? hazeAddImage(state, hat, 0, hatArea, error) : result;
}

static HaylenResult hazeDrawHaze(void* self, HaylenError* error) {
    const HazeState* state = (const HazeState*)self;
    const HaylenGraphics2DCanvases2DTable* canvases = (const HaylenGraphics2DCanvases2DTable*)state->canvases.table;
    return canvases->draw(state->canvases.self, state->haze, error);
}

static HaylenResult hazeDrawPuppet(void* self, HaylenVec2 feet, HaylenError* error) {
    const HazeState* state = (const HazeState*)self;
    const HaylenGraphics2DCanvases2DTable* canvases = (const HaylenGraphics2DCanvases2DTable*)state->canvases.table;
    HaylenGraphics2DCanvases2DPlacement placement;
    canvases->getDefaultPlacement(state->canvases.self, &placement);
    placement.position = feet;
    return canvases->drawPlaced(state->canvases.self, state->puppet, &placement, error);
}

static void hazeStop(void* self) {
    HazeState* state = (HazeState*)self;
    const HaylenGraphics2DMaterials2DTable* materials = (const HaylenGraphics2DMaterials2DTable*)state->materials.table;
    const HaylenGraphics2DDrawLists2DTable* lists = (const HaylenGraphics2DDrawLists2DTable*)state->lists.table;
    if (state->material != 0) {
        (void)materials->release(state->materials.self, state->material, NULL);
    }

    if (state->haze != 0) {
        (void)lists->release(state->lists.self, state->haze, NULL);
    }

    if (state->puppet != 0) {
        (void)lists->release(state->lists.self, state->puppet, NULL);
    }
}

static void hazeRelease(void* self) {
    free(self);
}

HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_haze(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static const TestHazeTable table = {hazeRecord, hazeDrawHaze, hazeDrawPuppet};
    HazeState* state = (HazeState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->provisions[0].service = hazeText(TEST_HAZE_SERVICE);
    state->provisions[0].object.table = &table;
    state->provisions[0].object.self = state;

    state->requirements[0].service = hazeText(HAYLEN_GRAPHICS2D_MATERIALS2D_SERVICE);
    state->requirements[0].resolved = &state->materials;
    state->requirements[1].service = hazeText(HAYLEN_GRAPHICS2D_DRAW_LISTS2D_SERVICE);
    state->requirements[1].resolved = &state->lists;
    state->requirements[2].service = hazeText(HAYLEN_GRAPHICS2D_CANVASES2D_SERVICE);
    state->requirements[2].resolved = &state->canvases;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = hazeText("c-haze");
    definition->name = hazeText("Haze of C");
    definition->version = hazeText("1.0.0");
    definition->provisions = state->provisions;
    definition->provisionCount = 1;
    definition->requirements = state->requirements;
    definition->requirementCount = HAZE_REQUIREMENTS;
    definition->self = state;
    definition->stop = hazeStop;
    definition->release = hazeRelease;
    return HAYLEN_RESULT_OK;
}
