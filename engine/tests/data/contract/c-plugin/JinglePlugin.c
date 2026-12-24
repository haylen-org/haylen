#include "JinglePlugin.h"

#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenAssets.h"
#include "haylen/contract/c/HaylenAudio.h"
#include "haylen/contract/c/HaylenContractVersion.h"

// The services that the plugin requires.
enum { JINGLES_REQUIREMENTS = 3 };

// What the plugin keeps for one engine, which its definition points to: the services that it provides and requires.
typedef struct JinglesState {
    HaylenServiceProvision provisions[1];
    HaylenServiceRequirement requirements[JINGLES_REQUIREMENTS];
    HaylenObject assets;
    HaylenObject sounds;
    HaylenObject mixer;
} JinglesState;

static HaylenString jinglesText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

// Loads the file as a sound asset and takes its value as the object that the mixer plays, which outlives the asset.
static HaylenResult jinglesLoad(const JinglesState* state, const char* path, bool streamed, HaylenObject* sound, HaylenError* error) {
    const HaylenAssetsAssetsTable* assets = (const HaylenAssetsAssetsTable*)state->assets.table;
    const HaylenAudioSoundsTable* sounds = (const HaylenAudioSoundsTable*)state->sounds.table;
    const HaylenString key = jinglesText("stream");
    HaylenVariant stream;
    HaylenVariant options;
    HaylenHandle asset = 0;
    HaylenInstance value;
    HaylenResult result = HAYLEN_RESULT_OK;
    memset(&stream, 0, sizeof stream);
    stream.kind = HAYLEN_VARIANT_BOOL;
    stream.value.boolean = streamed;
    memset(&options, 0, sizeof options);
    options.kind = HAYLEN_VARIANT_MAP;
    options.value.map.keys = &key;
    options.value.map.values = &stream;
    options.value.map.count = 1;
    result = assets->load(state->assets.self, jinglesText("sound"), jinglesText(path), options, 0, &asset, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    result = assets->getValue(state->assets.self, asset, &value, error);
    if (result == HAYLEN_RESULT_OK) {
        result = sounds->fromInstance(state->sounds.self, value, sound, error);
    }

    assets->release(state->assets.self, asset, NULL);
    return result;
}

static HaylenResult jinglesPlay(void* self, const char* path, bool streamed, HaylenHandle* voice, HaylenError* error) {
    const JinglesState* state = (const JinglesState*)self;
    const HaylenAudioMixerTable* mixer = (const HaylenAudioMixerTable*)state->mixer.table;
    HaylenAudioMixerPlayOptions options;
    HaylenObject sound;
    HaylenResult result = jinglesLoad(state, path, streamed, &sound, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_AUDIO_MIXER_PLAY_OPTIONS_TYPE;
    options.volume = 1.0F;
    options.pitch = 1.0F;
    options.loop = true;
    options.priority = 128;
    result = mixer->findBus(state->mixer.self, jinglesText("sfx"), &options.bus, error);
    if (result == HAYLEN_RESULT_OK) {
        result = mixer->play(state->mixer.self, sound, &options, voice, error);
    }

    // The mixer keeps what the voice plays, so the plugin lets its own reference go.
    ((const HaylenAudioSoundTable*)sound.table)->release(sound.self);
    return result;
}

static HaylenResult jinglesStart(void* self, const HaylenKernel* kernel, HaylenError* error) {
    (void)self;
    (void)kernel;
    (void)error;
    return HAYLEN_RESULT_OK;
}

static void jinglesStop(void* self) {
    (void)self;
}

static void jinglesRelease(void* self) {
    free(self);
}

// The state of each definition holds everything that the definition points to, which `jinglesRelease` frees.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_jingles(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static const TestJinglesTable table = {jinglesPlay};
    JinglesState* state = (JinglesState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->provisions[0].service = jinglesText(TEST_JINGLES_SERVICE);
    state->provisions[0].object.table = &table;
    state->provisions[0].object.self = state;

    state->requirements[0].service = jinglesText(HAYLEN_ASSETS_ASSETS_SERVICE);
    state->requirements[0].resolved = &state->assets;
    state->requirements[1].service = jinglesText(HAYLEN_AUDIO_SOUNDS_SERVICE);
    state->requirements[1].resolved = &state->sounds;
    state->requirements[2].service = jinglesText(HAYLEN_AUDIO_MIXER_SERVICE);
    state->requirements[2].resolved = &state->mixer;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = jinglesText("c-jingles");
    definition->name = jinglesText("Jingles of C");
    definition->version = jinglesText("1.0.0");
    definition->provisions = state->provisions;
    definition->provisionCount = 1;
    definition->requirements = state->requirements;
    definition->requirementCount = JINGLES_REQUIREMENTS;
    definition->self = state;
    definition->start = jinglesStart;
    definition->stop = jinglesStop;
    definition->release = jinglesRelease;
    return HAYLEN_RESULT_OK;
}
