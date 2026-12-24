#include "StudioPlugin.h"

#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenText.h"
#include "haylen/contract/c/HaylenUi.h"

// The services that the plugin requires.
enum { STUDIO_REQUIREMENTS = 3 };

// What the plugin keeps for one engine, which its definition points to: the services that it provides and requires and the owner of everything that it adds.
typedef struct StudioState {
    HaylenServiceProvision provisions[1];
    HaylenServiceRequirement requirements[STUDIO_REQUIREMENTS];
    HaylenObject lifetimes;
    HaylenObject icons;
    HaylenObject themes;
    HaylenOwner owner;
} StudioState;

static HaylenString studioText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

static void studioRetire(void* self) {
    const StudioState* state = (const StudioState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    lifetimes->end(state->lifetimes.self, state->owner);
}

static HaylenResult studioAddIcon(const StudioState* state, HaylenError* error) {
    const HaylenTextIconsTable* icons = (const HaylenTextIconsTable*)state->icons.table;
    HaylenTextIconsIcon badge;
    HaylenHandle added = 0;
    memset(&badge, 0, sizeof badge);
    badge.header.type = HAYLEN_TEXT_ICONS_ICON_TYPE;
    badge.path = studioText("studio/badge.png");
    badge.source.width = 16.0F;
    badge.source.height = 8.0F;
    return icons->add(state->icons.self, studioText("studio-badge"), &badge, state->owner, &added, error);
}

static HaylenResult studioAddTheme(const StudioState* state, HaylenError* error) {
    const HaylenUiThemesTable* themes = (const HaylenUiThemesTable*)state->themes.table;
    HaylenHandle added = 0;
    return themes->add(state->themes.self, studioText("{\"name\": \"studio\", \"colors\": {\"accent\": \"#FF102030\"}}"), studioText("light"), state->owner, &added, error);
}

// Adds every entry under an owner of the plugin, which ends when the plugin stops or retires them.
static HaylenResult studioStart(void* self, const HaylenKernel* kernel, HaylenError* error) {
    StudioState* state = (StudioState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    HaylenCoreLifetimesOptions owner;
    HaylenResult result = HAYLEN_RESULT_OK;
    (void)kernel;

    memset(&owner, 0, sizeof owner);
    owner.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    result = lifetimes->create(state->lifetimes.self, &owner, &state->owner, error);
    if (result == HAYLEN_RESULT_OK) {
        result = studioAddIcon(state, error);
    }

    if (result == HAYLEN_RESULT_OK) {
        result = studioAddTheme(state, error);
    }

    return result;
}

static void studioStop(void* self) {
    studioRetire(self);
}

// Ends the owner that a failed start left, and frees the state.
static void studioRelease(void* self) {
    StudioState* state = (StudioState*)self;
    if (state->owner != 0) {
        studioRetire(state);
    }

    free(state);
}

// The state of each definition holds everything that the definition points to, which `studioRelease` frees.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_studio(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static const TestStudioTable table = {studioRetire};
    StudioState* state = (StudioState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->provisions[0].service = studioText(TEST_STUDIO_SERVICE);
    state->provisions[0].object.table = &table;
    state->provisions[0].object.self = state;

    state->requirements[0].service = studioText(HAYLEN_CORE_LIFETIMES_SERVICE);
    state->requirements[0].resolved = &state->lifetimes;
    state->requirements[1].service = studioText(HAYLEN_TEXT_ICONS_SERVICE);
    state->requirements[1].resolved = &state->icons;
    state->requirements[2].service = studioText(HAYLEN_UI_THEMES_SERVICE);
    state->requirements[2].resolved = &state->themes;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = studioText("c-studio");
    definition->name = studioText("Studio of C");
    definition->version = studioText("1.0.0");
    definition->provisions = state->provisions;
    definition->provisionCount = 1;
    definition->requirements = state->requirements;
    definition->requirementCount = STUDIO_REQUIREMENTS;
    definition->self = state;
    definition->start = studioStart;
    definition->stop = studioStop;
    definition->release = studioRelease;
    return HAYLEN_RESULT_OK;
}
