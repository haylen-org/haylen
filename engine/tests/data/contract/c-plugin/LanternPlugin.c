#include "LanternPlugin.h"

#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenGraphics2D.h"
#include "haylen/contract/c/HaylenLighting2D.h"
#include "haylen/contract/c/HaylenNodes.h"

// The services that the plugin requires.
enum { LANTERNS_REQUIREMENTS = 3 };

// What the plugin keeps for one engine, which its definition points to: the service that it provides and the ones that it requires.
typedef struct LanternsState {
    HaylenServiceProvision provisions[1];
    HaylenServiceRequirement requirements[LANTERNS_REQUIREMENTS];
    HaylenObject trees;
    HaylenObject lighting;
    HaylenObject canvases;
} LanternsState;

static HaylenString lanternsText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

// The light needs no place of its own, since it follows the node that it hangs under.
static HaylenResult lanternsHang(void* self, uint64_t tree, uint64_t node, float radius, uint64_t* lantern, HaylenError* error) {
    const LanternsState* state = (const LanternsState*)self;
    const HaylenNodesTreesTable* trees = (const HaylenNodesTreesTable*)state->trees.table;
    const HaylenString keys[2] = {lanternsText("castsShadows"), lanternsText("radius")};
    HaylenVariant values[2];
    HaylenVariant options;
    const HaylenResult added = trees->add(state->trees.self, tree, node, lanternsText("lantern"), lantern, error);
    if (added != HAYLEN_RESULT_OK) {
        return added;
    }

    memset(values, 0, sizeof values);
    values[0].kind = HAYLEN_VARIANT_BOOL;
    values[0].value.boolean = true;
    values[1].kind = HAYLEN_VARIANT_NUMBER;
    values[1].value.number = radius;
    memset(&options, 0, sizeof options);
    options.kind = HAYLEN_VARIANT_MAP;
    options.value.map.keys = keys;
    options.value.map.values = values;
    options.value.map.count = 2;
    return trees->addComponent(state->trees.self, tree, *lantern, lanternsText("light2d"), options, error);
}

static HaylenResult lanternsMeasure(void* self, uint64_t tree, float x, float y, HaylenColor* light, HaylenError* error) {
    const LanternsState* state = (const LanternsState*)self;
    const HaylenLighting2DLighting2DTable* lighting = (const HaylenLighting2DLighting2DTable*)state->lighting.table;
    const HaylenVec2 point = {x, y};
    HaylenLighting2DLighting2DQuery query;
    memset(&query, 0, sizeof query);
    query.header.type = HAYLEN_LIGHTING2D_LIGHTING2D_QUERY_TYPE;
    query.lightMask = 1;
    query.shadows = true;
    return lighting->illuminate(state->lighting.self, tree, point, &query, light, error);
}

static HaylenResult lanternsBegin(const LanternsState* state, bool lit, HaylenError* error) {
    const HaylenGraphics2DCanvases2DTable* canvases = (const HaylenGraphics2DCanvases2DTable*)state->canvases.table;
    const HaylenColor night = {0.1F, 0.1F, 0.2F, 1.0F};
    HaylenGraphics2DCanvases2DCamera camera;
    HaylenGraphics2DCanvases2DCanvas canvas;
    memset(&camera, 0, sizeof camera);
    camera.header.type = HAYLEN_GRAPHICS2D_CANVASES2D_CAMERA_TYPE;
    camera.zoom = 1.0F;
    memset(&canvas, 0, sizeof canvas);
    canvas.header.type = HAYLEN_GRAPHICS2D_CANVASES2D_CANVAS_TYPE;
    canvas.lit = lit;
    canvas.ambientLight = night;
    return canvases->beginWorld(state->canvases.self, &camera, &canvas, error);
}

static HaylenResult lanternsShine(const LanternsState* state, HaylenError* error) {
    const HaylenGraphics2DCanvases2DTable* canvases = (const HaylenGraphics2DCanvases2DTable*)state->canvases.table;
    const HaylenColor warm = {1.0F, 0.75F, 0.4F, 1.0F};
    const HaylenColor black = {0.0F, 0.0F, 0.0F, 1.0F};
    const HaylenVec2 whole = {1.0F, 1.0F};
    HaylenGraphics2DCanvases2DLight light;
    memset(&light, 0, sizeof light);
    light.header.type = HAYLEN_GRAPHICS2D_CANVASES2D_LIGHT_TYPE;
    light.type = HAYLEN_GRAPHICS2D_CANVASES2D_LIGHT_TYPE_POINT;
    light.radius = 200.0F;
    light.scale = whole;
    light.color = warm;
    light.intensity = 1.0F;
    light.itemMask = 1;
    light.layerMin = -128;
    light.layerMax = 127;
    light.castsShadows = true;
    light.shadowColor = black;
    light.shadowMask = 1;
    return canvases->drawLight(state->canvases.self, &light, error);
}

static HaylenResult lanternsDraw(void* self, bool lit, HaylenError* error) {
    static const HaylenVec2 wall[2] = {{0.0F, -30.0F}, {0.0F, 30.0F}};
    const LanternsState* state = (const LanternsState*)self;
    const HaylenGraphics2DCanvases2DTable* canvases = (const HaylenGraphics2DCanvases2DTable*)state->canvases.table;
    const HaylenVec2 place = {60.0F, 0.0F};
    const HaylenVec2 whole = {1.0F, 1.0F};
    HaylenGraphics2DCanvases2DOccluder occluder;
    HaylenResult result = lanternsBegin(state, lit, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    result = lanternsShine(state, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    memset(&occluder, 0, sizeof occluder);
    occluder.header.type = HAYLEN_GRAPHICS2D_CANVASES2D_OCCLUDER_TYPE;
    occluder.points = wall;
    occluder.pointsCount = 2;
    occluder.mask = 1;
    occluder.position = place;
    occluder.scale = whole;
    return canvases->drawOccluder(state->canvases.self, &occluder, error);
}

static void lanternsRelease(void* self) {
    free(self);
}

// The state of each definition holds everything that the definition points to, which `lanternsRelease` frees.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_lanterns(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static const TestLanternsTable table = {lanternsHang, lanternsMeasure, lanternsDraw};
    LanternsState* state = (LanternsState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->provisions[0].service = lanternsText(TEST_LANTERNS_SERVICE);
    state->provisions[0].object.table = &table;
    state->provisions[0].object.self = state;

    state->requirements[0].service = lanternsText(HAYLEN_NODES_TREES_SERVICE);
    state->requirements[0].resolved = &state->trees;
    state->requirements[1].service = lanternsText(HAYLEN_LIGHTING2D_LIGHTING2D_SERVICE);
    state->requirements[1].resolved = &state->lighting;
    state->requirements[2].service = lanternsText(HAYLEN_GRAPHICS2D_CANVASES2D_SERVICE);
    state->requirements[2].resolved = &state->canvases;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = lanternsText("c-lanterns");
    definition->name = lanternsText("Lanterns of C");
    definition->version = lanternsText("1.0.0");
    definition->provisions = state->provisions;
    definition->provisionCount = 1;
    definition->requirements = state->requirements;
    definition->requirementCount = LANTERNS_REQUIREMENTS;
    definition->self = state;
    definition->release = lanternsRelease;
    return HAYLEN_RESULT_OK;
}
