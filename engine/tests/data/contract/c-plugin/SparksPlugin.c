#include "SparksPlugin.h"

#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenAssets.h"
#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenParticles2D.h"
#include "haylen/contract/c/HaylenParticles3D.h"

// The services that the plugin requires.
enum { SPARKS_REQUIREMENTS = 3 };

// The effect of both dimensions as the text of an effect file, whose emitters spawn nothing by themselves.
static const char SPARKS_EFFECT[] = "{\"emitters\": [{\"name\": \"flash\", \"texture\": \"spark.png\", \"rate\": 0, \"lifetime\": 5}, {\"name\": \"smoke\", \"texture\": \"spark.png\", \"rate\": 0, \"lifetime\": 5}]}";

// What the plugin keeps for one engine, which its definition points to: the services that it provides and requires.
typedef struct SparksState {
    HaylenServiceProvision provisions[1];
    HaylenServiceRequirement requirements[SPARKS_REQUIREMENTS];
    HaylenObject assets;
    HaylenObject emitters2d;
    HaylenObject emitters3d;
} SparksState;

static HaylenString sparksText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

// Makes the effect of a dimension from its text, which stays until the plugin releases the asset.
static HaylenResult sparksMakeEffect(const SparksState* state, const char* name, HaylenHandle* asset, HaylenInstance* effect, HaylenError* error) {
    const HaylenAssetsAssetsTable* assets = (const HaylenAssetsAssetsTable*)state->assets.table;
    const HaylenBytes bytes = {SPARKS_EFFECT, sizeof SPARKS_EFFECT - 1};
    HaylenVariant options;
    HaylenResult result = HAYLEN_RESULT_OK;
    memset(&options, 0, sizeof options);
    result = assets->decode(state->assets.self, sparksText(""), sparksText(name), bytes, options, 0, asset, error);
    return result == HAYLEN_RESULT_OK ? assets->getValue(state->assets.self, *asset, effect, error) : result;
}

static HaylenResult sparksStrike2D(void* self, uint64_t tree, uint64_t node, uint32_t* count, HaylenError* error) {
    const SparksState* state = (const SparksState*)self;
    const HaylenAssetsAssetsTable* assets = (const HaylenAssetsAssetsTable*)state->assets.table;
    const HaylenParticles2DEmitters2DTable* emitters = (const HaylenParticles2DEmitters2DTable*)state->emitters2d.table;
    void* played = state->emitters2d.self;
    HaylenParticles2DEmitters2DFacts facts;
    HaylenHandle asset = 0;
    HaylenInstance effect = {0};
    HaylenResult result = sparksMakeEffect(state, "effects/strike.particles2d", &asset, &effect, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    // The component keeps the effect, so the plugin lets its asset go at once.
    result = emitters->setEffect(played, tree, node, effect, error);
    if (assets->release(state->assets.self, asset, NULL) != HAYLEN_RESULT_OK || result != HAYLEN_RESULT_OK) {
        return result;
    }

    result = emitters->burst(played, tree, node, sparksText("flash"), 5, error);
    if (result == HAYLEN_RESULT_OK) {
        result = emitters->burst(played, tree, node, sparksText(""), 2, error);
    }
    if (result == HAYLEN_RESULT_OK) {
        result = emitters->stop(played, tree, node, sparksText(""), error);
    }
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    result = emitters->getFacts(played, tree, node, sparksText(""), &facts, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    *count = facts.count;
    return HAYLEN_RESULT_OK;
}

static HaylenResult sparksStrike3D(void* self, uint64_t tree, uint64_t node, uint32_t* count, HaylenError* error) {
    const SparksState* state = (const SparksState*)self;
    const HaylenAssetsAssetsTable* assets = (const HaylenAssetsAssetsTable*)state->assets.table;
    const HaylenParticles3DEmitters3DTable* emitters = (const HaylenParticles3DEmitters3DTable*)state->emitters3d.table;
    void* played = state->emitters3d.self;
    HaylenParticles3DEmitters3DFacts facts;
    HaylenHandle asset = 0;
    HaylenInstance effect = {0};
    HaylenResult result = sparksMakeEffect(state, "effects/strike.particles3d", &asset, &effect, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    // The component keeps the effect, so the plugin lets its asset go at once.
    result = emitters->setEffect(played, tree, node, effect, error);
    if (assets->release(state->assets.self, asset, NULL) != HAYLEN_RESULT_OK || result != HAYLEN_RESULT_OK) {
        return result;
    }

    result = emitters->burst(played, tree, node, sparksText("flash"), 5, error);
    if (result == HAYLEN_RESULT_OK) {
        result = emitters->burst(played, tree, node, sparksText(""), 2, error);
    }
    if (result == HAYLEN_RESULT_OK) {
        result = emitters->stop(played, tree, node, sparksText(""), error);
    }
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    result = emitters->getFacts(played, tree, node, sparksText(""), &facts, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    *count = facts.count;
    return HAYLEN_RESULT_OK;
}

static void sparksRelease(void* self) {
    free(self);
}

// The state of each definition holds everything that the definition points to, which `sparksRelease` frees.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_sparks(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static const TestSparksTable table = {sparksStrike2D, sparksStrike3D};
    SparksState* state = (SparksState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->provisions[0].service = sparksText(TEST_SPARKS_SERVICE);
    state->provisions[0].object.table = &table;
    state->provisions[0].object.self = state;

    state->requirements[0].service = sparksText(HAYLEN_ASSETS_ASSETS_SERVICE);
    state->requirements[0].resolved = &state->assets;
    state->requirements[1].service = sparksText(HAYLEN_PARTICLES2D_EMITTERS2D_SERVICE);
    state->requirements[1].resolved = &state->emitters2d;
    state->requirements[2].service = sparksText(HAYLEN_PARTICLES3D_EMITTERS3D_SERVICE);
    state->requirements[2].resolved = &state->emitters3d;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = sparksText("c-sparks");
    definition->name = sparksText("Sparks of C");
    definition->version = sparksText("1.0.0");
    definition->provisions = state->provisions;
    definition->provisionCount = 1;
    definition->requirements = state->requirements;
    definition->requirementCount = SPARKS_REQUIREMENTS;
    definition->self = state;
    definition->release = sparksRelease;
    return HAYLEN_RESULT_OK;
}
