// The command "haylen engine contract" generates this file from `engine/contract/graphics.json`, and the digest of the rest of the file is `a1d869bebe8f9890dfd6dd93c6c1db52ddd8cdd3a56f5288baa7023f72c5817b`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContractVersion.h"

#ifdef __cplusplus
extern "C" {
#endif

// The composition of each frame of an app, which the frame composer of the engine runs: the renderers that draw into the frame, such as the 2D renderer, the 3D renderer and the renderers of plugins, each a source whose entries the composer orders with the entries of every other source by their order, sends to the screen or to the captures that the app opens and renders through the passes it opens.

// What a pass of the frame draws into.
enum HaylenGraphicsFrameSourcePassKind { HAYLEN_GRAPHICS_FRAME_SOURCE_PASS_KIND_IMAGE = 0, HAYLEN_GRAPHICS_FRAME_SOURCE_PASS_KIND_SWAPCHAIN = 1 };

// The frame that begins.
typedef struct HaylenGraphicsFrameSourceFrame {
    HaylenStruct header;
    HaylenVec2 framebuffer;
    HaylenRect area;
    HaylenColor clearColor;
} HaylenGraphicsFrameSourceFrame;

// The id of the type of `HaylenGraphicsFrameSourceFrame`, the hash of `haylen.graphics.FrameSource.Frame`.
static const uint64_t HAYLEN_GRAPHICS_FRAME_SOURCE_FRAME_TYPE = 0x58AAFC5D72FABF32ULL;

// The pass that the composer opened on a destination of the frame, which an entry draws into.
typedef struct HaylenGraphicsFrameSourcePass {
    HaylenStruct header;
    uint32_t kind;
    uint64_t destination;
    bool transparent;
    uint32_t samples;
    HaylenRect bounds;
} HaylenGraphicsFrameSourcePass;

// The id of the type of `HaylenGraphicsFrameSourcePass`, the hash of `haylen.graphics.FrameSource.Pass`.
static const uint64_t HAYLEN_GRAPHICS_FRAME_SOURCE_PASS_TYPE = 0xD0F973CA1997DA34ULL;

// What a source did on the GPU device in the last frame, which the statistics of the app add to the counters of the composer and of the other sources.
typedef struct HaylenGraphicsFrameSourceStats {
    HaylenStruct header;
    uint64_t passes;
    uint64_t drawCalls;
} HaylenGraphicsFrameSourceStats;

// The id of the type of `HaylenGraphicsFrameSourceStats`, the hash of `haylen.graphics.FrameSource.Stats`.
static const uint64_t HAYLEN_GRAPHICS_FRAME_SOURCE_STATS_TYPE = 0x37EF5DDE860DA6B0ULL;

// A renderer of a plugin that draws into the frames that the composer composes, as the 2D and the 3D renderers of the engine do. It adds entries while the app draws, such as the views of a renderer of its own, which the composer orders with the canvases of 2D and the views of 3D by their order, and it renders them when the composer asks, on the frame thread. Every function runs on the frame thread, and a function that fails ends the frame as a draw that fails does.
typedef struct HaylenGraphicsFrameSourceTable {
    // Starts a frame, before the app draws it.
    HaylenResult (*beginFrame)(void* self, const HaylenGraphicsFrameSourceFrame* frame, HaylenError* error);
    // Ends the entry that the source has open, as a capture begins or ends, so what the app draws next opens an entry in the new destination.
    HaylenResult (*closeEntry)(void* self, HaylenError* error);
    // Makes what the passes of the frame need, once the app drew the frame and before its textures upload.
    HaylenResult (*prepare)(void* self, HaylenError* error);
    // Writes the buffers of the frame, once its textures uploaded.
    HaylenResult (*upload)(void* self, HaylenError* error);
    // Returns whether an entry of the screen reads what lies under it in its destination, so the screen draws into an image of its own first.
    bool (*readsScreen)(void* self);
    // Renders the passes of its own that an entry needs before it reaches its destination, in the order the entries began, outside every pass of the composer.
    HaylenResult (*renderOffscreen)(void* self, uint64_t entry, HaylenError* error);
    // Draws an entry into the pass of its destination, which the composer opened.
    HaylenResult (*composite)(void* self, uint64_t entry, const HaylenGraphicsFrameSourcePass* pass, HaylenError* error);
    // Drops what the frame recorded, after the frame was submitted or failed, so the next frame starts clean.
    void (*endFrame)(void* self);
    // Returns what the source did in the last frame.
    void (*getStats)(void* self, HaylenGraphicsFrameSourceStats* result);
} HaylenGraphicsFrameSourceTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenGraphicsFrameSourcesTable`.
static const char HAYLEN_GRAPHICS_FRAME_SOURCES_SERVICE[] = "haylen.graphics.FrameSources";

// The sources that draw into the frames of an app besides the 2D and the 3D renderers of the engine, which take part in the frames that begin while they are added, in the order they were added. A source that leaves while a frame renders draws none of its entries from then on.
typedef struct HaylenGraphicsFrameSourcesTable {
    // Adds a source until its owner ends or it is removed.
    HaylenResult (*add)(void* self, HaylenObject source, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a source, whose entries of the frame that renders draw no more.
    HaylenResult (*remove)(void* self, HaylenHandle source, HaylenError* error);
    // Adds an entry of the source to the frame, after the entries before it, which the composer draws among the entries of its destination by its order, as the layers of the canvases of 2D and the orders of the views of 3D do, and in the order the entries began for one order. It fails with `invalid` once the frame renders.
    HaylenResult (*addEntry)(void* self, HaylenHandle source, uint64_t entry, int32_t order, uint64_t* result, HaylenError* error);
    // Adds an entry of the source that renders only passes of its own, such as a view that draws into a render target, and reaches no destination. It fails with `invalid` once the frame renders.
    HaylenResult (*addOffscreenEntry)(void* self, HaylenHandle source, uint64_t entry, HaylenError* error);
} HaylenGraphicsFrameSourcesTable;

#ifdef __cplusplus
}
#endif
