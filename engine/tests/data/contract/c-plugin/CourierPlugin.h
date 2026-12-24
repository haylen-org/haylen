#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The qualified name of the service that the courier of C provides.
static const char TEST_COURIER_SERVICE[] = "test.Courier";

// The courier of C: a letter that it carries to a server of this machine over TCP, what the server answered, which stays valid until the next letter, and whether the engine let go of the callback of the connection, which the courier releases as soon as the whole letter came back.
typedef struct TestCourierTable {
    HaylenResult (*carry)(void* self, uint32_t port, HaylenError* error);
    HaylenString (*getAnswer)(void* self);
    bool (*isDone)(void* self);
} TestCourierTable;

// The entry of the plugin `c-courier`, a plugin of the engine written in C11 that opens a TCP connection through the contract alone.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_courier(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
