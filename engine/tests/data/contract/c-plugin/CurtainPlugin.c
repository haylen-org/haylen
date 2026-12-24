#include "CurtainPlugin.h"

#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenGraphics.h"
#include "haylen/contract/c/HaylenGraphics2D.h"
#include "haylen/contract/c/HaylenScenes.h"
#include "haylen/contract/c/HaylenViewport.h"

// The services that the plugin requires.
enum { CURTAINS_REQUIREMENTS = 8 };

// What the plugin keeps for one engine, which its definition points to: the service that it provides, the ones that it requires, its hook, the list that draws the curtain and the poster, the show that loads with the frames it loaded for, and the image that the curtain drew last with its texture.
typedef struct CurtainsState {
    HaylenServiceProvision provisions[1];
    HaylenServiceRequirement requirements[CURTAINS_REQUIREMENTS];
    HaylenStageHook stages[1];
    HaylenObject lifetimes;
    HaylenObject scenes;
    HaylenObject sceneTypes;
    HaylenObject effects;
    HaylenObject targets;
    HaylenObject lists;
    HaylenObject canvases;
    HaylenObject viewport;
    HaylenOwner owner;
    HaylenHandle list;
    HaylenHandle loading;
    uint32_t steps;
    HaylenHandle image;
    HaylenHandle texture;
    TestCurtainsRecord record;
} CurtainsState;

static HaylenString curtainsText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

static HaylenResult curtainsLoad(void* self, HaylenHandle scene, HaylenVariant parameters, bool* result, HaylenError* error) {
    CurtainsState* state = (CurtainsState*)self;
    (void)parameters;
    (void)error;
    state->loading = scene;
    state->steps = 0;
    state->record.show = scene;
    *result = true;
    return HAYLEN_RESULT_OK;
}

static HaylenResult curtainsEnter(void* self, HaylenHandle scene, HaylenVariant parameters, HaylenError* error) {
    (void)self;
    (void)scene;
    (void)parameters;
    (void)error;
    return HAYLEN_RESULT_OK;
}

static HaylenResult curtainsEnterTransitionFinished(void* self, HaylenHandle scene, HaylenError* error) {
    CurtainsState* state = (CurtainsState*)self;
    (void)scene;
    (void)error;
    ++state->record.finished;
    return HAYLEN_RESULT_OK;
}

static HaylenResult curtainsUnload(void* self, HaylenHandle scene, HaylenError* error) {
    CurtainsState* state = (CurtainsState*)self;
    (void)error;
    if (state->loading == scene) {
        state->loading = 0;
    }

    return HAYLEN_RESULT_OK;
}

static HaylenResult curtainsHear(void* self, HaylenHandle scene, HaylenError* error) {
    (void)self;
    (void)scene;
    (void)error;
    return HAYLEN_RESULT_OK;
}

static HaylenResult curtainsStep(void* self, HaylenHandle scene, float seconds, HaylenError* error) {
    (void)self;
    (void)scene;
    (void)seconds;
    (void)error;
    return HAYLEN_RESULT_OK;
}

static HaylenResult curtainsIsTransparent(void* self, HaylenHandle scene, bool* result, HaylenError* error) {
    (void)self;
    (void)scene;
    (void)error;
    *result = false;
    return HAYLEN_RESULT_OK;
}

static HaylenResult curtainsGetProcessMode(void* self, HaylenHandle scene, uint32_t* result, HaylenError* error) {
    (void)self;
    (void)scene;
    (void)error;
    *result = HAYLEN_CORE_PROCESS_MODE_ALWAYS;
    return HAYLEN_RESULT_OK;
}

// The show loads one step in each frame, as work that ends later would, and never holds a frame.
static HaylenResult curtainsUpdate(void* self, const HaylenStageContext* context, HaylenError* error) {
    CurtainsState* state = (CurtainsState*)self;
    const HaylenScenesScenesTable* scenes = (const HaylenScenesScenesTable*)state->scenes.table;
    const HaylenHandle scene = state->loading;
    (void)context;
    if (scene == 0) {
        return HAYLEN_RESULT_OK;
    }

    ++state->steps;
    if (state->steps < TEST_CURTAINS_STEPS) {
        return scenes->setLoadProgress(state->scenes.self, scene, (float)state->steps / (float)TEST_CURTAINS_STEPS, curtainsText("Lighting the lamps"), error);
    }

    state->loading = 0;
    return scenes->completeLoad(state->scenes.self, scene, error);
}

