#include "GaitsPlugin.h"

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenAnimation.h"
#include "haylen/contract/c/HaylenAnimation2D.h"
#include "haylen/contract/c/HaylenAnimation3D.h"
#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenCore.h"

// The services that the plugin requires, and the characters that it moves, one of each kind.
enum { GAITS_REQUIREMENTS = 8, GAITS_CHARACTERS = 4 };

// What the plugin keeps for one engine, which its definition points to: the services that it provides and requires, its hook, the owner of what it makes and hears, its graph, the players of its characters, its sprite animator with the node that shows it, the player of its timeline, the puppet that it animates by itself, and the changes of state, the steps and the camera that it heard.
typedef struct GaitsState {
    HaylenServiceProvision provisions[1];
    HaylenServiceRequirement requirements[GAITS_REQUIREMENTS];
    HaylenStageHook stages[1];
    HaylenObject lifetimes;
    HaylenObject graphs;
    HaylenObject players;
    HaylenObject animators2D;
    HaylenObject animators3D;
    HaylenObject spriteAnimators;
    HaylenObject timelines;
    HaylenObject timelinePlayers;
    HaylenOwner owner;
    HaylenHandle graph;
    HaylenHandle characters[GAITS_CHARACTERS];
    uint32_t count;
    HaylenHandle sprite;
    uint64_t spriteTree;
    uint64_t spriteNode;
    HaylenHandle scene;
    TestGaitsPuppet puppet;
    double puppetTime;
    uint32_t changes;
    uint32_t steps;
    uint64_t camera;
} GaitsState;

static HaylenString gaitsText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

static HaylenResult gaitsHear(void* user, const HaylenStruct* arguments, HaylenError* error) {
    GaitsState* state = (GaitsState*)user;
    const HaylenAnimationStateGraphPlayersMoment* moment = (const HaylenAnimationStateGraphPlayersMoment*)arguments;
    (void)error;
    if (moment->to.size > 0) {
        ++state->changes;
    }

    return HAYLEN_RESULT_OK;
}

// Keeps a player that an animator made and hears its changes of state.
static HaylenResult gaitsKeep(GaitsState* state, HaylenHandle player, HaylenError* error) {
    const HaylenAnimationStateGraphPlayersTable* players = (const HaylenAnimationStateGraphPlayersTable*)state->players.table;
    const HaylenCallback hear = {gaitsHear, state, NULL};
    state->characters[state->count] = player;
    ++state->count;
    return players->listen(state->players.self, player, HAYLEN_ANIMATION_STATE_GRAPH_PLAYERS_EVENT_STATE_CHANGED, hear, state->owner, error);
}

static HaylenResult gaitsPlayOn2D(void* self, uint64_t tree, uint64_t node, HaylenError* error) {
    GaitsState* state = (GaitsState*)self;
    const HaylenAnimation2DAnimators2DTable* animators = (const HaylenAnimation2DAnimators2DTable*)state->animators2D.table;
    HaylenHandle player = 0;
    const HaylenResult result = animators->makeStateGraphPlayer(state->animators2D.self, tree, node, state->graph, gaitsText(""), state->owner, &player, error);
    return result == HAYLEN_RESULT_OK ? gaitsKeep(state, player, error) : result;
}

static HaylenResult gaitsPlayOn3D(void* self, uint64_t tree, uint64_t node, HaylenError* error) {
    GaitsState* state = (GaitsState*)self;
    const HaylenAnimation3DAnimators3DTable* animators = (const HaylenAnimation3DAnimators3DTable*)state->animators3D.table;
    HaylenHandle player = 0;
    const HaylenResult result = animators->makeStateGraphPlayer(state->animators3D.self, tree, node, state->graph, state->owner, &player, error);
    return result == HAYLEN_RESULT_OK ? gaitsKeep(state, player, error) : result;
}

static HaylenResult gaitsHearStep(void* user, const HaylenStruct* arguments, HaylenError* error) {
    GaitsState* state = (GaitsState*)user;
    const HaylenAnimation2DSpriteAnimators2DMoment* moment = (const HaylenAnimation2DSpriteAnimators2DMoment*)arguments;
    (void)error;
    if (moment->name.size == 4 && memcmp(moment->name.data, "step", 4) == 0) {
        ++state->steps;
    }

    return HAYLEN_RESULT_OK;
}

