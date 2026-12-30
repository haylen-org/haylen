#pragma once

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The qualified name of the service that the keys of C provide.
static const char TEST_KEYS_SERVICE[] = "test.Keys";

// The keys of C: `start` holds every request from then on, for as many seconds at most as it is told, until the key that the address holds arrives, and an empty address brings none. The key is the value of the header `Range` that the held request leaves with. The results of the last release and of a header set after it tell what the engine answered.
typedef struct TestKeysTable {
    HaylenResult (*start)(void* self, HaylenString address, double seconds, HaylenError* error);
    HaylenResult (*release)(void* self, HaylenError* error);
    HaylenResult (*change)(void* self, HaylenError* error);
} TestKeysTable;

// The entry of the plugin `c-keys`, a plugin of the engine written in C11 that renews the key of a request before the request leaves through the contract alone, as a sign-in service does.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_keys(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