static HaylenRect curtainsGetScreen(const CurtainsState* state) {
    const HaylenViewportViewportTable* viewport = (const HaylenViewportViewportTable*)state->viewport.table;
    HaylenViewportViewportMapping mapping;
    memset(&mapping, 0, sizeof mapping);
    viewport->getMapping(state->viewport.self, &mapping);
    return mapping.visibleRect;
}

static HaylenResult curtainsDraw(const CurtainsState* state, HaylenError* error) {
    const HaylenGraphics2DCanvases2DTable* canvases = (const HaylenGraphics2DCanvases2DTable*)state->canvases.table;
    HaylenGraphics2DCanvases2DCanvas canvas;
    HaylenResult result = HAYLEN_RESULT_OK;
    memset(&canvas, 0, sizeof canvas);
    canvas.header.type = HAYLEN_GRAPHICS2D_CANVASES2D_CANVAS_TYPE;
    result = canvases->beginScreen(state->canvases.self, &canvas, error);
    return result == HAYLEN_RESULT_OK ? canvases->draw(state->canvases.self, state->list, error) : result;
}

static HaylenResult curtainsAddRect(const CurtainsState* state, HaylenRect rect, HaylenColor color, HaylenError* error) {
    const HaylenGraphics2DDrawLists2DTable* lists = (const HaylenGraphics2DDrawLists2DTable*)state->lists.table;
    const HaylenVec2 corners[4] = {{rect.x, rect.y}, {rect.x + rect.width, rect.y}, {rect.x + rect.width, rect.y + rect.height}, {rect.x, rect.y + rect.height}};
    return lists->addPolygon(state->lists.self, state->list, corners, 4, color, error);
}

// Takes the texture of an image once, since the handle of the image stays the same while the image does.
static HaylenResult curtainsShow(CurtainsState* state, HaylenHandle image, HaylenError* error) {
    const HaylenGraphicsRenderTargetsTable* targets = (const HaylenGraphicsRenderTargetsTable*)state->targets.table;
    const HaylenGraphics2DDrawLists2DTable* lists = (const HaylenGraphics2DDrawLists2DTable*)state->lists.table;
    const HaylenColor white = {1.0F, 1.0F, 1.0F, 1.0F};
    HaylenGraphics2DDrawLists2DImage drawn;
    if (state->image != image) {
        HaylenHandle texture = 0;
        const HaylenResult result = targets->getTexture(state->targets.self, image, 0, state->owner, &texture, error);
        if (result != HAYLEN_RESULT_OK) {
            return result;
        }

        state->image = image;
        state->texture = texture;
    }

    memset(&drawn, 0, sizeof drawn);
    drawn.header.type = HAYLEN_GRAPHICS2D_DRAW_LISTS2D_IMAGE_TYPE;
    drawn.area = curtainsGetScreen(state);
    drawn.tint = white;
    return lists->addImage(state->lists.self, state->list, state->texture, &drawn, error);
}

static HaylenResult curtainsGetNeeds(void* self, HaylenScenesTransitionNeeds* result, HaylenError* error) {
    (void)self;
    (void)error;
    result->switchProgress = 0.5F;
    result->exitProgress = 0.5F;
    return HAYLEN_RESULT_OK;
}

static HaylenResult curtainsEase(void* self, float progress, float* result, HaylenError* error) {
    (void)self;
    (void)error;
    *result = progress * progress * (3.0F - 2.0F * progress);
    return HAYLEN_RESULT_OK;
}

