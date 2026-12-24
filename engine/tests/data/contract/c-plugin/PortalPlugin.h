#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The qualified name of the service that the portal of C provides.
static const char TEST_PORTAL_SERVICE[] = "test.Portal";

enum { TEST_PORTAL_SENTENCE = 1024, TEST_PORTAL_NAME = 32 };

// What the portal saw around the person when it looked last: the pinch and the tip of the index finger of the right hand with the count of tracked joints of both hands, the points and the label of the last plane, the last corner of the last mesh with the times that the portal read its triangles, and the name of the last anchor.
typedef struct TestPortalSight {
    bool leftTracked;
    bool rightTracked;
    float pinch;
    uint32_t trackedJoints;
    HaylenVec3 fingertip;
    size_t floorPoints;
    char floorLabel[TEST_PORTAL_NAME];
    uint32_t triangles;
    uint32_t meshReads;
    HaylenVec3 corner;
    char anchor[TEST_PORTAL_NAME];
} TestPortalSight;

// What the portal knows of its headset: whether the device runs sessions of virtual reality, how its last request ended, the sentence of the last answer that refused, its session while one is open, the head of the person above the space of the session, and what it saw around the person.
typedef struct TestPortalState {
    uint32_t support;
    uint32_t outcome;
    char sentence[TEST_PORTAL_SENTENCE];
    HaylenHandle session;
    uint32_t views;
    HaylenVec3 head;
    TestPortalSight sight;
} TestPortalState;

// The portal of C, a door that takes the player into a headset: a call that asks whether the device has one, one that opens the session, one that ends it, one that looks at the hands and the room of the person, one that asks for the face, and what the portal knows.
typedef struct TestPortalTable {
    HaylenResult (*ask)(void* self, HaylenError* error);
    HaylenResult (*enter)(void* self, HaylenError* error);
    HaylenResult (*leave)(void* self, HaylenError* error);
    HaylenResult (*look)(void* self, HaylenError* error);
    HaylenResult (*seeFace)(void* self, HaylenError* error);
    const TestPortalState* (*getState)(void* self);
} TestPortalTable;

// The entry of the plugin `c-portal`, a plugin of the engine written in C11 that opens a session of XR, follows the head of the person and ends the session through the contract alone.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_portal(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
