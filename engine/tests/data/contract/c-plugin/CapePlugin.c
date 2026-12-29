#include "CapePlugin.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenAnimation.h"
#include "haylen/contract/c/HaylenAnimation2D.h"
#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenNodes.h"

// The services that the plugin requires, and the longest name of a bone that a modifier keeps.
enum { CAPES_REQUIREMENTS = 4, CAPES_NAME = 32 };

// A modifier of the kind: the bone that it names and its index, how fast it turns, the turn it reached and whether it is still on its way.
typedef struct CapeModifier {
    char name[CAPES_NAME];
    uint64_t bone;
    float speed;
    float turn;
    bool started;
    bool moving;
    struct CapeModifier* next;
} CapeModifier;

// What the plugin keeps for one engine, which its definition points to: the services that it provides and requires, the owner of what it adds, its modifiers and the steps it heard.
typedef struct CapesState {
    HaylenServiceProvision provisions[1];
    HaylenServiceRequirement requirements[CAPES_REQUIREMENTS];
    HaylenObject lifetimes;
    HaylenObject modifiers;
    HaylenObject animators;
    HaylenObject trees;
    HaylenOwner owner;
    CapeModifier* first;
    uint32_t steps;
} CapesState;

static HaylenString capesText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

static bool capesEqual(HaylenString text, const char* expected) {
    return text.size == strlen(expected) && memcmp(text.data, expected, text.size) == 0;
}

static HaylenResult capesRefuse(HaylenError* error, const char* message) {
    error->write(error->user, capesText(message), capesText(""));
    return HAYLEN_RESULT_INVALID;
}

static CapeModifier* capesModifier(uint64_t modifier) {
    return (CapeModifier*)(uintptr_t)modifier;
}

static const HaylenVariant* capesField(const HaylenVariant* description, const char* key) {
    for (size_t index = 0; description->kind == HAYLEN_VARIANT_MAP && index < description->value.map.count; ++index) {
        if (capesEqual(description->value.map.keys[index], key)) {
            return &description->value.map.values[index];
        }
    }

    return NULL;
}

static bool capesNames(const HaylenVariant* value, const char* expected) {
    return value != NULL && value->kind == HAYLEN_VARIANT_STRING && capesEqual(value->value.string, expected);
}

