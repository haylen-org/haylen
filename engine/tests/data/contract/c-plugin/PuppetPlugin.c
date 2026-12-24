#include "PuppetPlugin.h"

#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenAnimation.h"
#include "haylen/contract/c/HaylenAnimation2D.h"
#include "haylen/contract/c/HaylenAssets.h"
#include "haylen/contract/c/HaylenContractVersion.h"

// The services that the plugin requires, and the frames of the atlas of a puppet.
enum { PUPPETS_REQUIREMENTS = 4, PUPPETS_FRAMES = 2 };

// What the plugin keeps for one engine, which its definition points to: the services that it provides and requires.
typedef struct PuppetsState {
    HaylenServiceProvision provisions[1];
    HaylenServiceRequirement requirements[PUPPETS_REQUIREMENTS];
    HaylenObject animators;
    HaylenObject skeletons;
    HaylenObject atlases;
    HaylenObject assets;
} PuppetsState;

static HaylenString puppetsText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

// Makes the atlas of a puppet: the body with its hand and its eyes closed beside it.
static HaylenResult puppetsMakeAtlas(const PuppetsState* state, HaylenHandle texture, HaylenHandle* atlas, HaylenError* error) {
    const HaylenAnimation2DSpriteAtlases2DTable* atlases = (const HaylenAnimation2DSpriteAtlases2DTable*)state->atlases.table;
    const HaylenString shown[PUPPETS_FRAMES] = {puppetsText("body"), puppetsText("closed")};
    HaylenAnimation2DSpriteAtlases2DPoint hand;
    HaylenAnimation2DSpriteAtlases2DFrame frames[PUPPETS_FRAMES];
    HaylenAnimation2DSpriteAtlases2DAnimation blink;
    HaylenAnimation2DSpriteAtlases2DOptions options;
    memset(&hand, 0, sizeof hand);
    hand.header.type = HAYLEN_ANIMATION2D_SPRITE_ATLASES2D_POINT_TYPE;
    hand.name = puppetsText("hand");
    hand.position.x = 7.0F;
    hand.position.y = 9.0F;

    memset(frames, 0, sizeof frames);
    for (size_t index = 0; index < PUPPETS_FRAMES; ++index) {
        frames[index].header.type = HAYLEN_ANIMATION2D_SPRITE_ATLASES2D_FRAME_TYPE;
        frames[index].name = shown[index];
        frames[index].source.x = 8.0F * (float)index;
        frames[index].source.width = 8.0F;
        frames[index].source.height = 16.0F;
    }

    frames[0].points = &hand;
    frames[0].pointsCount = 1;

    memset(&blink, 0, sizeof blink);
    blink.header.type = HAYLEN_ANIMATION2D_SPRITE_ATLASES2D_ANIMATION_TYPE;
    blink.name = puppetsText("blink");
    blink.frames = shown;
    blink.framesCount = PUPPETS_FRAMES;
    blink.framesPerSecond = 4.0F;
    blink.loop = HAYLEN_ANIMATION_LOOP_ONCE;

    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_ANIMATION2D_SPRITE_ATLASES2D_OPTIONS_TYPE;
    options.texture = texture;
    options.frames = frames;
    options.framesCount = PUPPETS_FRAMES;
    options.animations = &blink;
    options.animationsCount = 1;
    return atlases->create(state->atlases.self, 0, &options, atlas, error);
}

static HaylenResult puppetsMakeSkeleton(const PuppetsState* state, HaylenHandle atlas, HaylenHandle* skeleton, HaylenError* error) {
    static const char document[] = "{\"bones\": [{\"name\": \"root\"}],"
                                   " \"slots\": [{\"name\": \"body\", \"bone\": \"root\", \"attachment\": \"body\"}],"
                                   " \"skins\": {\"default\": {\"body\": {\"body\": {}}}},"
                                   " \"clips\": {\"sway\": {\"bones\": {\"root\": {\"rotate\": [{\"time\": 0, \"value\": 0}, {\"time\": 1, \"value\": 90}]}}}}}";
    const HaylenAnimation2DSkeletons2DTable* skeletons = (const HaylenAnimation2DSkeletons2DTable*)state->skeletons.table;
    HaylenAnimation2DSkeletons2DOptions options;
    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_ANIMATION2D_SKELETONS2D_OPTIONS_TYPE;
    options.document = puppetsText(document);
    options.atlas = atlas;
    return skeletons->create(state->skeletons.self, 0, &options, skeleton, error);
}

