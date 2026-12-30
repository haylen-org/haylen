#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The qualified name of the service that the catalog of C provides.
static const char TEST_CATALOG_SERVICE[] = "test.Catalog";

// What the catalog found under a name: how many entries hold the name, how many the whole list holds, the id of the registered type of the entry, how many dimensions it takes with the last one of them, whether its group is `drawable2d` and whether it belongs to the engine, which only the kinds of the UI tell.
typedef struct TestCatalogFinding {
    uint32_t matches;
    uint32_t entries;
    uint32_t type;
    uint32_t dimensions;
    uint32_t lastDimension;
    bool drawable;
    bool builtIn;
} TestCatalogFinding;

// The catalog of C, which finds a component type of the nodes and a kind of the UI in the lists of the engine.
typedef struct TestCatalogTable {
    HaylenResult (*findType)(void* self, HaylenString name, TestCatalogFinding* finding, HaylenError* error);
    HaylenResult (*findKind)(void* self, HaylenString name, TestCatalogFinding* finding, HaylenError* error);
} TestCatalogTable;

// The entry of the plugin `c-catalog`, a plugin of the engine written in C11 that lists the component types and the kinds of the UI through the contract alone, as an editor does to offer them.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_catalog(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
