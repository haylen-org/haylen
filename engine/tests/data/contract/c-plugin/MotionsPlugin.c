#include "MotionsPlugin.h"

#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenAnimation.h"
#include "haylen/contract/c/HaylenAnimation3D.h"
#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenNodes.h"

// The services that the plugin requires, and the bones, the tracks and the keys of what it makes.
enum { MOTIONS_REQUIREMENTS = 5, MOTIONS_BONES = 2, MOTIONS_TRACKS = 2, MOTIONS_KEYS = 2 };

// What the plugin keeps for one engine, which its definition points to: the services that it provides and requires, the owner of what it makes and hears, and the steps it heard.
typedef struct MotionsState {
    HaylenServiceProvision provisions[1];
    HaylenServiceRequirement requirements[MOTIONS_REQUIREMENTS];
    HaylenObject lifetimes;
    HaylenObject animators;
    HaylenObject skeletons;
    HaylenObject clips;
    HaylenObject trees;
    HaylenOwner owner;
    uint32_t steps;
} MotionsState;

static HaylenString motionsText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

static bool motionsEqual(HaylenString text, const char* expected) {
    return text.size == strlen(expected) && memcmp(text.data, expected, text.size) == 0;
}

static HaylenAnimation3DSkeleton3DBone motionsBone(const char* name, bool hasParent, float height) {
    HaylenAnimation3DSkeleton3DBone bone;
    memset(&bone, 0, sizeof bone);
    bone.header.type = HAYLEN_ANIMATION3D_SKELETON3D_BONE_TYPE;
    bone.name = motionsText(name);
    bone.hasParent = hasParent;
    bone.rest.header.type = HAYLEN_ANIMATION3D_SKELETON3D_TRANSFORM_TYPE;
    bone.rest.position.y = height;
    bone.rest.rotation.w = 1.0F;
    bone.rest.scale.x = 1.0F;
    bone.rest.scale.y = 1.0F;
    bone.rest.scale.z = 1.0F;
    return bone;
}

static HaylenAnimation3DClips3DTrack motionsTrack(const char* bone, const char* property, uint32_t type, const float* times, const float* values, size_t valuesCount) {
    HaylenAnimation3DClips3DTrack track;
    memset(&track, 0, sizeof track);
    track.header.type = HAYLEN_ANIMATION3D_CLIPS3D_TRACK_TYPE;
    track.target = motionsText(bone);
    track.property = motionsText(property);
    track.type = type;
    track.interpolation = HAYLEN_ANIMATION_INTERPOLATION_LINEAR;
    track.times = times;
    track.timesCount = MOTIONS_KEYS;
    track.values = values;
    track.valuesCount = valuesCount;
    return track;
}

