#include "PanelPlugin.h"

#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenUi.h"

// What the plugin keeps for one engine, which its definition points to.
typedef struct PanelState {
    HaylenServiceRequirement requirements[1];
    HaylenObject guis;
    HaylenHandle panel;
} PanelState;

static HaylenString panelText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

static HaylenVariant panelString(const char* text) {
    HaylenVariant value;
    memset(&value, 0, sizeof value);
    value.kind = HAYLEN_VARIANT_STRING;
    value.value.string = panelText(text);
    return value;
}

static HaylenVariant panelList(const HaylenVariant* items, size_t count) {
    HaylenVariant value;
    memset(&value, 0, sizeof value);
    value.kind = HAYLEN_VARIANT_LIST;
    value.value.list.items = items;
    value.value.list.count = count;
    return value;
}

static HaylenVariant panelMap(const HaylenString* keys, const HaylenVariant* values, size_t count) {
    HaylenVariant value;
    memset(&value, 0, sizeof value);
    value.kind = HAYLEN_VARIANT_MAP;
    value.value.map.keys = keys;
    value.value.map.values = values;
    value.value.map.count = count;
    return value;
}

static bool panelIs(HaylenString text, const char* expected) {
    return text.size == strlen(expected) && memcmp(text.data, expected, text.size) == 0;
}

static HaylenResult panelSignIn(const PanelState* state, HaylenError* error) {
    const HaylenUiGuisTable* guis = (const HaylenUiGuisTable*)state->guis.table;
    const HaylenString statusKeys[1] = {panelText("text")};
    const HaylenVariant statusValues[1] = {panelString("Signed in")};
    const HaylenString closeKeys[3] = {panelText("id"), panelText("kind"), panelText("text")};
    const HaylenVariant closeValues[3] = {panelString("close"), panelString("button"), panelString("Close")};
    const HaylenVariant close = panelMap(closeKeys, closeValues, 3);
    const HaylenResult result = guis->set(state->guis.self, state->panel, panelText("status"), panelMap(statusKeys, statusValues, 1), error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    return guis->replaceChildren(state->guis.self, state->panel, panelText("more"), panelList(&close, 1), error);
}

static HaylenResult panelHear(void* user, const HaylenStruct* arguments, HaylenError* error) {
    PanelState* state = (PanelState*)user;
    const HaylenUiGuisTable* guis = (const HaylenUiGuisTable*)state->guis.table;
    const HaylenUiGuisEvent* event = (const HaylenUiGuisEvent*)arguments;
    if (panelIs(event->node, "signIn")) {
        return panelSignIn(state, error);
    }

    return guis->unmount(state->guis.self, event->gui, error);
}

static HaylenResult panelStart(void* self, const HaylenKernel* kernel, HaylenError* error) {
    PanelState* state = (PanelState*)self;
    const HaylenUiGuisTable* guis = (const HaylenUiGuisTable*)state->guis.table;
    const HaylenCallback listener = {panelHear, state, NULL};
    const HaylenString statusKeys[3] = {panelText("id"), panelText("kind"), panelText("text")};
    const HaylenVariant statusValues[3] = {panelString("status"), panelString("label"), panelString("Signed out")};
    const HaylenString signInKeys[3] = {panelText("id"), panelText("kind"), panelText("text")};
    const HaylenVariant signInValues[3] = {panelString("signIn"), panelString("button"), panelString("Sign in")};
    const HaylenString moreKeys[2] = {panelText("id"), panelText("kind")};
    const HaylenVariant moreValues[2] = {panelString("more"), panelString("column")};
    const HaylenVariant children[3] = {panelMap(statusKeys, statusValues, 3), panelMap(signInKeys, signInValues, 3), panelMap(moreKeys, moreValues, 2)};
    const HaylenString rootKeys[2] = {panelText("children"), panelText("kind")};
    const HaylenVariant rootValues[2] = {panelList(children, 3), panelString("column")};
    HaylenUiGuisMount options;
    HaylenHandle heard = 0;
    HaylenResult result = HAYLEN_RESULT_OK;
    (void)kernel;
    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_UI_GUIS_MOUNT_TYPE;
    options.placement = HAYLEN_UI_PLACEMENT_SCREEN;
    result = guis->mount(state->guis.self, panelMap(rootKeys, rootValues, 2), &options, &state->panel, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    return guis->listen(state->guis.self, state->panel, panelText(""), panelText("click"), listener, 0, &heard, error);
}

HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_panel(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    PanelState* state = (PanelState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->requirements[0].service = panelText(HAYLEN_UI_GUIS_SERVICE);
    state->requirements[0].resolved = &state->guis;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = panelText("c-panel");
    definition->name = panelText("Panel of C");
    definition->version = panelText("1.0.0");
    definition->requirements = state->requirements;
    definition->requirementCount = 1;
    definition->self = state;
    definition->start = panelStart;
    definition->release = free;
    return HAYLEN_RESULT_OK;
}
