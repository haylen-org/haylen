#pragma once

#include <stddef.h>
#include <stdint.h>

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The qualified name of the service that the ruler of C provides.
static const char TEST_RULER_SERVICE[] = "test.Ruler";

// What the ruler measured last: the places that its ray meets with the distance and the plane of the nearest one, the anchor that it put there, the depth in the middle of the view, the light of the room with its harmonics, and the width of the image of the camera with the width of its texture.
typedef struct TestRulerReading {
    uint32_t hits;
    float distance;
    uint64_t plane;
    uint64_t anchor;
    float depth;
    float lux;
    size_t harmonics;
    uint32_t cameraWidth;
    uint32_t textureWidth;
} TestRulerReading;

// The ruler of C, a tool that measures the room through the session that the app opened: a call that aims it from the middle of the view, one that measures, one that puts it away, and what it measured.
typedef struct TestRulerTable {
    HaylenResult (*aim)(void* self, HaylenError* error);
    HaylenResult (*measure)(void* self, HaylenError* error);
    HaylenResult (*putAway)(void* self, HaylenError* error);
    const TestRulerReading* (*getReading)(void* self);
} TestRulerTable;

// The entry of the plugin `c-ruler`, a plugin of the engine written in C11 that casts a hit test, anchors what it met and reads the light, the depth and the camera of a session of augmented reality through the contract alone.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_ruler(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
