#include "StudioPlugin.h"

#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenAssets.h"
#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenGraphics.h"
#include "haylen/contract/c/HaylenText.h"
#include "haylen/contract/c/HaylenUi.h"
#include "varn/varn.h"

// The services that the plugin requires.
enum { STUDIO_REQUIREMENTS = 8 };

// What the plugin keeps for one engine, which its definition points to: the services that it provides and requires and the owner of everything that it adds.
typedef struct StudioState {
    HaylenServiceProvision provisions[1];
    HaylenServiceRequirement requirements[STUDIO_REQUIREMENTS];
    HaylenObject lifetimes;
    HaylenObject effects;
    HaylenObject icons;
    HaylenObject themes;
    HaylenObject editors;
    HaylenObject previews;
    HaylenObject formats;
    HaylenObject assetTypes;
    HaylenOwner owner;

    // The fields of the cell that the property editor showed last, which stay valid until its next call.
    HaylenString shownKey;
    HaylenVariant shownValue;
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

// Lifts every glyph by the `height` of the tag, colors them red and hides all but the first.
static HaylenResult liftApply(void* self, const HaylenTextEffectRun* run, HaylenObject parameters, HaylenError* error) {
    const HaylenTextEffectParametersTable* attributes = (const HaylenTextEffectParametersTable*)parameters.table;
    float height = 0.0F;
    HaylenResult result = attributes->getNumber(parameters.self, studioText("height"), 4.0F, &height, error);
    (void)self;
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    for (size_t index = 0; index < run->glyphsCount; ++index) {
        HaylenTextEffectGlyph* glyph = &run->glyphs[index];
        glyph->offset.y -= height;
        glyph->visible = glyph->index == 0;
        glyph->color.g = 0.0F;
        glyph->color.b = 0.0F;
    }

    return HAYLEN_RESULT_OK;
}

static HaylenResult studioAddEffect(StudioState* state, HaylenError* error) {
    static const HaylenTextEffectTable liftTable = {liftApply};
    const HaylenTextEffectsTable* effects = (const HaylenTextEffectsTable*)state->effects.table;
    HaylenObject lift;
    HaylenHandle added = 0;
    lift.table = &liftTable;
    lift.self = state;
    return effects->add(state->effects.self, studioText("lift"), lift, state->owner, &added, error);
}

static HaylenResult studioAddTheme(const StudioState* state, HaylenError* error) {
    const HaylenUiThemesTable* themes = (const HaylenUiThemesTable*)state->themes.table;
    HaylenHandle added = 0;
    return themes->add(state->themes.self, studioText("{\"name\": \"studio\", \"colors\": {\"accent\": \"#FF102030\"}}"), studioText("light"), state->owner, &added, error);
}

static HaylenVariant studioNumber(double number) {
    HaylenVariant value;
    memset(&value, 0, sizeof value);
    value.kind = HAYLEN_VARIANT_NUMBER;
    value.value.number = number;
    return value;
}

static HaylenVariant studioString(const char* text) {
    HaylenVariant value;
    memset(&value, 0, sizeof value);
    value.kind = HAYLEN_VARIANT_STRING;
    value.value.string = studioText(text);
    return value;
}

static HaylenVariant studioMap(const HaylenString* keys, const HaylenVariant* values, size_t count) {
    HaylenVariant value;
    memset(&value, 0, sizeof value);
    value.kind = HAYLEN_VARIANT_MAP;
    value.value.map.keys = keys;
    value.value.map.values = values;
    value.value.map.count = count;
    return value;
}

static HaylenResult gainAccepts(void* self, const HaylenUiPropertyEditorField* field, HaylenVariant value, bool* result, HaylenError* error) {
    (void)self;
    (void)field;
    (void)error;
    *result = value.kind == HAYLEN_VARIANT_NUMBER;
    return HAYLEN_RESULT_OK;
}

static HaylenResult gainShow(void* self, const HaylenUiPropertyEditorField* field, HaylenVariant value, HaylenVariant* result, HaylenError* error) {
    StudioState* state = (StudioState*)self;
    (void)field;
    (void)error;
    state->shownKey = studioText("percent");
    state->shownValue = studioNumber(value.value.number * 100.0);
    *result = studioMap(&state->shownKey, &state->shownValue, 1);
    return HAYLEN_RESULT_OK;
}

static HaylenResult gainRead(void* self, const HaylenUiPropertyEditorField* field, HaylenVariant current, HaylenString changed, HaylenVariant value, HaylenVariant* result, HaylenError* error) {
    (void)self;
    (void)field;
    (void)current;
    (void)changed;
    if (value.kind != HAYLEN_VARIANT_NUMBER) {
        error->write(error->user, studioText("The gain takes a percentage."), studioText(""));
        return HAYLEN_RESULT_INVALID;
    }

    *result = studioNumber(value.value.number / 100.0);
    return HAYLEN_RESULT_OK;
}

// The keys of a map cross in ascending order.
static HaylenResult studioAddEditor(StudioState* state, HaylenError* error) {
    static const HaylenUiPropertyEditorTable gainTable = {gainAccepts, gainShow, gainRead};
    const HaylenUiPropertyEditorsTable* editors = (const HaylenUiPropertyEditorsTable*)state->editors.table;
    const HaylenString bindKey = studioText("value");
    const HaylenVariant bindValue = studioString("percent");
    const HaylenString cellKeys[3] = {studioText("bind"), studioText("kind"), studioText("max")};
    const HaylenVariant cellValues[3] = {studioMap(&bindKey, &bindValue, 1), studioString("slider"), studioNumber(100.0)};
    HaylenUiPropertyEditorsMatch match;
    HaylenObject gain;
    HaylenHandle added = 0;
    memset(&match, 0, sizeof match);
    match.header.type = HAYLEN_UI_PROPERTY_EDITORS_MATCH_TYPE;
    match.type = studioText("");
    match.property = studioText("gain");
    gain.table = &gainTable;
    gain.self = state;
    return editors->add(state->editors.self, &match, studioMap(cellKeys, cellValues, 3), gain, state->owner, &added, error);
}

static HaylenResult studioAddPreview(const StudioState* state, HaylenError* error) {
    const HaylenUiFilePreviewsTable* previews = (const HaylenUiFilePreviewsTable*)state->previews.table;
    HaylenUiFilePreviewsView view;
    HaylenHandle added = 0;
    memset(&view, 0, sizeof view);
    view.header.type = HAYLEN_UI_FILE_PREVIEWS_VIEW_TYPE;
    view.kind = studioText("label");
    view.property = studioText("text");
    return previews->add(state->previews.self, studioText("video"), &view, state->owner, &added, error);
}

static void badgeListExtensions(void* self, HaylenSink extensions) {
    HaylenGraphicsVectorFormatExtension badge;
    (void)self;
    memset(&badge, 0, sizeof badge);
    badge.header.type = HAYLEN_GRAPHICS_VECTOR_FORMAT_EXTENSION_TYPE;
    badge.text = studioText(".badge");
    extensions.write(extensions.user, &badge);
}

static HaylenResult badgeRecognizes(void* self, HaylenBytes file, bool* result, HaylenError* error) {
    (void)self;
    (void)error;
    *result = file.size >= 5 && (memcmp(file.data, "BADGE", 5) == 0 || memcmp(file.data, "<svg ", 5) == 0);
    return HAYLEN_RESULT_OK;
}

static HaylenVec2 badgeGetSize(void* self) {
    const HaylenVec2 size = {20.0F, 10.0F};
    (void)self;
    return size;
}

static HaylenResult badgeRasterize(void* self, float scale, int32_t width, int32_t height, varn_dataview* target, HaylenError* error) {
    unsigned char* pixels = (unsigned char*)varn_dataview_data(target);
    const size_t count = (size_t)width * (size_t)height;
    size_t index = 0;
    (void)self;
    (void)scale;
    (void)error;
    for (index = 0; index < count; ++index) {
        pixels[index * 4] = 255;
        pixels[index * 4 + 3] = 255;
    }

    return HAYLEN_RESULT_OK;
}

static HaylenResult badgeListAreas(void* self, float tolerance, HaylenSink outlines, HaylenError* error) {
    static const HaylenVec2 corners[4] = {{0.0F, 0.0F}, {20.0F, 0.0F}, {20.0F, 10.0F}, {0.0F, 10.0F}};
    HaylenGraphicsVectorPictureOutline outline;
    (void)self;
    (void)tolerance;
    (void)error;
    memset(&outline, 0, sizeof outline);
    outline.header.type = HAYLEN_GRAPHICS_VECTOR_PICTURE_OUTLINE_TYPE;
    outline.color.r = 1.0F;
    outline.color.a = 1.0F;
    outline.points = corners;
    outline.pointsCount = 4;
    outlines.write(outlines.user, &outline);
    return HAYLEN_RESULT_OK;
}

// Every badge shows the same picture, which holds nothing to free.
static void badgeRelease(void* self) {
    (void)self;
}

// The file "BADGELESS" holds no picture, and the format breaks the contract for it: it succeeds without the object that it has to return.
static HaylenResult badgeOpen(void* self, HaylenBytes file, HaylenObject* result, HaylenError* error) {
    static const HaylenGraphicsVectorPictureTable pictureTable = {badgeGetSize, badgeRasterize, badgeListAreas, badgeRelease};
    (void)self;
    (void)error;
    if (file.size == 9 && memcmp(file.data, "BADGELESS", 9) == 0) {
        return HAYLEN_RESULT_OK;
    }

    result->table = &pictureTable;
    result->self = NULL;
    return HAYLEN_RESULT_OK;
}

static HaylenResult studioAddFormat(StudioState* state, HaylenError* error) {
    static const HaylenGraphicsVectorFormatTable badgeTable = {badgeListExtensions, badgeRecognizes, badgeOpen};
    const HaylenGraphicsVectorFormatsTable* formats = (const HaylenGraphicsVectorFormatsTable*)state->formats.table;
    const HaylenAssetsTypesTable* types = (const HaylenAssetsTypesTable*)state->assetTypes.table;
    const HaylenString extension = studioText(".badge");
    HaylenObject badge;
    HaylenHandle added = 0;
    HaylenResult result = HAYLEN_RESULT_OK;
    badge.table = &badgeTable;
    badge.self = state;
    result = formats->add(state->formats.self, badge, state->owner, &added, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    return types->addExtensions(state->assetTypes.self, studioText("vectorImage"), &extension, 1, state->owner, &added, error);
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

    if (result == HAYLEN_RESULT_OK) {
        result = studioAddEditor(state, error);
    }

    if (result == HAYLEN_RESULT_OK) {
        result = studioAddPreview(state, error);
    }

    if (result == HAYLEN_RESULT_OK) {
        result = studioAddFormat(state, error);
    }

    if (result == HAYLEN_RESULT_OK) {
        result = studioAddEffect(state, error);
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
    state->requirements[3].service = studioText(HAYLEN_UI_PROPERTY_EDITORS_SERVICE);
    state->requirements[3].resolved = &state->editors;
    state->requirements[4].service = studioText(HAYLEN_UI_FILE_PREVIEWS_SERVICE);
    state->requirements[4].resolved = &state->previews;
    state->requirements[5].service = studioText(HAYLEN_GRAPHICS_VECTOR_FORMATS_SERVICE);
    state->requirements[5].resolved = &state->formats;
    state->requirements[6].service = studioText(HAYLEN_ASSETS_TYPES_SERVICE);
    state->requirements[6].resolved = &state->assetTypes;
    state->requirements[7].service = studioText(HAYLEN_TEXT_EFFECTS_SERVICE);
    state->requirements[7].resolved = &state->effects;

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
