// The command "haylen engine contract" generates this file from `engine/contract/graphics.json`, and the digest of the rest of the file is `b36f6f9b8b2342bdb80573e1a8afe5d7b8d6ed5457af2899518c0901a6fee2b6`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenIo.h"
#include "haylen/contract/c/HaylenPlatform.h"

#ifdef __cplusplus
extern "C" {
#endif

// The composition of each frame of an app, which the frame composer of the engine runs: the renderers that draw into the frame, such as the 2D renderer, the 3D renderer and the renderers of plugins, each a source whose entries the composer orders with the entries of every other source by their order, sends to the screen or to the captures that the app opens and renders through the passes it opens, the decoders of the image files that the textures and the images of the engine read, and the decoders of the video files that the videos of the engine play.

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

// What the pixels of a decoded image hold.
enum HaylenGraphicsImageDecoderPixels { HAYLEN_GRAPHICS_IMAGE_DECODER_PIXELS_RGBA8 = 0, HAYLEN_GRAPHICS_IMAGE_DECODER_PIXELS_RGBA_FLOAT = 1 };

// One extension of the files of the format.
typedef struct HaylenGraphicsImageDecoderExtension {
    HaylenStruct header;
    HaylenString text;
} HaylenGraphicsImageDecoderExtension;

// The id of the type of `HaylenGraphicsImageDecoderExtension`, the hash of `haylen.graphics.ImageDecoder.Extension`.
static const uint64_t HAYLEN_GRAPHICS_IMAGE_DECODER_EXTENSION_TYPE = 0x31770C08C92FAA8BULL;

// The size of the image that the header of a file declares.
typedef struct HaylenGraphicsImageDecoderSize {
    HaylenStruct header;
    int32_t width;
    int32_t height;
    uint32_t pixels;
} HaylenGraphicsImageDecoderSize;

// The id of the type of `HaylenGraphicsImageDecoderSize`, the hash of `haylen.graphics.ImageDecoder.Size`.
static const uint64_t HAYLEN_GRAPHICS_IMAGE_DECODER_SIZE_TYPE = 0xA94942AF31A855E3ULL;

// The image of an output that the frame drew.
typedef struct HaylenGraphicsOutputTapImage {
    HaylenStruct header;
    int32_t surface;
    uint64_t image;
    HaylenVec2 size;
} HaylenGraphicsOutputTapImage;

// The id of the type of `HaylenGraphicsOutputTapImage`, the hash of `haylen.graphics.OutputTap.Image`.
static const uint64_t HAYLEN_GRAPHICS_OUTPUT_TAP_IMAGE_TYPE = 0x4BB6F5385DE799A8ULL;

// One extension of the files of the format.
typedef struct HaylenGraphicsVectorFormatExtension {
    HaylenStruct header;
    HaylenString text;
} HaylenGraphicsVectorFormatExtension;

// The id of the type of `HaylenGraphicsVectorFormatExtension`, the hash of `haylen.graphics.VectorFormat.Extension`.
static const uint64_t HAYLEN_GRAPHICS_VECTOR_FORMAT_EXTENSION_TYPE = 0x794193EF63480C38ULL;

// One outline or hole of what a color shows. The outlines of one color form one area.
typedef struct HaylenGraphicsVectorPictureOutline {
    HaylenStruct header;
    HaylenColor color;
    const HaylenVec2* points;
    size_t pointsCount;
} HaylenGraphicsVectorPictureOutline;

// The id of the type of `HaylenGraphicsVectorPictureOutline`, the hash of `haylen.graphics.VectorPicture.Outline`.
static const uint64_t HAYLEN_GRAPHICS_VECTOR_PICTURE_OUTLINE_TYPE = 0x09B391C48C79115AULL;

// One extension of the files of the format.
typedef struct HaylenGraphicsVideoDecoderExtension {
    HaylenStruct header;
    HaylenString text;
} HaylenGraphicsVideoDecoderExtension;

// The id of the type of `HaylenGraphicsVideoDecoderExtension`, the hash of `haylen.graphics.VideoDecoder.Extension`.
static const uint64_t HAYLEN_GRAPHICS_VIDEO_DECODER_EXTENSION_TYPE = 0x64C3FB809275F535ULL;

// A moment of a frame, in the order that every frame reaches them.
enum HaylenGraphicsPresenterFrameMarker { HAYLEN_GRAPHICS_PRESENTER_FRAME_MARKER_SIMULATION_START = 0, HAYLEN_GRAPHICS_PRESENTER_FRAME_MARKER_SIMULATION_END = 1, HAYLEN_GRAPHICS_PRESENTER_FRAME_MARKER_RENDER_SUBMIT_START = 2, HAYLEN_GRAPHICS_PRESENTER_FRAME_MARKER_RENDER_SUBMIT_END = 3, HAYLEN_GRAPHICS_PRESENTER_FRAME_MARKER_PRESENT_START = 4, HAYLEN_GRAPHICS_PRESENTER_FRAME_MARKER_PRESENT_END = 5, HAYLEN_GRAPHICS_PRESENTER_FRAME_MARKER_INPUT_SAMPLE = 6 };

// What the presenter needs of the frames that the composer composes.
typedef struct HaylenGraphicsPresenterNeeds {
    HaylenStruct header;
    bool screenImage;
    uint32_t spareImages;
} HaylenGraphicsPresenterNeeds;

// The id of the type of `HaylenGraphicsPresenterNeeds`, the hash of `haylen.graphics.Presenter.Needs`.
static const uint64_t HAYLEN_GRAPHICS_PRESENTER_NEEDS_TYPE = 0x42A3DB3B2A8DF116ULL;

// The frame that the composer presents.
typedef struct HaylenGraphicsPresenterFrame {
    HaylenStruct header;
    uint64_t number;
    uint64_t screen;
    const uint64_t* spares;
    size_t sparesCount;
    HaylenVec2 size;
    bool shown;
} HaylenGraphicsPresenterFrame;

// The id of the type of `HaylenGraphicsPresenterFrame`, the hash of `haylen.graphics.Presenter.Frame`.
static const uint64_t HAYLEN_GRAPHICS_PRESENTER_FRAME_TYPE = 0xFECF4E4529CF3A7AULL;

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

// Decodes the files of one image format, such as a format that a plugin adds or reads in its own way, which `ImageDecoders` holds. Any thread calls a decoder, so it keeps no state of a file.
typedef struct HaylenGraphicsImageDecoderTable {
    // Writes the extensions of the files of the format into the sink.
    void (*listExtensions)(void* self, HaylenSink extensions);
    // Tells from the first bytes of a file whether it belongs to the format.
    HaylenResult (*recognizes)(void* self, HaylenBytes file, bool* result, HaylenError* error);
    // Reads the size that the header of a file that the decoder recognized declares, without decoding a pixel, failing with `failed` for a header that does not read.
    HaylenResult (*measure)(void* self, HaylenBytes file, HaylenGraphicsImageDecoderSize* result, HaylenError* error);
    // Decodes a file whose size `measure` read into the view, from the top row and the left pixel, failing with `failed` for data that does not decode. The engine calls it only once it checked the size against the largest side that the caller of the decode allows.
    HaylenResult (*decode)(void* self, HaylenBytes file, varn_dataview* target, HaylenError* error);
} HaylenGraphicsImageDecoderTable;

// A plugin that hears the image of every output of the app in every frame, such as an encoder of video that streams what a car display or a second screen shows. Every function runs on the frame thread, and a function that fails ends the frame as a draw that fails does.
typedef struct HaylenGraphicsOutputTapTable {
    // Hears the image of an output once the frame drew it and before it reaches its surface, between the passes of the frame, so the tap records its own commands, such as a copy of the image, through a native scope of `haylen.gpu.NativeInterop`.
    HaylenResult (*tap)(void* self, const HaylenGraphicsOutputTapImage* image, HaylenError* error);
} HaylenGraphicsOutputTapTable;

// Reads the files of one format of vector images, such as a format that a plugin adds or reads in its own way, which `VectorFormats` holds. The threads of the workers call every function, several at once, so a format keeps no state of a file, and each file that it opens gets a picture of its own.
typedef struct HaylenGraphicsVectorFormatTable {
    // Writes the extensions of the files of the format into the sink.
    void (*listExtensions)(void* self, HaylenSink extensions);
    // Tells from the bytes of a file whether it belongs to the format.
    HaylenResult (*recognizes)(void* self, HaylenBytes file, bool* result, HaylenError* error);
    // Reads a file that the format recognized into a picture, failing with `failed` and the sentence that says why for a file that does not read.
    HaylenResult (*open)(void* self, HaylenBytes file, HaylenObject* result, HaylenError* error);
} HaylenGraphicsVectorFormatTable;

// The picture of one file, which never changes once it is open. The threads of the workers call every function, several at once.
typedef struct HaylenGraphicsVectorPictureTable {
    // Returns the size that the picture gives itself in its units. An image without a size of finite numbers above 0 fails to load.
    HaylenVec2 (*getSize)(void* self);
    // Paints the whole picture into the view, from the top row and the left pixel, as colors of sRGB with straight alpha, four bytes for each pixel. The view starts transparent, and the engine calls it only once it checked the raster against the largest side of an image and spreads the colors of the edges into the transparent pixels around them itself.
    HaylenResult (*rasterize)(void* self, float scale, int32_t width, int32_t height, varn_dataview* target, HaylenError* error);
    // Writes the outlines of what each color of the picture shows into the sink, such as for a mesh of 3D that raises a logo, each cut where a later color lies over it, so no two areas overlap. A picture that holds no outlines writes nothing.
    HaylenResult (*listAreas)(void* self, float tolerance, HaylenSink outlines, HaylenError* error);
    // Closes the picture once the last image that shows it is gone.
    void (*release)(void* self);
} HaylenGraphicsVectorPictureTable;

// Decodes the video files of one format, such as a format that a plugin adds or decodes in its own way, which `VideoDecoders` holds. Any thread calls a decoder, so it keeps no state of a file, and each file that it opens gets a reader of its own.
typedef struct HaylenGraphicsVideoDecoderTable {
    // Writes the extensions of the files of the format into the sink.
    void (*listExtensions)(void* self, HaylenSink extensions);
    // Tells from the first bytes of a file whether it belongs to the format, reading only what that needs.
    HaylenResult (*recognizes)(void* self, HaylenObject file, bool* result, HaylenError* error);
    // Opens a file that the decoder recognized and reads its header, on a worker of the I/O pool, failing with `failed` when its data does not decode.
    HaylenResult (*open)(void* self, HaylenObject file, HaylenString path, HaylenObject* result, HaylenError* error);
} HaylenGraphicsVideoDecoderTable;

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

// The qualified name by which plugins provide and require the service whose table is `HaylenGraphicsImageDecodersTable`.
static const char HAYLEN_GRAPHICS_IMAGE_DECODERS_SERVICE[] = "haylen.graphics.ImageDecoders";

// The decoders of image files, which every image that the engine reads goes through, starting with the decoders of the engine, of PNG, JPEG, WebP, TGA, BMP and GIF files and of Radiance `.hdr` files. A file whose first bytes a decoder of a plugin recognizes decodes through it before the decoders of the engine, the decoder added last first, and every decode refuses a side longer than the largest side of its caller before a pixel is decoded.
typedef struct HaylenGraphicsImageDecodersTable {
    // Adds a decoder until its owner ends or it is removed.
    HaylenResult (*add)(void* self, HaylenObject decoder, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a decoder.
    HaylenResult (*remove)(void* self, HaylenHandle decoder, HaylenError* error);
    // Reads the size that the header of a file declares through the decoder that recognizes it, failing with `unsupported` when none does.
    HaylenResult (*measure)(void* self, HaylenBytes file, HaylenGraphicsImageDecoderSize* result, HaylenError* error);
    // Decodes a file through the decoder that recognizes it into the view, from the top row and the left pixel, failing with `unsupported` when no decoder recognizes it and with `invalid` for a view of another size than the pixels of the size that `measure` reads.
    HaylenResult (*decode)(void* self, HaylenBytes file, varn_dataview* target, HaylenError* error);
} HaylenGraphicsImageDecodersTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenGraphicsOutputTapsTable`.
static const char HAYLEN_GRAPHICS_OUTPUT_TAPS_SERVICE[] = "haylen.graphics.OutputTaps";

// The taps of plugins, which hear the image of every output of the app in every frame, until they are removed or their owners end.
typedef struct HaylenGraphicsOutputTapsTable {
    // Adds a tap until its owner ends or it is removed.
    HaylenResult (*add)(void* self, HaylenObject tap, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a tap.
    HaylenResult (*remove)(void* self, HaylenHandle tap, HaylenError* error);
} HaylenGraphicsOutputTapsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenGraphicsPresenterTable`.
static const char HAYLEN_GRAPHICS_PRESENTER_SERVICE[] = "haylen.graphics.Presenter";

// What brings each frame of an app onto the swapchains of its surfaces, which every engine provides and which the frame composer calls for every frame that draws: it hears the markers of the frame, waits before the platform reads the input of the next frame, takes the image of the screen where it asks for it and submits and presents the frame. A plugin wraps it to stand between the frames of the app and the display, such as the frame generation of a GPU vendor, which presents frames of its own between the frames of the app, or its latency reduction, which hears the markers and waits before the input of the next frame for as long as keeps the GPU from queuing frames.
typedef struct HaylenGraphicsPresenterTable {
    // Returns what the presenter needs of the frames, which the composer reads as every frame begins.
    void (*getNeeds)(void* self, HaylenGraphicsPresenterNeeds* result);
    // Hears a moment of a frame. The presenter of the engine keeps nothing of them, and a presenter that wraps it hands them to its middleware.
    void (*mark)(void* self, uint32_t marker, uint64_t frame);
    // Waits, once a frame ended and before the platform reads the input of the next frame, until the displays can take another frame, so the input of the next frame reaches the screen as soon as the displays allow. The presenter of the engine waits for the swapchains of the GPU device, and a latency reduction that wraps it waits for as long as its middleware asks instead.
    HaylenResult (*beforeInputSample)(void* self, uint64_t frame, HaylenError* error);
    // Submits the passes of the frame and presents the swapchain of every surface that the frame drew into, after the image of the screen reached the swapchain of the window where the needs ask for that image. The presenter of the engine draws that image into the swapchain itself.
    HaylenResult (*present)(void* self, const HaylenGraphicsPresenterFrame* frame, HaylenError* error);
    // Presents an image as a frame of its own, between the passes of the frame of the app that `present` presents, such as a frame that a plugin generated between two frames of the app: it draws the image into the swapchain of the surface and submits and presents it before the frame of the app goes on.
    HaylenResult (*presentImage)(void* self, uint64_t image, int32_t surface, HaylenError* error);
} HaylenGraphicsPresenterTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenGraphicsVectorFormatsTable`.
static const char HAYLEN_GRAPHICS_VECTOR_FORMATS_SERVICE[] = "haylen.graphics.VectorFormats";

// The formats of vector images, which every vector image that the engine reads goes through, starting with the reader of SVG documents of the engine. A file that a format of a plugin recognizes opens through it before the formats added earlier, the format added last first, so a plugin also takes the place of the reader of SVG.
typedef struct HaylenGraphicsVectorFormatsTable {
    // Adds a format until its owner ends or it is removed.
    HaylenResult (*add)(void* self, HaylenObject format, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a format, while the pictures that it opened stay with the images that hold them.
    HaylenResult (*remove)(void* self, HaylenHandle format, HaylenError* error);
} HaylenGraphicsVectorFormatsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenGraphicsVideoDecodersTable`.
static const char HAYLEN_GRAPHICS_VIDEO_DECODERS_SERVICE[] = "haylen.graphics.VideoDecoders";

// The decoders of video files, which every video of the engine opens its file through. A file whose first bytes a decoder of a plugin recognizes opens through it, the decoder added last first, and every other file opens through the decoders of the platform of `haylen.platform.SystemVideoDecoders`.
typedef struct HaylenGraphicsVideoDecodersTable {
    // Adds a decoder until its owner ends or it is removed.
    HaylenResult (*add)(void* self, HaylenObject decoder, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a decoder.
    HaylenResult (*remove)(void* self, HaylenHandle decoder, HaylenError* error);
    // Opens a reader of a video file through the decoder that recognizes it, or through the decoders of the platform, on a worker of the I/O pool. A file that no decoder opens fails with `unsupported`, while a decoder that fails keeps its own result.
    HaylenResult (*open)(void* self, HaylenObject file, HaylenString path, HaylenObject* result, HaylenError* error);
} HaylenGraphicsVideoDecodersTable;

#ifdef __cplusplus
}
#endif