static HaylenResult capesCreate(void* self, const HaylenAnimation2DSkeletonModifier2DOptions* options, uint64_t* result, HaylenError* error) {
    CapesState* state = (CapesState*)self;
    const HaylenVariant* bone = capesField(&options->description, "bone");
    const HaylenVariant* speed = capesField(&options->description, "speed");
    CapeModifier* modifier = NULL;
    if (bone == NULL || bone->kind != HAYLEN_VARIANT_STRING || bone->value.string.size >= CAPES_NAME || speed == NULL || speed->kind != HAYLEN_VARIANT_NUMBER) {
        return capesRefuse(error, "The cape needs a \"bone\" and a \"speed\".");
    }

    modifier = (CapeModifier*)calloc(1, sizeof *modifier);
    if (modifier == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    memcpy(modifier->name, bone->value.string.data, bone->value.string.size);
    modifier->speed = (float)speed->value.number;
    modifier->next = state->first;
    state->first = modifier;
    *result = (uint64_t)(uintptr_t)modifier;
    return HAYLEN_RESULT_OK;
}

static HaylenResult capesBind(void* self, uint64_t modifier, HaylenObject skeleton, HaylenError* error) {
    const HaylenAnimation2DSkeleton2DTable* table = (const HaylenAnimation2DSkeleton2DTable*)skeleton.table;
    CapeModifier* cape = capesModifier(modifier);
    (void)self;
    if (table->findBone(skeleton.self, capesText(cape->name), &cape->bone, error) != HAYLEN_RESULT_OK) {
        return capesRefuse(error, "The skeleton lacks the bone of the cape.");
    }

    return HAYLEN_RESULT_OK;
}

static HaylenResult capesApply(void* self, uint64_t modifier, HaylenObject pose, HaylenError* error) {
    const HaylenAnimation2DModifierPose2DTable* table = (const HaylenAnimation2DModifierPose2DTable*)pose.table;
    CapeModifier* cape = capesModifier(modifier);
    const float step = cape->speed * table->getDeltaSeconds(pose.self);
    HaylenAnimation2DSkeleton2DTransform bone;
    HaylenAnimation2DSkeleton2DTransform target;
    float gap = 0.0F;
    HaylenResult result = table->getModelTransform(pose.self, cape->bone, &bone, error);
    (void)self;
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    if (!cape->started) {
        cape->turn = bone.rotation;
        cape->started = true;
    }

    table->getTarget(pose.self, &target);
    gap = atan2f(target.position.y - bone.position.y, target.position.x - bone.position.x) - cape->turn;
    cape->moving = fabsf(gap) > step;
    cape->turn += cape->moving ? copysignf(step, gap) : gap;
    return table->rotateModel(pose.self, cape->bone, cape->turn - bone.rotation, error);
}

static bool capesIsMoving(void* self, uint64_t modifier) {
    (void)self;
    return capesModifier(modifier)->moving;
}

static HaylenResult capesReset(void* self, uint64_t modifier, HaylenError* error) {
    (void)self;
    (void)error;
    capesModifier(modifier)->started = false;
    return HAYLEN_RESULT_OK;
}

static HaylenResult capesSave(void* self, uint64_t modifier, HaylenSink values, HaylenError* error) {
    const CapeModifier* cape = capesModifier(modifier);
    const float kept[2] = {cape->started ? 1.0F : 0.0F, cape->turn};
    HaylenAnimation2DSkeletonModifier2DValues run;
    (void)self;
    (void)error;
    memset(&run, 0, sizeof run);
    run.header.type = HAYLEN_ANIMATION2D_SKELETON_MODIFIER2D_VALUES_TYPE;
    run.values = kept;
    run.valuesCount = 2;
    values.write(values.user, &run);
    return HAYLEN_RESULT_OK;
}

static HaylenResult capesRestore(void* self, uint64_t modifier, const float* values, size_t valuesCount, HaylenError* error) {
    CapeModifier* cape = capesModifier(modifier);
    (void)self;
    if (valuesCount != 2) {
        return capesRefuse(error, "The cape keeps two values.");
    }

    cape->started = values[0] > 0.0F;
    cape->turn = values[1];
    return HAYLEN_RESULT_OK;
}

static void capesDestroy(void* self, uint64_t modifier) {
    CapesState* state = (CapesState*)self;
    CapeModifier* cape = capesModifier(modifier);
    CapeModifier** link = &state->first;
    while (*link != cape) {
        link = &(*link)->next;
    }

    *link = cape->next;
    free(cape);
}

static HaylenResult capesHear(void* user, const HaylenStruct* arguments, HaylenError* error) {
    CapesState* state = (CapesState*)user;
    const HaylenNodesTreesTold* told = (const HaylenNodesTreesTold*)arguments;
    const HaylenVariant* name = capesField(&told->value, "name");
    const HaylenVariant* data = capesField(&told->value, "data");
    const HaylenVariant* foot = data != NULL ? capesField(data, "foot") : NULL;
    (void)error;
    if (capesNames(name, "step") && capesNames(foot, "left")) {
        ++state->steps;
    }

    return HAYLEN_RESULT_OK;
}

static HaylenResult capesAddLayer(const CapesState* state, uint64_t tree, uint64_t node, HaylenError* error) {
    const HaylenAnimation2DAnimators2DTable* animators = (const HaylenAnimation2DAnimators2DTable*)state->animators.table;
    HaylenAnimationBoneWeight mask;
    HaylenAnimationAnimatorLayer layer;
    memset(&mask, 0, sizeof mask);
    mask.header.type = HAYLEN_ANIMATION_BONE_WEIGHT_TYPE;
    mask.bone = capesText("body");
    mask.weight = 1.0F;
    memset(&layer, 0, sizeof layer);
    layer.header.type = HAYLEN_ANIMATION_ANIMATOR_LAYER_TYPE;
    layer.clip = capesText("lift");
    layer.weight = 1.0F;
    layer.mask = &mask;
    layer.maskCount = 1;
    layer.loop = HAYLEN_ANIMATION_LOOP_ONCE;
    layer.speed = 1.0F;
    layer.holding = true;
    return animators->addLayer(state->animators.self, tree, node, capesText("cape"), &layer, error);
}

static HaylenResult capesAddModifier(const CapesState* state, uint64_t tree, uint64_t node, uint64_t wind, HaylenError* error) {
    const HaylenAnimation2DAnimators2DTable* animators = (const HaylenAnimation2DAnimators2DTable*)state->animators.table;
    const HaylenString keys[3] = {capesText("bone"), capesText("kind"), capesText("speed")};
    HaylenVariant values[3];
    HaylenVariant description;
    HaylenAnimation2DAnimators2DModifierOptions options;
    memset(values, 0, sizeof values);
    values[0].kind = HAYLEN_VARIANT_STRING;
    values[0].value.string = capesText("lower");
    values[1].kind = HAYLEN_VARIANT_STRING;
    values[1].value.string = capesText("c-capes.swing");
    values[2].kind = HAYLEN_VARIANT_NUMBER;
    values[2].value.number = 100.0;
    memset(&description, 0, sizeof description);
    description.kind = HAYLEN_VARIANT_MAP;
    description.value.map.keys = keys;
    description.value.map.values = values;
    description.value.map.count = 3;
    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_ANIMATION2D_ANIMATORS2D_MODIFIER_OPTIONS_TYPE;
    options.weight = 1.0F;
    options.targetNode = wind;
    options.target.header.type = HAYLEN_ANIMATION2D_SKELETON2D_TRANSFORM_TYPE;
    return animators->addModifier(state->animators.self, tree, node, capesText("cape"), description, &options, error);
}

static HaylenResult capesDress(void* self, uint64_t tree, uint64_t node, uint64_t wind, HaylenError* error) {
    CapesState* state = (CapesState*)self;
    const HaylenNodesTreesTable* trees = (const HaylenNodesTreesTable*)state->trees.table;
    const HaylenCallback hear = {capesHear, state, NULL};
    HaylenResult result = capesAddLayer(state, tree, node, error);
    if (result == HAYLEN_RESULT_OK) {
        result = capesAddModifier(state, tree, node, wind, error);
    }

    return result == HAYLEN_RESULT_OK ? trees->listenComponent(state->trees.self, tree, node, capesText("animator2d"), capesText("event"), hear, state->owner, error) : result;
}

static uint32_t capesCountSteps(void* self) {
    const CapesState* state = (const CapesState*)self;
    return state->steps;
}

static HaylenResult capesStart(void* self, const HaylenKernel* kernel, HaylenError* error) {
    static const HaylenAnimation2DSkeletonModifier2DTable kindTable = {capesCreate, capesBind, capesApply, capesIsMoving, capesReset, capesSave, capesRestore, capesDestroy};
    CapesState* state = (CapesState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    const HaylenAnimation2DSkeletonModifiers2DTable* modifiers = (const HaylenAnimation2DSkeletonModifiers2DTable*)state->modifiers.table;
    const HaylenObject kind = {&kindTable, state};
    HaylenCoreLifetimesOptions owner;
    HaylenHandle added = 0;
    HaylenResult result = HAYLEN_RESULT_OK;
    (void)kernel;

    memset(&owner, 0, sizeof owner);
    owner.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    result = lifetimes->create(state->lifetimes.self, &owner, &state->owner, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    return modifiers->add(state->modifiers.self, capesText("c-capes.swing"), kind, state->owner, &added, error);
}

static void capesStop(void* self) {
    const CapesState* state = (const CapesState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    lifetimes->end(state->lifetimes.self, state->owner);
}

// The engine destroys no modifier of a kind that left, so those that apps still hold go here.
static void capesRelease(void* self) {
    CapesState* state = (CapesState*)self;
    while (state->first != NULL) {
        capesDestroy(state, (uint64_t)(uintptr_t)state->first);
    }

    free(state);
}

// The state of each definition holds everything that the definition points to, which `capesRelease` frees.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_capes(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static const TestCapesTable table = {capesDress, capesCountSteps};
    CapesState* state = (CapesState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->provisions[0].service = capesText(TEST_CAPES_SERVICE);
    state->provisions[0].object.table = &table;
    state->provisions[0].object.self = state;

    state->requirements[0].service = capesText(HAYLEN_CORE_LIFETIMES_SERVICE);
    state->requirements[0].resolved = &state->lifetimes;
    state->requirements[1].service = capesText(HAYLEN_ANIMATION2D_SKELETON_MODIFIERS2D_SERVICE);
    state->requirements[1].resolved = &state->modifiers;
    state->requirements[2].service = capesText(HAYLEN_ANIMATION2D_ANIMATORS2D_SERVICE);
    state->requirements[2].resolved = &state->animators;
    state->requirements[3].service = capesText(HAYLEN_NODES_TREES_SERVICE);
    state->requirements[3].resolved = &state->trees;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = capesText("c-capes");
    definition->name = capesText("Capes of C");
    definition->version = capesText("1.0.0");
    definition->provisions = state->provisions;
    definition->provisionCount = 1;
    definition->requirements = state->requirements;
    definition->requirementCount = CAPES_REQUIREMENTS;
    definition->self = state;
    definition->start = capesStart;
    definition->stop = capesStop;
    definition->release = capesRelease;
    return HAYLEN_RESULT_OK;
}
