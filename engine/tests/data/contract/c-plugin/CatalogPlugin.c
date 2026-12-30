#include "CatalogPlugin.h"

#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenNodes.h"
#include "haylen/contract/c/HaylenUi.h"

// What the plugin keeps for one engine, which its definition points to: the service that it provides and the two that list.
typedef struct CatalogState {
    HaylenServiceProvision provisions[1];
    HaylenServiceRequirement requirements[2];
    HaylenObject componentTypes;
    HaylenObject componentKinds;
} CatalogState;

// The search of one name, which a listing fills while it runs.
typedef struct CatalogSearch {
    HaylenString name;
    TestCatalogFinding* finding;
} CatalogSearch;

static HaylenString catalogText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

static bool catalogIsSame(HaylenString first, HaylenString second) {
    return first.size == second.size && memcmp(first.data, second.data, first.size) == 0;
}

static void catalogSeeType(void* user, const void* item) {
    const CatalogSearch* search = (const CatalogSearch*)user;
    const HaylenNodesComponentTypesTypeEntry* entry = (const HaylenNodesComponentTypesTypeEntry*)item;
    ++search->finding->entries;
    if (!catalogIsSame(entry->name, search->name)) {
        return;
    }

    ++search->finding->matches;
    search->finding->type = entry->type;
    search->finding->dimensions = (uint32_t)entry->dimensionsCount;
    search->finding->lastDimension = entry->dimensionsCount > 0 ? entry->dimensions[entry->dimensionsCount - 1] : 0;
    search->finding->drawable = catalogIsSame(entry->group, catalogText("drawable2d"));
}

static void catalogSeeKind(void* user, const void* item) {
    const CatalogSearch* search = (const CatalogSearch*)user;
    const HaylenUiComponentKindsKindEntry* entry = (const HaylenUiComponentKindsKindEntry*)item;
    ++search->finding->entries;
    if (!catalogIsSame(entry->name, search->name)) {
        return;
    }

    ++search->finding->matches;
    search->finding->type = entry->type;
    search->finding->builtIn = entry->builtIn;
}

static HaylenResult catalogFindType(void* self, HaylenString name, TestCatalogFinding* finding, HaylenError* error) {
    const CatalogState* state = (const CatalogState*)self;
    CatalogSearch search = {name, finding};
    const HaylenSink sink = {catalogSeeType, &search};
    memset(finding, 0, sizeof *finding);
    return ((const HaylenNodesComponentTypesTable*)state->componentTypes.table)->listTypes(state->componentTypes.self, sink, error);
}

static HaylenResult catalogFindKind(void* self, HaylenString name, TestCatalogFinding* finding, HaylenError* error) {
    const CatalogState* state = (const CatalogState*)self;
    CatalogSearch search = {name, finding};
    const HaylenSink sink = {catalogSeeKind, &search};
    memset(finding, 0, sizeof *finding);
    return ((const HaylenUiComponentKindsTable*)state->componentKinds.table)->listKinds(state->componentKinds.self, sink, error);
}

static void catalogRelease(void* self) {
    free(self);
}

// The state of each definition holds everything that the definition points to, which `catalogRelease` frees.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_catalog(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static const TestCatalogTable table = {catalogFindType, catalogFindKind};
    CatalogState* state = (CatalogState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->provisions[0].service = catalogText(TEST_CATALOG_SERVICE);
    state->provisions[0].object.table = &table;
    state->provisions[0].object.self = state;
    state->requirements[0].service = catalogText(HAYLEN_NODES_COMPONENT_TYPES_SERVICE);
    state->requirements[0].resolved = &state->componentTypes;
    state->requirements[1].service = catalogText(HAYLEN_UI_COMPONENT_KINDS_SERVICE);
    state->requirements[1].resolved = &state->componentKinds;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = catalogText("c-catalog");
    definition->name = catalogText("Catalog of C");
    definition->version = catalogText("1.0.0");
    definition->provisions = state->provisions;
    definition->provisionCount = 1;
    definition->requirements = state->requirements;
    definition->requirementCount = 2;
    definition->self = state;
    definition->release = catalogRelease;
    return HAYLEN_RESULT_OK;
}