static HaylenResult motionsAddSkeleton(const MotionsState* state, uint64_t tree, uint64_t node, HaylenError* error) {
    const HaylenAnimation3DSkeletons3DTable* skeletons = (const HaylenAnimation3DSkeletons3DTable*)state->skeletons.table;
    const HaylenAnimation3DAnimators3DTable* animators = (const HaylenAnimation3DAnimators3DTable*)state->animators.table;
    const HaylenAnimation3DSkeleton3DBone bones[MOTIONS_BONES] = {motionsBone("Hips", false, 1.0F), motionsBone("Hand", true, 0.5F)};
    HaylenAnimation3DSkeletons3DOptions options;
    HaylenHandle skeleton = 0;
    HaylenResult result = HAYLEN_RESULT_OK;
    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_ANIMATION3D_SKELETONS3D_OPTIONS_TYPE;
    options.bones = bones;
    options.bonesCount = MOTIONS_BONES;
    result = skeletons->create(state->skeletons.self, state->owner, &options, &skeleton, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    result = animators->setSkeleton(state->animators.self, tree, node, skeleton, error);
    (void)skeletons->release(state->skeletons.self, skeleton, NULL);
    return result;
}

// Makes a clip, gives it to the animator, which holds it from then on, and lets the handle go.
static HaylenResult motionsAddClip(const MotionsState* state, uint64_t tree, uint64_t node, const HaylenAnimation3DClips3DOptions* options, HaylenError* error) {
    const HaylenAnimation3DClips3DTable* clips = (const HaylenAnimation3DClips3DTable*)state->clips.table;
    const HaylenAnimation3DAnimators3DTable* animators = (const HaylenAnimation3DAnimators3DTable*)state->animators.table;
    HaylenHandle clip = 0;
    HaylenResult result = clips->create(state->clips.self, state->owner, options, &clip, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    result = animators->addClip(state->animators.self, tree, node, clip, error);
    (void)clips->release(state->clips.self, clip, NULL);
    return result;
}

static HaylenResult motionsAddClips(const MotionsState* state, uint64_t tree, uint64_t node, HaylenError* error) {
    static const float times[MOTIONS_KEYS] = {0.0F, 1.0F};
    static const float still[] = {0.0F, 1.0F, 0.0F, 0.0F, 1.0F, 0.0F};
    static const float ahead[] = {0.0F, 1.0F, 0.0F, 0.0F, 1.0F, 2.0F};
    static const float raised[] = {0.0F, 0.0F, 0.0F, 1.0F, 0.70710678F, 0.0F, 0.0F, 0.70710678F};
    const HaylenAnimation3DClips3DTrack stand = motionsTrack("Hips", "position", HAYLEN_ANIMATION3D_CLIPS3D_KEY_TYPE_VEC3, times, still, sizeof still / sizeof still[0]);
    const HaylenAnimation3DClips3DTrack walk[MOTIONS_TRACKS] = {
        motionsTrack("Hips", "position", HAYLEN_ANIMATION3D_CLIPS3D_KEY_TYPE_VEC3, times, ahead, sizeof ahead / sizeof ahead[0]),
        motionsTrack("Hand", "rotation", HAYLEN_ANIMATION3D_CLIPS3D_KEY_TYPE_QUAT, times, raised, sizeof raised / sizeof raised[0]),
    };
    HaylenAnimation3DClips3DEvent step;
    HaylenAnimation3DClips3DOptions options;
    HaylenResult result = HAYLEN_RESULT_OK;
    memset(&step, 0, sizeof step);
    step.header.type = HAYLEN_ANIMATION3D_CLIPS3D_EVENT_TYPE;
    step.time = 0.5F;
    step.name = motionsText("step");

    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_ANIMATION3D_CLIPS3D_OPTIONS_TYPE;
    options.name = motionsText("stand");
    options.tracks = &stand;
    options.tracksCount = 1;
    result = motionsAddClip(state, tree, node, &options, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    options.name = motionsText("walk");
    options.tracks = walk;
    options.tracksCount = MOTIONS_TRACKS;
    options.events = &step;
    options.eventsCount = 1;
    return motionsAddClip(state, tree, node, &options, error);
}

static HaylenResult motionsHear(void* user, const HaylenStruct* arguments, HaylenError* error) {
    MotionsState* state = (MotionsState*)user;
    const HaylenNodesTreesTold* told = (const HaylenNodesTreesTold*)arguments;
    const HaylenVariantMap* fields = &told->value.value.map;
    (void)error;
    for (size_t index = 0; told->value.kind == HAYLEN_VARIANT_MAP && index < fields->count; ++index) {
        const HaylenVariant* value = &fields->values[index];
        if (motionsEqual(fields->keys[index], "name") && value->kind == HAYLEN_VARIANT_STRING && motionsEqual(value->value.string, "step")) {
            ++state->steps;
        }
    }

    return HAYLEN_RESULT_OK;
}

static HaylenResult motionsWalk(void* self, uint64_t tree, uint64_t node, float seconds, HaylenError* error) {
    const MotionsState* state = (const MotionsState*)self;
    const HaylenAnimation3DAnimators3DTable* animators = (const HaylenAnimation3DAnimators3DTable*)state->animators.table;
    HaylenAnimation3DAnimators3DCrossfade fade;
    memset(&fade, 0, sizeof fade);
    fade.header.type = HAYLEN_ANIMATION3D_ANIMATORS3D_CROSSFADE_TYPE;
    fade.seconds = seconds;
    return animators->crossfade(state->animators.self, tree, node, motionsText("walk"), &fade, error);
}

static HaylenResult motionsAnimate(void* self, uint64_t tree, uint64_t node, HaylenError* error) {
    MotionsState* state = (MotionsState*)self;
    const HaylenAnimation3DAnimators3DTable* animators = (const HaylenAnimation3DAnimators3DTable*)state->animators.table;
    const HaylenNodesTreesTable* trees = (const HaylenNodesTreesTable*)state->trees.table;
    const HaylenCallback hear = {motionsHear, state, NULL};
    HaylenAnimation3DAnimators3DRootMotion root;
    HaylenResult result = motionsAddSkeleton(state, tree, node, error);
    if (result == HAYLEN_RESULT_OK) {
        result = motionsAddClips(state, tree, node, error);
    }

    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    memset(&root, 0, sizeof root);
    root.header.type = HAYLEN_ANIMATION3D_ANIMATORS3D_ROOT_MOTION_TYPE;
    root.bone = motionsText("Hips");
    root.moveNode = true;
    result = animators->setRootMotion(state->animators.self, tree, node, &root, error);
    return result == HAYLEN_RESULT_OK ? trees->listenComponent(state->trees.self, tree, node, motionsText("animator3d"), motionsText("event"), hear, state->owner, error) : result;
}

static uint32_t motionsCountSteps(void* self) {
    const MotionsState* state = (const MotionsState*)self;
    return state->steps;
}

static HaylenResult motionsStart(void* self, const HaylenKernel* kernel, HaylenError* error) {
    MotionsState* state = (MotionsState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    HaylenCoreLifetimesOptions owner;
    (void)kernel;
    memset(&owner, 0, sizeof owner);
    owner.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    return lifetimes->create(state->lifetimes.self, &owner, &state->owner, error);
}

static void motionsStop(void* self) {
    const MotionsState* state = (const MotionsState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    lifetimes->end(state->lifetimes.self, state->owner);
}

static void motionsRelease(void* self) {
    free(self);
}

// The state of each definition holds everything that the definition points to, which `motionsRelease` frees.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_motions(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static const TestMotionsTable table = {motionsAnimate, motionsWalk, motionsCountSteps};
    MotionsState* state = (MotionsState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->provisions[0].service = motionsText(TEST_MOTIONS_SERVICE);
    state->provisions[0].object.table = &table;
    state->provisions[0].object.self = state;

    state->requirements[0].service = motionsText(HAYLEN_CORE_LIFETIMES_SERVICE);
    state->requirements[0].resolved = &state->lifetimes;
    state->requirements[1].service = motionsText(HAYLEN_ANIMATION3D_ANIMATORS3D_SERVICE);
    state->requirements[1].resolved = &state->animators;
    state->requirements[2].service = motionsText(HAYLEN_ANIMATION3D_SKELETONS3D_SERVICE);
    state->requirements[2].resolved = &state->skeletons;
    state->requirements[3].service = motionsText(HAYLEN_ANIMATION3D_CLIPS3D_SERVICE);
    state->requirements[3].resolved = &state->clips;
    state->requirements[4].service = motionsText(HAYLEN_NODES_TREES_SERVICE);
    state->requirements[4].resolved = &state->trees;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = motionsText("c-motions");
    definition->name = motionsText("Motions of C");
    definition->version = motionsText("1.0.0");
    definition->provisions = state->provisions;
    definition->provisionCount = 1;
    definition->requirements = state->requirements;
    definition->requirementCount = MOTIONS_REQUIREMENTS;
    definition->self = state;
    definition->start = motionsStart;
    definition->stop = motionsStop;
    definition->release = motionsRelease;
    return HAYLEN_RESULT_OK;
}
