#include "FollowBonePlugin.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenAnimation3D.h"
#include "haylen/contract/c/HaylenCore.h"

// One modifier of an animator, whose address is its number, in the list of its kind.
typedef struct FollowModifier {
    struct FollowModifier* next;
    char* name;
    float speed;
    uint64_t bone;
    bool started;
    bool moving;
    HaylenVec3 position;
} FollowModifier;

// What the plugin keeps for one engine, which its definition points to.
typedef struct FollowState {
    HaylenServiceRequirement requirements[2];
    HaylenObject lifetimes;
    HaylenObject modifiers;
    HaylenOwner owner;
    FollowModifier* first;
} FollowState;

static HaylenString followText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

static HaylenResult followRefuse(HaylenError* error, const char* message) {
    error->write(error->user, followText(message), followText(""));
    return HAYLEN_RESULT_INVALID;
}

static FollowModifier* followModifier(uint64_t modifier) {
    return (FollowModifier*)(uintptr_t)modifier;
}

static const HaylenVariant* followField(const HaylenVariant* description, const char* key) {
    for (size_t index = 0; description->kind == HAYLEN_VARIANT_MAP && index < description->value.map.count; ++index) {
        const HaylenString name = description->value.map.keys[index];
        if (name.size == strlen(key) && memcmp(name.data, key, name.size) == 0) {
            return &description->value.map.values[index];
        }
    }

    return NULL;
}

