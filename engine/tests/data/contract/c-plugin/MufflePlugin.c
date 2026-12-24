#include "MufflePlugin.h"

#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenAudio.h"
#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenTweens.h"

// The services that the plugin requires.
enum { MUFFLE_REQUIREMENTS = 5 };

// What the plugin keeps for one engine, which its definition points to: the services that it provides and requires, the owner of what it makes and its lowpass.
typedef struct MuffleState {
    HaylenServiceProvision provisions[1];
    HaylenServiceRequirement requirements[MUFFLE_REQUIREMENTS];
    HaylenObject lifetimes;
    HaylenObject types;
    HaylenObject mixer;
    HaylenObject effects;
    HaylenObject tweens;
    HaylenOwner owner;
    HaylenHandle lowpass;
} MuffleState;

// The first effect of a bus, which the listing of the mixer hands over while it runs.
typedef struct MuffleSearch {
    const MuffleState* state;
    HaylenHandle found;
    HaylenResult result;
    HaylenError* error;
} MuffleSearch;

static HaylenString muffleText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

static HaylenVariant muffleNumber(double number) {
    HaylenVariant value;
    memset(&value, 0, sizeof value);
    value.kind = HAYLEN_VARIANT_NUMBER;
    value.value.number = number;
    return value;
}

static HaylenResult muffleFindBus(const MuffleState* state, const char* name, HaylenHandle* bus, HaylenError* error) {
    const HaylenAudioMixerTable* mixer = (const HaylenAudioMixerTable*)state->mixer.table;
    return mixer->findBus(state->mixer.self, muffleText(name), bus, error);
}