static HaylenResult gaitsPlayOnSprite(void* self, uint64_t tree, uint64_t node, HaylenHandle atlas, HaylenError* error) {
    GaitsState* state = (GaitsState*)self;
    const HaylenAnimation2DSpriteAnimators2DTable* animators = (const HaylenAnimation2DSpriteAnimators2DTable*)state->spriteAnimators.table;
    const HaylenCallback hear = {gaitsHearStep, state, NULL};
    HaylenAnimation2DSpriteAnimators2DOptions options;
    HaylenHandle player = 0;
    HaylenResult result = HAYLEN_RESULT_OK;
    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_ANIMATION2D_SPRITE_ANIMATORS2D_OPTIONS_TYPE;
    options.atlas = atlas;
    result = animators->create(state->spriteAnimators.self, state->owner, &options, &state->sprite, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    state->spriteTree = tree;
    state->spriteNode = node;
    result = animators->listen(state->spriteAnimators.self, state->sprite, HAYLEN_ANIMATION2D_SPRITE_ANIMATORS2D_EVENT_EVENT, hear, state->owner, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    result = animators->makeStateGraphPlayer(state->spriteAnimators.self, state->sprite, state->graph, state->owner, &player, error);
    return result == HAYLEN_RESULT_OK ? gaitsKeep(state, player, error) : result;
}

static bool gaitsIs(HaylenString text, const char* name) {
    return text.size == strlen(name) && memcmp(text.data, name, text.size) == 0;
}

static HaylenResult puppetHasClip(void* self, HaylenString clip, bool* result, HaylenError* error) {
    (void)self;
    (void)error;
    *result = gaitsIs(clip, "stand") || gaitsIs(clip, "walk") || gaitsIs(clip, "run");
    return HAYLEN_RESULT_OK;
}

static HaylenResult puppetCanBlend(void* self, bool* result, HaylenError* error) {
    (void)self;
    (void)error;
    *result = true;
    return HAYLEN_RESULT_OK;
}

static HaylenResult puppetGetDuration(void* self, HaylenString clip, float* result, HaylenError* error) {
    (void)self;
    (void)clip;
    (void)error;
    *result = 1.0F;
    return HAYLEN_RESULT_OK;
}

static HaylenResult puppetGetPlayback(void* self, HaylenAnimationStateGraphTargetPlayback* result, HaylenError* error) {
    const GaitsState* state = (const GaitsState*)self;
    (void)error;
    result->time = state->puppetTime;
    result->elapsed = state->puppetTime;
    result->cycleDuration = 1.0F;
    return HAYLEN_RESULT_OK;
}

static HaylenResult puppetPlay(void* self, const HaylenAnimationStateGraphTargetPlay* options, HaylenError* error) {
    GaitsState* state = (GaitsState*)self;
    (void)error;
    state->puppet.stands = gaitsIs(options->clip, "stand");
    state->puppet.fadeSeconds = options->fadeSeconds;
    state->puppetTime = options->share;
    return HAYLEN_RESULT_OK;
}

static HaylenResult puppetBlend(void* self, const HaylenAnimationStateGraphTargetBlend* blend, HaylenError* error) {
    GaitsState* state = (GaitsState*)self;
    size_t index = 0;
    (void)error;
    state->puppet.walk = 0.0F;
    state->puppet.run = 0.0F;
    state->puppet.arms = 0.0F;
    for (index = 0; index < blend->leavesCount; ++index) {
        const HaylenAnimationStateGraphTargetLeaf* leaf = &blend->leaves[index];
        if (gaitsIs(leaf->clip, "walk")) {
            state->puppet.walk = leaf->weight;
        } else if (gaitsIs(leaf->clip, "run") && leaf->maskCount == 1 && gaitsIs(leaf->mask[0].bone, "arms")) {
            state->puppet.run = leaf->weight;
            state->puppet.arms = leaf->mask[0].weight;
        }
    }

    return HAYLEN_RESULT_OK;
}

static HaylenResult gaitsPlayOnPuppet(void* self, HaylenError* error) {
    static const char document[] = "{\"parameters\": {\"speed\": 0},"
                                   " \"states\": {\"stand\": {\"clip\": \"stand\"},"
                                   " \"go\": {\"tree\": {\"node\": \"blend2\", \"by\": \"speed\", \"inputs\": [\"walk\", {\"node\": \"clip\", \"clip\": \"run\", \"mask\": {\"arms\": 0.5}}]}}},"
                                   " \"initial\": \"stand\","
                                   " \"transitions\": [{\"from\": \"stand\", \"to\": \"go\", \"when\": \"speed > 0.5\"}, {\"from\": \"go\", \"to\": \"stand\", \"when\": \"speed <= 0.5\", \"fade\": 0.25}]}";
    static const HaylenAnimationStateGraphTargetTable target = {puppetHasClip, puppetCanBlend, puppetGetDuration, puppetGetPlayback, puppetPlay, puppetBlend};
    GaitsState* state = (GaitsState*)self;
    const HaylenAnimationStateGraphsTable* graphs = (const HaylenAnimationStateGraphsTable*)state->graphs.table;
    const HaylenAnimationStateGraphPlayersTable* players = (const HaylenAnimationStateGraphPlayersTable*)state->players.table;
    const HaylenObject puppet = {&target, state};
    HaylenAnimationStateGraphsOptions options;
    HaylenAnimationStateGraphPlayersOptions playing;
    HaylenHandle graph = 0;
    HaylenHandle player = 0;
    HaylenResult result = HAYLEN_RESULT_OK;
    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_ANIMATION_STATE_GRAPHS_OPTIONS_TYPE;
    options.document = gaitsText(document);
    result = graphs->create(state->graphs.self, state->owner, &options, &graph, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    memset(&playing, 0, sizeof playing);
    playing.header.type = HAYLEN_ANIMATION_STATE_GRAPH_PLAYERS_OPTIONS_TYPE;
    playing.graph = graph;
    playing.target = puppet;
    result = players->create(state->players.self, state->owner, &playing, &player, error);
    return result == HAYLEN_RESULT_OK ? gaitsKeep(state, player, error) : result;
}

static void gaitsGetPuppet(void* self, TestGaitsPuppet* puppet) {
    const GaitsState* state = (const GaitsState*)self;
    *puppet = state->puppet;
}

static HaylenResult gaitsHearCut(void* user, const HaylenStruct* arguments, HaylenError* error) {
    GaitsState* state = (GaitsState*)user;
    const HaylenAnimation3DTimelinePlayers3DMoment* moment = (const HaylenAnimation3DTimelinePlayers3DMoment*)arguments;
    (void)error;
    state->camera = moment->camera;
    return HAYLEN_RESULT_OK;
}

static HaylenResult gaitsPlayScene(void* self, uint64_t tree, uint64_t root, HaylenError* error) {
    static const char document[] = "{\"name\": \"rise\", \"duration\": 1,"
                                   " \"cameras\": [{\"time\": 0, \"node\": \"Wide\"}, {\"time\": 0.5, \"node\": \"Close\"}],"
                                   " \"properties\": [{\"node\": \"Lamp\", \"property\": \"position\", \"keys\": [{\"time\": 0, \"value\": [0, 0, 0]}, {\"time\": 1, \"value\": [0, 1, 0]}]}]}";
    GaitsState* state = (GaitsState*)self;
    const HaylenAnimation3DTimelines3DTable* timelines = (const HaylenAnimation3DTimelines3DTable*)state->timelines.table;
    const HaylenAnimation3DTimelinePlayers3DTable* players = (const HaylenAnimation3DTimelinePlayers3DTable*)state->timelinePlayers.table;
    const HaylenCallback hear = {gaitsHearCut, state, NULL};
    HaylenAnimation3DTimelines3DOptions description;
    HaylenAnimation3DTimelinePlayers3DOptions options;
    HaylenHandle timeline = 0;
    HaylenResult result = HAYLEN_RESULT_OK;
    memset(&description, 0, sizeof description);
    description.header.type = HAYLEN_ANIMATION3D_TIMELINES3D_OPTIONS_TYPE;
    description.document = gaitsText(document);
    result = timelines->create(state->timelines.self, state->owner, &description, &timeline, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_ANIMATION3D_TIMELINE_PLAYERS3D_OPTIONS_TYPE;
    options.timeline = timeline;
    options.tree = tree;
    options.root = root;
    result = players->create(state->timelinePlayers.self, state->owner, &options, &state->scene, error);
    return result == HAYLEN_RESULT_OK ? players->listen(state->timelinePlayers.self, state->scene, HAYLEN_ANIMATION3D_TIMELINE_PLAYERS3D_EVENT_CAMERA_CUT, hear, state->owner, error) : result;
}

static HaylenResult gaitsSetSpeed(void* self, double speed, HaylenError* error) {
    const GaitsState* state = (const GaitsState*)self;
    const HaylenAnimationStateGraphPlayersTable* players = (const HaylenAnimationStateGraphPlayersTable*)state->players.table;
    HaylenVariant value;
    HaylenResult result = HAYLEN_RESULT_OK;
    uint32_t index = 0;
    memset(&value, 0, sizeof value);
    value.kind = HAYLEN_VARIANT_NUMBER;
    value.value.number = speed;
    for (index = 0; index < state->count && result == HAYLEN_RESULT_OK; ++index) {
        result = players->setParameter(state->players.self, state->characters[index], gaitsText("speed"), value, error);
    }

    return result;
}

static HaylenResult gaitsRest(void* self, HaylenError* error) {
    const GaitsState* state = (const GaitsState*)self;
    const HaylenAnimationStateGraphPlayersTable* players = (const HaylenAnimationStateGraphPlayersTable*)state->players.table;
    HaylenResult result = HAYLEN_RESULT_OK;
    uint32_t index = 0;
    for (index = 0; index < state->count && result == HAYLEN_RESULT_OK; ++index) {
        result = players->travel(state->players.self, state->characters[index], gaitsText("stand"), error);
    }

    return result;
}

static HaylenResult gaitsHalt(void* self, HaylenError* error) {
    const GaitsState* state = (const GaitsState*)self;
    const HaylenAnimationStateGraphPlayersTable* players = (const HaylenAnimationStateGraphPlayersTable*)state->players.table;
    HaylenResult result = HAYLEN_RESULT_OK;
    uint32_t index = 0;
    for (index = 0; index < state->count && result == HAYLEN_RESULT_OK; ++index) {
        result = players->trigger(state->players.self, state->characters[index], gaitsText("halt"), error);
    }

    return result;
}

static uint32_t gaitsCountChanges(void* self) {
    const GaitsState* state = (const GaitsState*)self;
    return state->changes;
}

static uint32_t gaitsCountSteps(void* self) {
    const GaitsState* state = (const GaitsState*)self;
    return state->steps;
}

static uint64_t gaitsGetCamera(void* self) {
    const GaitsState* state = (const GaitsState*)self;
    return state->camera;
}

// Moves the players and the timeline before the animators of the frame move, and then the puppet and the sprite animator, whose frame the node shows.
static HaylenResult gaitsUpdate(void* self, const HaylenStageContext* context, HaylenError* error) {
    GaitsState* state = (GaitsState*)self;
    const HaylenAnimationStateGraphPlayersTable* players = (const HaylenAnimationStateGraphPlayersTable*)state->players.table;
    const HaylenAnimation3DTimelinePlayers3DTable* scenes = (const HaylenAnimation3DTimelinePlayers3DTable*)state->timelinePlayers.table;
    const HaylenAnimation2DSpriteAnimators2DTable* sprites = (const HaylenAnimation2DSpriteAnimators2DTable*)state->spriteAnimators.table;
    HaylenResult result = HAYLEN_RESULT_OK;
    uint32_t index = 0;
    for (index = 0; index < state->count && result == HAYLEN_RESULT_OK; ++index) {
        result = players->update(state->players.self, state->characters[index], (float)context->delta, error);
    }

    state->puppetTime += context->delta;
    if (result == HAYLEN_RESULT_OK && state->scene != 0) {
        result = scenes->update(state->timelinePlayers.self, state->scene, (float)context->delta, error);
    }
    if (result != HAYLEN_RESULT_OK || state->sprite == 0) {
        return result;
    }

    result = sprites->update(state->spriteAnimators.self, state->sprite, (float)context->delta, error);
    return result == HAYLEN_RESULT_OK ? sprites->show(state->spriteAnimators.self, state->sprite, state->spriteTree, state->spriteNode, error) : result;
}

static HaylenResult gaitsStart(void* self, const HaylenKernel* kernel, HaylenError* error) {
    static const char document[] = "{\"parameters\": {\"speed\": 0, \"halt\": \"trigger\"},"
                                   " \"states\": {\"stand\": {\"clip\": \"stand\"}, \"walk\": {\"clip\": \"walk\"}},"
                                   " \"initial\": \"stand\","
                                   " \"transitions\": [{\"from\": \"stand\", \"to\": \"walk\", \"when\": \"speed > 0.5\"}, {\"from\": \"walk\", \"to\": \"stand\", \"when\": \"halt\"}]}";
    GaitsState* state = (GaitsState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    const HaylenAnimationStateGraphsTable* graphs = (const HaylenAnimationStateGraphsTable*)state->graphs.table;
    HaylenCoreLifetimesOptions owner;
    HaylenAnimationStateGraphsOptions options;
    HaylenResult result = HAYLEN_RESULT_OK;
    (void)kernel;
    memset(&owner, 0, sizeof owner);
    owner.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    result = lifetimes->create(state->lifetimes.self, &owner, &state->owner, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_ANIMATION_STATE_GRAPHS_OPTIONS_TYPE;
    options.document = gaitsText(document);
    return graphs->create(state->graphs.self, state->owner, &options, &state->graph, error);
}

static void gaitsStop(void* self) {
    GaitsState* state = (GaitsState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    lifetimes->end(state->lifetimes.self, state->owner);
    state->count = 0;
    state->sprite = 0;
    state->scene = 0;
}

static void gaitsRelease(void* self) {
    free(self);
}

// The state of each definition holds everything that the definition points to, which `gaitsRelease` frees.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_gaits(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static const TestGaitsTable table = {gaitsPlayOn2D, gaitsPlayOn3D, gaitsPlayOnSprite, gaitsPlayOnPuppet, gaitsPlayScene, gaitsSetSpeed, gaitsRest, gaitsHalt, gaitsCountChanges, gaitsCountSteps, gaitsGetCamera, gaitsGetPuppet};
    GaitsState* state = (GaitsState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->provisions[0].service = gaitsText(TEST_GAITS_SERVICE);
    state->provisions[0].object.table = &table;
    state->provisions[0].object.self = state;

    state->requirements[0].service = gaitsText(HAYLEN_CORE_LIFETIMES_SERVICE);
    state->requirements[0].resolved = &state->lifetimes;
    state->requirements[1].service = gaitsText(HAYLEN_ANIMATION_STATE_GRAPHS_SERVICE);
    state->requirements[1].resolved = &state->graphs;
    state->requirements[2].service = gaitsText(HAYLEN_ANIMATION_STATE_GRAPH_PLAYERS_SERVICE);
    state->requirements[2].resolved = &state->players;
    state->requirements[3].service = gaitsText(HAYLEN_ANIMATION2D_ANIMATORS2D_SERVICE);
    state->requirements[3].resolved = &state->animators2D;
    state->requirements[4].service = gaitsText(HAYLEN_ANIMATION3D_ANIMATORS3D_SERVICE);
    state->requirements[4].resolved = &state->animators3D;
    state->requirements[5].service = gaitsText(HAYLEN_ANIMATION2D_SPRITE_ANIMATORS2D_SERVICE);
    state->requirements[5].resolved = &state->spriteAnimators;
    state->requirements[6].service = gaitsText(HAYLEN_ANIMATION3D_TIMELINES3D_SERVICE);
    state->requirements[6].resolved = &state->timelines;
    state->requirements[7].service = gaitsText(HAYLEN_ANIMATION3D_TIMELINE_PLAYERS3D_SERVICE);
    state->requirements[7].resolved = &state->timelinePlayers;

    state->stages[0].stage = gaitsText(HAYLEN_STAGE_PRE_UPDATE);
    state->stages[0].run = gaitsUpdate;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = gaitsText("c-gaits");
    definition->name = gaitsText("Gaits of C");
    definition->version = gaitsText("1.0.0");
    definition->provisions = state->provisions;
    definition->provisionCount = 1;
    definition->requirements = state->requirements;
    definition->requirementCount = GAITS_REQUIREMENTS;
    definition->stages = state->stages;
    definition->stageCount = 1;
    definition->self = state;
    definition->start = gaitsStart;
    definition->stop = gaitsStop;
    definition->release = gaitsRelease;
    return HAYLEN_RESULT_OK;
}