static HaylenResult followCreate(void* self, const HaylenAnimation3DSkeletonModifier3DOptions* options, uint64_t* result, HaylenError* error) {
    FollowState* state = (FollowState*)self;
    const HaylenVariant* bone = followField(&options->description, "bone");
    const HaylenVariant* speed = followField(&options->description, "speed");
    FollowModifier* modifier = NULL;
    if (bone == NULL || bone->kind != HAYLEN_VARIANT_STRING || speed == NULL || speed->kind != HAYLEN_VARIANT_NUMBER) {
        return followRefuse(error, "The modifier needs a \"bone\" and a \"speed\".");
    }

    modifier = (FollowModifier*)calloc(1, sizeof *modifier);
    if (modifier == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    modifier->name = (char*)calloc(bone->value.string.size + 1, 1);
    if (modifier->name == NULL) {
        free(modifier);
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    memcpy(modifier->name, bone->value.string.data, bone->value.string.size);
    modifier->speed = (float)speed->value.number;
    modifier->next = state->first;
    state->first = modifier;
    *result = (uint64_t)(uintptr_t)modifier;
    return HAYLEN_RESULT_OK;
}

static HaylenResult followBind(void* self, uint64_t modifier, HaylenObject skeleton, HaylenError* error) {
    const HaylenAnimation3DSkeleton3DTable* table = (const HaylenAnimation3DSkeleton3DTable*)skeleton.table;
    FollowModifier* follow = followModifier(modifier);
    char message[160];
    (void)self;
    if (table->findBone(skeleton.self, followText(follow->name), &follow->bone, error) == HAYLEN_RESULT_OK) {
        return HAYLEN_RESULT_OK;
    }

    snprintf(message, sizeof message, "The skeleton lacks the bone \"%s\" that the modifier moves.", follow->name);
    return followRefuse(error, message);
}

static HaylenResult followApply(void* self, uint64_t modifier, HaylenObject pose, HaylenError* error) {
    const HaylenAnimation3DModifierPose3DTable* table = (const HaylenAnimation3DModifierPose3DTable*)pose.table;
    FollowModifier* follow = followModifier(modifier);
    const float step = follow->speed * table->getDeltaSeconds(pose.self);
    HaylenAnimation3DSkeleton3DTransform bone;
    HaylenAnimation3DSkeleton3DTransform target;
    HaylenVec3 offset;
    float distance = 0.0F;
    float share = 1.0F;
    HaylenResult result = table->getModel(pose.self, follow->bone, &bone, error);
    (void)self;
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    if (!follow->started) {
        follow->position = bone.position;
        follow->started = true;
    }

    table->getTarget(pose.self, &target);
    offset.x = target.position.x - follow->position.x;
    offset.y = target.position.y - follow->position.y;
    offset.z = target.position.z - follow->position.z;
    distance = sqrtf(offset.x * offset.x + offset.y * offset.y + offset.z * offset.z);
    follow->moving = distance > step;
    if (follow->moving) {
        share = step / distance;
    }

    follow->position.x += offset.x * share;
    follow->position.y += offset.y * share;
    follow->position.z += offset.z * share;
    bone.position = follow->position;
    return table->setModel(pose.self, follow->bone, &bone, error);
}

static bool followIsMoving(void* self, uint64_t modifier) {
    (void)self;
    return followModifier(modifier)->moving;
}

static HaylenResult followReset(void* self, uint64_t modifier, HaylenError* error) {
    (void)self;
    (void)error;
    followModifier(modifier)->started = false;
    return HAYLEN_RESULT_OK;
}

static HaylenResult followSave(void* self, uint64_t modifier, HaylenSink values, HaylenError* error) {
    const FollowModifier* follow = followModifier(modifier);
    float kept[4];
    HaylenAnimation3DSkeletonModifier3DValues run;
    (void)self;
    (void)error;
    kept[0] = follow->started ? 1.0F : 0.0F;
    kept[1] = follow->position.x;
    kept[2] = follow->position.y;
    kept[3] = follow->position.z;
    memset(&run, 0, sizeof run);
    run.header.type = HAYLEN_ANIMATION3D_SKELETON_MODIFIER3D_VALUES_TYPE;
    run.values = kept;
    run.valuesCount = 4;
    values.write(values.user, &run);
    return HAYLEN_RESULT_OK;
}

static HaylenResult followRestore(void* self, uint64_t modifier, const float* values, size_t valuesCount, HaylenError* error) {
    FollowModifier* follow = followModifier(modifier);
    (void)self;
    if (valuesCount != 4) {
        return followRefuse(error, "The modifier keeps four values.");
    }

    follow->started = values[0] > 0.0F;
    follow->position.x = values[1];
    follow->position.y = values[2];
    follow->position.z = values[3];
    return HAYLEN_RESULT_OK;
}

// The bone keeps its place in the space of the skeleton, so the kind keeps no point of the world.
static HaylenResult followShiftOrigin(void* self, uint64_t modifier, HaylenDVec3 offset, HaylenError* error) {
    (void)self;
    (void)modifier;
    (void)offset;
    (void)error;
    return HAYLEN_RESULT_OK;
}

static void followDestroy(void* self, uint64_t modifier) {
    FollowState* state = (FollowState*)self;
    FollowModifier* follow = followModifier(modifier);
    FollowModifier** link = &state->first;
    while (*link != follow) {
        link = &(*link)->next;
    }

    *link = follow->next;
    free(follow->name);
    free(follow);
}

static HaylenResult followStart(void* self, const HaylenKernel* kernel, HaylenError* error) {
    static const HaylenAnimation3DSkeletonModifier3DTable kindTable = {followCreate, followBind, followApply, followIsMoving, followReset, followSave, followRestore, followShiftOrigin, followDestroy};
    FollowState* state = (FollowState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    const HaylenAnimation3DSkeletonModifiers3DTable* modifiers = (const HaylenAnimation3DSkeletonModifiers3DTable*)state->modifiers.table;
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

    return modifiers->add(state->modifiers.self, followText("c-follow-bone.follow"), kind, state->owner, &added, error);
}

static void followStop(void* self) {
    const FollowState* state = (const FollowState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    lifetimes->end(state->lifetimes.self, state->owner);
}

// The engine destroys no modifier of a kind that left, so those that apps still hold go here.
static void followRelease(void* self) {
    FollowState* state = (FollowState*)self;
    while (state->first != NULL) {
        followDestroy(state, (uint64_t)(uintptr_t)state->first);
    }

    free(state);
}

HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_follow_bone(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    FollowState* state = (FollowState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->requirements[0].service = followText(HAYLEN_CORE_LIFETIMES_SERVICE);
    state->requirements[0].resolved = &state->lifetimes;
    state->requirements[1].service = followText(HAYLEN_ANIMATION3D_SKELETON_MODIFIERS3D_SERVICE);
    state->requirements[1].resolved = &state->modifiers;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = followText("c-follow-bone");
    definition->name = followText("Follow bone of C");
    definition->version = followText("1.0.0");
    definition->requirements = state->requirements;
    definition->requirementCount = 2;
    definition->self = state;
    definition->start = followStart;
    definition->stop = followStop;
    definition->release = followRelease;
    return HAYLEN_RESULT_OK;
}
