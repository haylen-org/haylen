#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The qualified name of the service that the scout of C provides.
static const char TEST_SCOUT_SERVICE[] = "test.Scout";

// What the scout found of a number of the statistics: whether the engine told it, the number and its unit.
typedef struct TestScoutFinding {
    bool found;
    double number;
    uint32_t unit;
} TestScoutFinding;

// The scout of C, which reads the statistics of the engine and answers the number of a name.
typedef struct TestScoutTable {
    HaylenResult (*find)(void* self, HaylenString name, TestScoutFinding* finding, HaylenError* error);
} TestScoutTable;

// The entry of the plugin `c-scout`, a plugin of the engine written in C11 that reads the statistics through the contract alone, as a service that follows the performance of an app does.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_scout(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
