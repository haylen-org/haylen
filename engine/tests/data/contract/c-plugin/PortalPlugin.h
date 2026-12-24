#pragma once

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The qualified name of the service that the portal of C provides.
static const char TEST_PORTAL_SERVICE[] = "test.Portal";

enum { TEST_PORTAL_SENTENCE = 1024 };

// What the portal knows of its headset: whether the device runs sessions of virtual reality, how its last request ended, the sentence of the last answer that refused, its session while one is open, and the head of the person above the space of the session.
typedef struct TestPortalState {
    uint32_t support;
    uint32_t outcome;
    char sentence[TEST_PORTAL_SENTENCE];
    HaylenHandle session;
    uint32_t views;
    HaylenVec3 head;
} TestPortalState;

// The portal of C, a door that takes the player into a headset: a call that asks whether the device has one, one that opens the session, one that ends it, and what the portal knows, which it reads in every frame.
typedef struct TestPortalTable {
    HaylenResult (*ask)(void* self, HaylenError* error);
    HaylenResult (*enter)(void* self, HaylenError* error);
    HaylenResult (*leave)(void* self, HaylenError* error);
    const TestPortalState* (*getState)(void* self);
} TestPortalTable;

// The entry of the plugin `c-portal`, a plugin of the engine written in C11 that opens a session of XR, follows the head of the person and ends the session through the contract alone.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_portal(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