static HaylenResult muffleMoveTo(void* self, float cutoff, float seconds, HaylenError* error) {
    const MuffleState* state = (const MuffleState*)self;
    const HaylenAudioEffectsTable* effects = (const HaylenAudioEffectsTable*)state->effects.table;
    const HaylenTweensTweensTable* tweens = (const HaylenTweensTweensTable*)state->tweens.table;
    const HaylenCallback finished = {NULL, NULL, NULL};
    HaylenTweensTweensOptions options;
    HaylenInstance lowpass;
    HaylenHandle tween = 0;
    const HaylenResult result = effects->getInstance(state->effects.self, state->lowpass, &lowpass, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_TWEENS_TWEENS_OPTIONS_TYPE;
    options.to = muffleNumber(cutoff);
    options.duration = seconds;
    options.processMode = HAYLEN_CORE_PROCESS_MODE_ALWAYS;
    options.target = state->owner;
    return tweens->animate(state->tweens.self, lowpass, muffleText("cutoff"), finished, &options, &tween, error);
}

static void muffleSee(void* user, const void* item) {
    MuffleSearch* search = (MuffleSearch*)user;
    const HaylenAudioMixerEffectEntry* entry = (const HaylenAudioMixerEffectEntry*)item;
    const HaylenAudioEffectsTable* effects = (const HaylenAudioEffectsTable*)search->state->effects.table;
    if (search->found == 0 && search->result == HAYLEN_RESULT_OK) {
        search->result = effects->fromObject(search->state->effects.self, entry->effect, 0, &search->found, search->error);
    }
}

static HaylenResult muffleSetCeiling(void* self, float threshold, HaylenError* error) {
    const MuffleState* state = (const MuffleState*)self;
    const HaylenAudioMixerTable* mixer = (const HaylenAudioMixerTable*)state->mixer.table;
    const HaylenAudioEffectsTable* effects = (const HaylenAudioEffectsTable*)state->effects.table;
    const HaylenCoreTypesTable* types = (const HaylenCoreTypesTable*)state->types.table;
    MuffleSearch search = {state, 0, HAYLEN_RESULT_OK, error};
    const HaylenSink sink = {muffleSee, &search};
    HaylenInstance limiter;
    HaylenHandle master = 0;
    uint32_t property = 0;
    HaylenResult result = muffleFindBus(state, "master", &master, error);
    if (result == HAYLEN_RESULT_OK) {
        result = mixer->listBusEffects(state->mixer.self, master, sink, error);
    }

    result = result == HAYLEN_RESULT_OK ? search.result : result;
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    result = effects->getInstance(state->effects.self, search.found, &limiter, error);
    if (result == HAYLEN_RESULT_OK) {
        result = types->findProperty(state->types.self, limiter.type, muffleText("threshold"), &property, error);
    }

    if (result == HAYLEN_RESULT_OK) {
        result = types->write(state->types.self, limiter, property, muffleNumber(threshold), error);
    }

    // The bus keeps its limiter, so the handle that found it goes at once.
    effects->release(state->effects.self, search.found, NULL);
    return result;
}

static HaylenResult muffleTakeOff(void* self, HaylenError* error) {
    const MuffleState* state = (const MuffleState*)self;
    const HaylenAudioMixerTable* mixer = (const HaylenAudioMixerTable*)state->mixer.table;
    const HaylenAudioEffectsTable* effects = (const HaylenAudioEffectsTable*)state->effects.table;
    HaylenHandle music = 0;
    HaylenObject lowpass;
    HaylenResult result = muffleFindBus(state, "music", &music, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    result = effects->share(state->effects.self, state->lowpass, &lowpass, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    // The mixer only reads the object of an effect that it removes, so the plugin releases it.
    result = mixer->removeBusEffect(state->mixer.self, music, lowpass, error);
    ((const HaylenAudioEffectTable*)lowpass.table)->release(lowpass.self);
    return result;
}

static HaylenResult muffleMakeLowpass(MuffleState* state, HaylenError* error) {
    const HaylenAudioMixerTable* mixer = (const HaylenAudioMixerTable*)state->mixer.table;
    const HaylenAudioEffectsTable* effects = (const HaylenAudioEffectsTable*)state->effects.table;
    const HaylenString key = muffleText("cutoff");
    const HaylenVariant cutoff = muffleNumber(800.0);
    HaylenAudioEffectsOptions options;
    HaylenHandle music = 0;
    HaylenObject lowpass;
    HaylenResult result = HAYLEN_RESULT_OK;
    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_AUDIO_EFFECTS_OPTIONS_TYPE;
    options.kind = muffleText("lowpass");
    options.values.kind = HAYLEN_VARIANT_MAP;
    options.values.value.map.keys = &key;
    options.values.value.map.values = &cutoff;
    options.values.value.map.count = 1;
    result = effects->create(state->effects.self, state->owner, &options, &state->lowpass, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    result = muffleFindBus(state, "music", &music, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    result = effects->share(state->effects.self, state->lowpass, &lowpass, error);
    return result == HAYLEN_RESULT_OK ? mixer->addBusEffect(state->mixer.self, music, lowpass, error) : result;
}

static HaylenResult muffleStart(void* self, const HaylenKernel* kernel, HaylenError* error) {
    MuffleState* state = (MuffleState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    HaylenCoreLifetimesOptions owner;
    HaylenResult result = HAYLEN_RESULT_OK;
    (void)kernel;

    memset(&owner, 0, sizeof owner);
    owner.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    result = lifetimes->create(state->lifetimes.self, &owner, &state->owner, error);
    return result == HAYLEN_RESULT_OK ? muffleMakeLowpass(state, error) : result;
}

static void muffleStop(void* self) {
    const MuffleState* state = (const MuffleState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    lifetimes->end(state->lifetimes.self, state->owner);
}

static void muffleRelease(void* self) {
    free(self);
}

// The state of each definition holds everything that the definition points to, which `muffleRelease` frees.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_muffle(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static const TestMuffleTable table = {muffleMoveTo, muffleSetCeiling, muffleTakeOff};
    MuffleState* state = (MuffleState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->provisions[0].service = muffleText(TEST_MUFFLE_SERVICE);
    state->provisions[0].object.table = &table;
    state->provisions[0].object.self = state;

    state->requirements[0].service = muffleText(HAYLEN_CORE_LIFETIMES_SERVICE);
    state->requirements[0].resolved = &state->lifetimes;
    state->requirements[1].service = muffleText(HAYLEN_CORE_TYPES_SERVICE);
    state->requirements[1].resolved = &state->types;
    state->requirements[2].service = muffleText(HAYLEN_AUDIO_MIXER_SERVICE);
    state->requirements[2].resolved = &state->mixer;
    state->requirements[3].service = muffleText(HAYLEN_AUDIO_EFFECTS_SERVICE);
    state->requirements[3].resolved = &state->effects;
    state->requirements[4].service = muffleText(HAYLEN_TWEENS_TWEENS_SERVICE);
    state->requirements[4].resolved = &state->tweens;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = muffleText("c-muffle");
    definition->name = muffleText("Muffle of C");
    definition->version = muffleText("1.0.0");
    definition->provisions = state->provisions;
    definition->provisionCount = 1;
    definition->requirements = state->requirements;
    definition->requirementCount = MUFFLE_REQUIREMENTS;
    definition->self = state;
    definition->start = muffleStart;
    definition->stop = muffleStop;
    definition->release = muffleRelease;
    return HAYLEN_RESULT_OK;
}