// The curtain falls over the show that leaves until it covers the screen and rises over the show that comes.
static HaylenResult curtainsRenderCurtain(void* self, const HaylenScenesTransitionFrames* frames, HaylenError* error) {
    CurtainsState* state = (CurtainsState*)self;
    const HaylenGraphics2DDrawLists2DTable* lists = (const HaylenGraphics2DDrawLists2DTable*)state->lists.table;
    const HaylenColor velvet = {0.5F, 0.0F, 0.1F, 1.0F};
    const bool falls = frames->progress <= 0.5F;
    HaylenRect curtain = curtainsGetScreen(state);
    HaylenResult result = lists->clear(state->lists.self, state->list, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    result = curtainsShow(state, falls ? frames->outgoing : frames->incoming, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    state->record.leaving += falls ? 1U : 0U;
    state->record.coming += falls ? 0U : 1U;
    curtain.height *= falls ? 2.0F * frames->progress : 2.0F - 2.0F * frames->progress;
    result = curtainsAddRect(state, curtain, velvet, error);
    return result == HAYLEN_RESULT_OK ? curtainsDraw(state, error) : result;
}

static void curtainsLetGo(void* self) {
    --((CurtainsState*)self)->record.held;
}

static HaylenResult curtainsMake(void* self, const HaylenScenesScenesEffectOptions* options, HaylenObject* result, HaylenError* error) {
    static const HaylenScenesTransitionTable table = {curtainsGetNeeds, curtainsEase, curtainsRenderCurtain, curtainsLetGo};
    (void)options;
    (void)error;
    ++((CurtainsState*)self)->record.held;
    result->table = &table;
    result->self = self;
    return HAYLEN_RESULT_OK;
}

static HaylenResult curtainsHearPoster(void* self, HaylenError* error) {
    (void)self;
    (void)error;
    return HAYLEN_RESULT_OK;
}

static HaylenResult curtainsUpdatePoster(void* self, float delta, const HaylenScenesLoadingViewProgress* progress, HaylenError* error) {
    (void)delta;
    (void)error;
    ((CurtainsState*)self)->record.progress = progress->value;
    return HAYLEN_RESULT_OK;
}

// The poster is a bar as wide as the progress of the load.
static HaylenResult curtainsRenderPoster(void* self, const HaylenScenesLoadingViewProgress* progress, HaylenError* error) {
    CurtainsState* state = (CurtainsState*)self;
    const HaylenGraphics2DDrawLists2DTable* lists = (const HaylenGraphics2DDrawLists2DTable*)state->lists.table;
    const HaylenColor gold = {1.0F, 0.8F, 0.2F, 1.0F};
    const HaylenRect screen = curtainsGetScreen(state);
    const HaylenRect bar = {screen.x, screen.y + screen.height * 0.9F, screen.width * (0.1F + 0.9F * progress->value), screen.height * 0.05F};
    HaylenResult result = lists->clear(state->lists.self, state->list, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    ++state->record.posters;
    result = curtainsAddRect(state, bar, gold, error);
    return result == HAYLEN_RESULT_OK ? curtainsDraw(state, error) : result;
}

static HaylenResult curtainsDrawPosterInterface(void* self, const HaylenScenesLoadingViewProgress* progress, HaylenError* error) {
    (void)self;
    (void)progress;
    (void)error;
    return HAYLEN_RESULT_OK;
}

static HaylenResult curtainsOpen(void* self, float seconds, HaylenError* error) {
    static const HaylenScenesLoadingViewTable poster = {curtainsHearPoster, curtainsHearPoster, curtainsUpdatePoster, curtainsRenderPoster, curtainsDrawPosterInterface, curtainsLetGo};
    CurtainsState* state = (CurtainsState*)self;
    const HaylenScenesScenesTable* scenes = (const HaylenScenesScenesTable*)state->scenes.table;
    HaylenHandle scene = 0;
    HaylenScenesScenesLoading loading;
    HaylenScenesScenesChange change;
    memset(&loading, 0, sizeof loading);
    loading.header.type = HAYLEN_SCENES_SCENES_LOADING_TYPE;
    loading.view.table = &poster;
    loading.view.self = state;
    memset(&change, 0, sizeof change);
    change.header.type = HAYLEN_SCENES_SCENES_CHANGE_TYPE;
    change.header.next = &loading.header;
    change.transition = curtainsText("c-curtains.fall");
    change.seconds = seconds;
    ++state->record.held;
    return scenes->push(state->scenes.self, curtainsText("c-curtains.Show"), &change, &scene, error);
}

static const TestCurtainsRecord* curtainsTell(void* self) {
    return &((const CurtainsState*)self)->record;
}

static HaylenResult curtainsStart(void* self, const HaylenKernel* kernel, HaylenError* error) {
    static const HaylenScenesSceneTypeTable show = {curtainsLoad, curtainsEnter, curtainsEnterTransitionFinished, curtainsHear, curtainsHear, curtainsUnload, curtainsHear, curtainsHear, curtainsHear, curtainsHear, curtainsStep, curtainsStep, curtainsStep, curtainsHear, curtainsHear, curtainsIsTransparent, curtainsGetProcessMode};
    static const HaylenScenesEffectFactoryTable fall = {curtainsMake};
    CurtainsState* state = (CurtainsState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    const HaylenScenesSceneTypesTable* sceneTypes = (const HaylenScenesSceneTypesTable*)state->sceneTypes.table;
    const HaylenScenesEffectsTable* effects = (const HaylenScenesEffectsTable*)state->effects.table;
    const HaylenGraphics2DDrawLists2DTable* lists = (const HaylenGraphics2DDrawLists2DTable*)state->lists.table;
    const HaylenObject showType = {&show, state};
    const HaylenObject fallFactory = {&fall, state};
    HaylenGraphics2DDrawLists2DOptions drawing;
    HaylenCoreLifetimesOptions options;
    HaylenHandle added = 0;
    HaylenResult result = HAYLEN_RESULT_OK;
    (void)kernel;
    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    result = lifetimes->create(state->lifetimes.self, &options, &state->owner, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    result = sceneTypes->add(state->sceneTypes.self, curtainsText("c-curtains.Show"), showType, state->owner, &added, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    result = effects->add(state->effects.self, curtainsText("c-curtains.fall"), fallFactory, state->owner, &added, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    memset(&drawing, 0, sizeof drawing);
    drawing.header.type = HAYLEN_GRAPHICS2D_DRAW_LISTS2D_OPTIONS_TYPE;
    return lists->create(state->lists.self, state->owner, &drawing, &state->list, error);
}

// Ends the owner, which takes the type, the effect, the list and the texture with it, also after a start that failed.
static void curtainsStop(void* self) {
    CurtainsState* state = (CurtainsState*)self;
    if (state->owner != 0) {
        const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
        lifetimes->end(state->lifetimes.self, state->owner);
        state->owner = 0;
    }
}

static void curtainsRelease(void* self) {
    curtainsStop(self);
    free(self);
}

HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_curtains(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static const TestCurtainsTable table = {curtainsOpen, curtainsTell};
    CurtainsState* state = (CurtainsState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->provisions[0].service = curtainsText(TEST_CURTAINS_SERVICE);
    state->provisions[0].object.table = &table;
    state->provisions[0].object.self = state;

    state->requirements[0].service = curtainsText(HAYLEN_CORE_LIFETIMES_SERVICE);
    state->requirements[0].resolved = &state->lifetimes;
    state->requirements[1].service = curtainsText(HAYLEN_SCENES_SCENES_SERVICE);
    state->requirements[1].resolved = &state->scenes;
    state->requirements[2].service = curtainsText(HAYLEN_SCENES_SCENE_TYPES_SERVICE);
    state->requirements[2].resolved = &state->sceneTypes;
    state->requirements[3].service = curtainsText(HAYLEN_SCENES_EFFECTS_SERVICE);
    state->requirements[3].resolved = &state->effects;
    state->requirements[4].service = curtainsText(HAYLEN_GRAPHICS_RENDER_TARGETS_SERVICE);
    state->requirements[4].resolved = &state->targets;
    state->requirements[5].service = curtainsText(HAYLEN_GRAPHICS2D_DRAW_LISTS2D_SERVICE);
    state->requirements[5].resolved = &state->lists;
    state->requirements[6].service = curtainsText(HAYLEN_GRAPHICS2D_CANVASES2D_SERVICE);
    state->requirements[6].resolved = &state->canvases;
    state->requirements[7].service = curtainsText(HAYLEN_VIEWPORT_VIEWPORT_SERVICE);
    state->requirements[7].resolved = &state->viewport;

    state->stages[0].stage = curtainsText(HAYLEN_STAGE_UPDATE);
    state->stages[0].run = curtainsUpdate;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = curtainsText("c-curtains");
    definition->name = curtainsText("Theater of C");
    definition->version = curtainsText("1.0.0");
    definition->provisions = state->provisions;
    definition->provisionCount = 1;
    definition->requirements = state->requirements;
    definition->requirementCount = CURTAINS_REQUIREMENTS;
    definition->stages = state->stages;
    definition->stageCount = 1;
    definition->self = state;
    definition->start = curtainsStart;
    definition->stop = curtainsStop;
    definition->release = curtainsRelease;
    return HAYLEN_RESULT_OK;
}