// Gives a skeleton to the animator, which holds it from then on, and lets the handle go.
static HaylenResult puppetsGive(const PuppetsState* state, uint64_t tree, uint64_t node, HaylenHandle skeleton, HaylenError* error) {
    const HaylenAnimation2DAnimators2DTable* animators = (const HaylenAnimation2DAnimators2DTable*)state->animators.table;
    const HaylenAnimation2DSkeletons2DTable* skeletons = (const HaylenAnimation2DSkeletons2DTable*)state->skeletons.table;
    const HaylenResult given = animators->setSkeleton(state->animators.self, tree, node, skeleton, error);
    const HaylenResult released = skeletons->release(state->skeletons.self, skeleton, given == HAYLEN_RESULT_OK ? error : NULL);
    return given == HAYLEN_RESULT_OK ? released : given;
}

static HaylenResult puppetsBuild(void* self, uint64_t tree, uint64_t node, HaylenHandle texture, HaylenError* error) {
    const PuppetsState* state = (const PuppetsState*)self;
    const HaylenAnimation2DSpriteAtlases2DTable* atlases = (const HaylenAnimation2DSpriteAtlases2DTable*)state->atlases.table;
    HaylenHandle atlas = 0;
    HaylenHandle skeleton = 0;
    HaylenResult result = puppetsMakeAtlas(state, texture, &atlas, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    // The skeleton keeps its atlas, so the handle of the atlas leaves either way.
    result = puppetsMakeSkeleton(state, atlas, &skeleton, error);
    if (result != HAYLEN_RESULT_OK) {
        (void)atlases->release(state->atlases.self, atlas, NULL);
        return result;
    }

    result = atlases->release(state->atlases.self, atlas, error);
    return result == HAYLEN_RESULT_OK ? puppetsGive(state, tree, node, skeleton, error) : result;
}

// The handle of the skeleton keeps the skeleton of the file, so the handle of the asset leaves as soon as it gave its value.
static HaylenResult puppetsWear(void* self, uint64_t tree, uint64_t node, HaylenString path, HaylenError* error) {
    const PuppetsState* state = (const PuppetsState*)self;
    const HaylenAssetsAssetsTable* assets = (const HaylenAssetsAssetsTable*)state->assets.table;
    const HaylenAnimation2DSkeletons2DTable* skeletons = (const HaylenAnimation2DSkeletons2DTable*)state->skeletons.table;
    HaylenVariant options;
    HaylenInstance value = {0, NULL};
    HaylenHandle asset = 0;
    HaylenHandle skeleton = 0;
    HaylenResult result = HAYLEN_RESULT_OK;
    memset(&options, 0, sizeof options);
    result = assets->load(state->assets.self, puppetsText("skeleton2d"), path, options, 0, &asset, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    result = assets->getValue(state->assets.self, asset, &value, error);
    if (result == HAYLEN_RESULT_OK) {
        result = skeletons->fromInstance(state->skeletons.self, value, 0, &skeleton, error);
    }

    if (result != HAYLEN_RESULT_OK) {
        (void)assets->release(state->assets.self, asset, NULL);
        return result;
    }

    result = assets->release(state->assets.self, asset, error);
    return result == HAYLEN_RESULT_OK ? puppetsGive(state, tree, node, skeleton, error) : result;
}

static void puppetsRelease(void* self) {
    free(self);
}

// The state of each definition holds everything that the definition points to, which `puppetsRelease` frees.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_puppets(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static const TestPuppetsTable table = {puppetsBuild, puppetsWear};
    PuppetsState* state = (PuppetsState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->provisions[0].service = puppetsText(TEST_PUPPETS_SERVICE);
    state->provisions[0].object.table = &table;
    state->provisions[0].object.self = state;

    state->requirements[0].service = puppetsText(HAYLEN_ANIMATION2D_ANIMATORS2D_SERVICE);
    state->requirements[0].resolved = &state->animators;
    state->requirements[1].service = puppetsText(HAYLEN_ANIMATION2D_SKELETONS2D_SERVICE);
    state->requirements[1].resolved = &state->skeletons;
    state->requirements[2].service = puppetsText(HAYLEN_ANIMATION2D_SPRITE_ATLASES2D_SERVICE);
    state->requirements[2].resolved = &state->atlases;
    state->requirements[3].service = puppetsText(HAYLEN_ASSETS_ASSETS_SERVICE);
    state->requirements[3].resolved = &state->assets;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = puppetsText("c-puppets");
    definition->name = puppetsText("Puppets of C");
    definition->version = puppetsText("1.0.0");
    definition->provisions = state->provisions;
    definition->provisionCount = 1;
    definition->requirements = state->requirements;
    definition->requirementCount = PUPPETS_REQUIREMENTS;
    definition->self = state;
    definition->release = puppetsRelease;
    return HAYLEN_RESULT_OK;
}
