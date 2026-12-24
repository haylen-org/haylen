// The command "haylen engine contract" generates this file from `engine/contract/viewport.json`, and the digest of the rest of the file is `b5a793a31a6941ce10e868473ade85c6211752eae3d2676e5641c8c72f1dd83d`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContractVersion.h"

#ifdef __cplusplus
extern "C" {
#endif

// The viewport of the engine, which the built-in plugin `haylen.viewport` provides: how the fixed design space of the app maps onto the framebuffer of its window, by the scaling policy and the design size of the app, the shape and orientation of the window and its safe area.

// How the design space maps onto the framebuffer.
enum HaylenViewportScalingPolicy { HAYLEN_VIEWPORT_SCALING_POLICY_FIT = 0, HAYLEN_VIEWPORT_SCALING_POLICY_FILL = 1, HAYLEN_VIEWPORT_SCALING_POLICY_STRETCH = 2, HAYLEN_VIEWPORT_SCALING_POLICY_EXPAND = 3, HAYLEN_VIEWPORT_SCALING_POLICY_PIXEL_PERFECT = 4, HAYLEN_VIEWPORT_SCALING_POLICY_FIT_WIDTH = 5, HAYLEN_VIEWPORT_SCALING_POLICY_NONE = 6 };

// How the design space maps onto the framebuffer now.
typedef struct HaylenViewportViewportMapping {
    HaylenStruct header;
    HaylenVec2 framebufferSize;
    HaylenVec2 designSize;
    uint32_t scaling;
    HaylenRect pixelRect;
    HaylenRect visibleRect;
    HaylenRect safeRect;
} HaylenViewportViewportMapping;

// The id of the type of `HaylenViewportViewportMapping`, the hash of `haylen.viewport.Viewport.Mapping`.
static const uint64_t HAYLEN_VIEWPORT_VIEWPORT_MAPPING_TYPE = 0x69B1A13C7AA6E1F4ULL;

// The qualified name by which plugins provide and require the service whose table is `HaylenViewportViewportTable`.
static const char HAYLEN_VIEWPORT_VIEWPORT_SERVICE[] = "haylen.viewport.Viewport";

// Maps the design space of the app onto the framebuffer of its window, again at the start of every frame and whenever the scaling, the design size or the safe area changes.
typedef struct HaylenViewportViewportTable {
    // Returns how the design space maps onto the framebuffer.
    void (*getMapping)(void* self, HaylenViewportViewportMapping* result);
    // Maps the design space with another scaling policy, at once. A listener that fails as it hears the safe area change fails the call.
    HaylenResult (*setScaling)(void* self, uint32_t scaling, HaylenError* error);
    // Maps another design size, at once. A listener that fails as it hears the safe area change fails the call.
    HaylenResult (*setDesignSize)(void* self, HaylenVec2 size, HaylenError* error);
    // Converts a point of the framebuffer into design space.
    HaylenVec2 (*toDesign)(void* self, HaylenVec2 point);
    // Converts a point of the design space into the framebuffer.
    HaylenVec2 (*toFramebuffer)(void* self, HaylenVec2 point);
} HaylenViewportViewportTable;

#ifdef __cplusplus
}
#endif
