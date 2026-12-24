// The command "haylen engine contract" generates this file from `engine/contract/graphics.json`, and the digest of the rest of the file is `5504674e99e95df0d22515329649d9b8cbb455f7e81f08fc3f9338d8c1261a68`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenGpu.h"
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

// How the pixels of a texture change.
enum HaylenGraphicsTexturesUsage { HAYLEN_GRAPHICS_TEXTURES_USAGE_FIXED = 0, HAYLEN_GRAPHICS_TEXTURES_USAGE_DYNAMIC = 1, HAYLEN_GRAPHICS_TEXTURES_USAGE_STORAGE = 2 };

// How a lookup reads a texture between its pixels.
enum HaylenGraphicsTexturesFilter { HAYLEN_GRAPHICS_TEXTURES_FILTER_AUTOMATIC = 0, HAYLEN_GRAPHICS_TEXTURES_FILTER_NEAREST = 1, HAYLEN_GRAPHICS_TEXTURES_FILTER_LINEAR = 2 };

// What a lookup reads outside a texture along an axis.
enum HaylenGraphicsTexturesWrap { HAYLEN_GRAPHICS_TEXTURES_WRAP_CLAMP = 0, HAYLEN_GRAPHICS_TEXTURES_WRAP_REPEAT = 1, HAYLEN_GRAPHICS_TEXTURES_WRAP_MIRROR = 2, HAYLEN_GRAPHICS_TEXTURES_WRAP_BORDER = 3 };

// What the values of a texture are.
enum HaylenGraphicsTexturesColorSpace { HAYLEN_GRAPHICS_TEXTURES_COLOR_SPACE_AUTOMATIC = 0, HAYLEN_GRAPHICS_TEXTURES_COLOR_SPACE_SRGB = 1, HAYLEN_GRAPHICS_TEXTURES_COLOR_SPACE_DISPLAY_P3 = 2, HAYLEN_GRAPHICS_TEXTURES_COLOR_SPACE_LINEAR = 3 };

// Whether a texture keeps smaller copies of itself, which a draw smaller than the texture samples.
enum HaylenGraphicsTexturesMipmaps { HAYLEN_GRAPHICS_TEXTURES_MIPMAPS_AUTOMATIC = 0, HAYLEN_GRAPHICS_TEXTURES_MIPMAPS_NONE = 1, HAYLEN_GRAPHICS_TEXTURES_MIPMAPS_KEEP = 2 };

// How the colors of a KTX2 file in a format of sRGB reach the shaders.
enum HaylenGraphicsTexturesImageSampling { HAYLEN_GRAPHICS_TEXTURES_IMAGE_SAMPLING_ENCODED = 0, HAYLEN_GRAPHICS_TEXTURES_IMAGE_SAMPLING_DECODED = 1 };

// How a decode ended.
enum HaylenGraphicsTexturesOutcome { HAYLEN_GRAPHICS_TEXTURES_OUTCOME_COMPLETED = 0, HAYLEN_GRAPHICS_TEXTURES_OUTCOME_FAILED = 1 };

// How the pixels of an imported frame reached the GPU.
enum HaylenGraphicsTexturesImportState { HAYLEN_GRAPHICS_TEXTURES_IMPORT_STATE_SHARED = 0, HAYLEN_GRAPHICS_TEXTURES_IMPORT_STATE_COPIED = 1 };

// How a texture samples and what the engine keeps of it. A struct of zeros is the default of the engine: hard pixels, clamped at the edges.
typedef struct HaylenGraphicsTexturesSettings {
    HaylenStruct header;
    uint32_t filter;
    uint32_t minFilter;
    uint32_t mipFilter;
    uint32_t wrapU;
    uint32_t wrapV;
    uint32_t wrapW;
    uint32_t borderColor;
    uint32_t mipmaps;
    uint32_t anisotropy;
    float lodBias;
    float minLod;
    float maxLod;
    uint32_t colorSpace;
    bool discardContent;
    bool quietLoss;
} HaylenGraphicsTexturesSettings;

// The id of the type of `HaylenGraphicsTexturesSettings`, the hash of `haylen.graphics.Textures.Settings`.
static const uint64_t HAYLEN_GRAPHICS_TEXTURES_SETTINGS_TYPE = 0xDEA39D6C5ADF3672ULL;

// What a texture is made of. Levels fill it with pixels, and without levels every pixel takes the color `fill`.
typedef struct HaylenGraphicsTexturesOptions {
    HaylenStruct header;
    uint32_t type;
    uint32_t width;
    uint32_t height;
    uint32_t layers;
    uint32_t depth;
    uint32_t format;
    const HaylenBytes* levels;
    size_t levelsCount;
    HaylenColor fill;
    uint32_t usage;
    HaylenGraphicsTexturesSettings settings;
    HaylenString label;
} HaylenGraphicsTexturesOptions;

// The id of the type of `HaylenGraphicsTexturesOptions`, the hash of `haylen.graphics.Textures.Options`.
static const uint64_t HAYLEN_GRAPHICS_TEXTURES_OPTIONS_TYPE = 0x5FA56D813DA772BBULL;

// How `decode` makes a texture of an image file.
typedef struct HaylenGraphicsTexturesDecodeOptions {
    HaylenStruct header;
    HaylenGraphicsTexturesSettings settings;
    uint32_t sampling;
    uint32_t usage;
    HaylenHandle into;
    HaylenString label;
} HaylenGraphicsTexturesDecodeOptions;

// The id of the type of `HaylenGraphicsTexturesDecodeOptions`, the hash of `haylen.graphics.Textures.DecodeOptions`.
static const uint64_t HAYLEN_GRAPHICS_TEXTURES_DECODE_OPTIONS_TYPE = 0xEB15C278DFCD46B1ULL;

// How a decode ended.
typedef struct HaylenGraphicsTexturesDecoded {
    HaylenStruct header;
    uint32_t outcome;
    HaylenHandle texture;
    HaylenString message;
} HaylenGraphicsTexturesDecoded;

// The id of the type of `HaylenGraphicsTexturesDecoded`, the hash of `haylen.graphics.Textures.Decoded`.
static const uint64_t HAYLEN_GRAPHICS_TEXTURES_DECODED_TYPE = 0xB74B77BF28F8FCB7ULL;

// The range of a texture that a view shows.
typedef struct HaylenGraphicsTexturesViewOptions {
    HaylenStruct header;
    uint32_t type;
    uint32_t mipLevel;
    uint32_t mipLevels;
    uint32_t layer;
    uint32_t layers;
} HaylenGraphicsTexturesViewOptions;

// The id of the type of `HaylenGraphicsTexturesViewOptions`, the hash of `haylen.graphics.Textures.ViewOptions`.
static const uint64_t HAYLEN_GRAPHICS_TEXTURES_VIEW_OPTIONS_TYPE = 0x9237FC1595FB2104ULL;

// New pixels for a region of one layer of a dynamic texture.
typedef struct HaylenGraphicsTexturesUpdate {
    HaylenStruct header;
    uint32_t layer;
    uint32_t x;
    uint32_t y;
    uint32_t width;
    uint32_t height;
    uint32_t rowBytes;
    HaylenBytes pixels;
} HaylenGraphicsTexturesUpdate;

// The id of the type of `HaylenGraphicsTexturesUpdate`, the hash of `haylen.graphics.Textures.Update`.
static const uint64_t HAYLEN_GRAPHICS_TEXTURES_UPDATE_TYPE = 0x68B22C673C9D86CEULL;

// An image of pixels in `rgba8`.
typedef struct HaylenGraphicsTexturesImage {
    HaylenStruct header;
    uint32_t width;
    uint32_t height;
    HaylenBytes pixels;
} HaylenGraphicsTexturesImage;

// The id of the type of `HaylenGraphicsTexturesImage`, the hash of `haylen.graphics.Textures.Image`.
static const uint64_t HAYLEN_GRAPHICS_TEXTURES_IMAGE_TYPE = 0xDFAC495D65132804ULL;

// The buffer of a frame that the engine let go of, which `importImage` reports.
typedef struct HaylenGraphicsTexturesReleased {
    HaylenStruct header;
    uint64_t handle;
} HaylenGraphicsTexturesReleased;

// The id of the type of `HaylenGraphicsTexturesReleased`, the hash of `haylen.graphics.Textures.Released`.
static const uint64_t HAYLEN_GRAPHICS_TEXTURES_RELEASED_TYPE = 0xDD9D617C42D13C10ULL;

// What a texture is now.
typedef struct HaylenGraphicsTexturesDescription {
    HaylenStruct header;
    uint32_t type;
    uint32_t width;
    uint32_t height;
    uint32_t layers;
    uint32_t depth;
    uint32_t mipLevels;
    uint32_t format;
    uint32_t colorSpace;
    uint32_t usage;
    bool view;
    bool emptied;
    HaylenString label;
} HaylenGraphicsTexturesDescription;

// The id of the type of `HaylenGraphicsTexturesDescription`, the hash of `haylen.graphics.Textures.Description`.
static const uint64_t HAYLEN_GRAPHICS_TEXTURES_DESCRIPTION_TYPE = 0xE29F59678A30B573ULL;

// The values that a read returns.
enum HaylenGraphicsReadbacksValues { HAYLEN_GRAPHICS_READBACKS_VALUES_BYTES = 0, HAYLEN_GRAPHICS_READBACKS_VALUES_LIGHT = 1 };

// How a read ended.
enum HaylenGraphicsReadbacksOutcome { HAYLEN_GRAPHICS_READBACKS_OUTCOME_COMPLETED = 0, HAYLEN_GRAPHICS_READBACKS_OUTCOME_FAILED = 1 };

// The part of a texture that a read copies.
typedef struct HaylenGraphicsReadbacksLayer {
    HaylenStruct header;
    uint32_t mipLevel;
    uint32_t layer;
    uint32_t values;
} HaylenGraphicsReadbacksLayer;

// The id of the type of `HaylenGraphicsReadbacksLayer`, the hash of `haylen.graphics.Readbacks.Layer`.
static const uint64_t HAYLEN_GRAPHICS_READBACKS_LAYER_TYPE = 0xD3695227A6D57E0EULL;

// How a read ended, with the pixels that it brought.
typedef struct HaylenGraphicsReadbacksPixels {
    HaylenStruct header;
    uint32_t outcome;
    uint32_t width;
    uint32_t height;
    uint32_t values;
    HaylenBytes pixels;
    HaylenString message;
} HaylenGraphicsReadbacksPixels;

// The id of the type of `HaylenGraphicsReadbacksPixels`, the hash of `haylen.graphics.Readbacks.Pixels`.
static const uint64_t HAYLEN_GRAPHICS_READBACKS_PIXELS_TYPE = 0xDB090139BDFCEC44ULL;

// The images of a render target.
typedef struct HaylenGraphicsRenderTargetsOptions {
    HaylenStruct header;
    uint32_t width;
    uint32_t height;
    const uint32_t* colors;
    size_t colorsCount;
    bool depth;
    uint32_t depthFormat;
    bool depthTexture;
    uint32_t depthResolve;
    uint32_t samples;
    bool memoryless;
    bool quietLoss;
    HaylenGraphicsTexturesSettings settings;
} HaylenGraphicsRenderTargetsOptions;

// The id of the type of `HaylenGraphicsRenderTargetsOptions`, the hash of `haylen.graphics.RenderTargets.Options`.
static const uint64_t HAYLEN_GRAPHICS_RENDER_TARGETS_OPTIONS_TYPE = 0x6C304E5CC83594E3ULL;

// An image of the graphics API that something outside the engine owns.
typedef struct HaylenGraphicsRenderTargetsExternalImage {
    HaylenStruct header;
    uint32_t kind;
    uint64_t handle;
    uint32_t width;
    uint32_t height;
    uint32_t layer;
    uint32_t layers;
    uint32_t format;
    uint64_t foveation;
} HaylenGraphicsRenderTargetsExternalImage;

// The id of the type of `HaylenGraphicsRenderTargetsExternalImage`, the hash of `haylen.graphics.RenderTargets.ExternalImage`.
static const uint64_t HAYLEN_GRAPHICS_RENDER_TARGETS_EXTERNAL_IMAGE_TYPE = 0x00A2B051C35FA109ULL;

// The images of an owner outside the engine that a target draws into.
typedef struct HaylenGraphicsRenderTargetsExternal {
    HaylenStruct header;
    HaylenGraphicsRenderTargetsExternalImage color;
    HaylenGraphicsRenderTargetsExternalImage depth;
} HaylenGraphicsRenderTargetsExternal;

// The id of the type of `HaylenGraphicsRenderTargetsExternal`, the hash of `haylen.graphics.RenderTargets.External`.
static const uint64_t HAYLEN_GRAPHICS_RENDER_TARGETS_EXTERNAL_TYPE = 0xF1DF4DDF7047B5ECULL;

// What a render target is now.
typedef struct HaylenGraphicsRenderTargetsDescription {
    HaylenStruct header;
    uint32_t width;
    uint32_t height;
    uint32_t colors;
    uint32_t samples;
    bool depth;
    bool depthTexture;
    bool emptied;
} HaylenGraphicsRenderTargetsDescription;

// The id of the type of `HaylenGraphicsRenderTargetsDescription`, the hash of `haylen.graphics.RenderTargets.Description`.
static const uint64_t HAYLEN_GRAPHICS_RENDER_TARGETS_DESCRIPTION_TYPE = 0xCE4EA0D288DA513BULL;

// How far a video got.
enum HaylenGraphicsVideosStatus { HAYLEN_GRAPHICS_VIDEOS_STATUS_LOADING = 0, HAYLEN_GRAPHICS_VIDEOS_STATUS_READY = 1, HAYLEN_GRAPHICS_VIDEOS_STATUS_FAILED = 2 };

// What a video tells.
enum HaylenGraphicsVideosEventKind { HAYLEN_GRAPHICS_VIDEOS_EVENT_KIND_READY = 0, HAYLEN_GRAPHICS_VIDEOS_EVENT_KIND_COMPLETE = 1, HAYLEN_GRAPHICS_VIDEOS_EVENT_KIND_FAILED = 2 };

// How a video plays, which may change while it does. Every field counts as it is, so a caller that wants the video as its file has it fills `volume` and `rate` with 1.
typedef struct HaylenGraphicsVideosPlayback {
    HaylenStruct header;
    float volume;
    float rate;
    bool muted;
    bool loop;
} HaylenGraphicsVideosPlayback;

// The id of the type of `HaylenGraphicsVideosPlayback`, the hash of `haylen.graphics.Videos.Playback`.
static const uint64_t HAYLEN_GRAPHICS_VIDEOS_PLAYBACK_TYPE = 0x9AE5E85AD47BFFF6ULL;

// How a video opens.
typedef struct HaylenGraphicsVideosOptions {
    HaylenStruct header;
    HaylenString bus;
    HaylenGraphicsVideosPlayback playback;
    bool autoplay;
    uint32_t processMode;
    HaylenHandle target;
} HaylenGraphicsVideosOptions;

// The id of the type of `HaylenGraphicsVideosOptions`, the hash of `haylen.graphics.Videos.Options`.
static const uint64_t HAYLEN_GRAPHICS_VIDEOS_OPTIONS_TYPE = 0x677D05D647F818D7ULL;

// What a video tells, valid while the listener runs.
typedef struct HaylenGraphicsVideosEvent {
    HaylenStruct header;
    uint32_t kind;
    HaylenString code;
    HaylenString message;
} HaylenGraphicsVideosEvent;

// The id of the type of `HaylenGraphicsVideosEvent`, the hash of `haylen.graphics.Videos.Event`.
static const uint64_t HAYLEN_GRAPHICS_VIDEOS_EVENT_TYPE = 0x3CDE2AA7EE892151ULL;

// What a video is now. Its text is valid until the next call.
typedef struct HaylenGraphicsVideosState {
    HaylenStruct header;
    uint32_t status;
    bool playing;
    bool ended;
    bool seeking;
    double time;
    double duration;
    uint32_t width;
    uint32_t height;
    uint64_t frameCount;
    HaylenGraphicsVideosPlayback playback;
    HaylenString failure;
} HaylenGraphicsVideosState;

// The id of the type of `HaylenGraphicsVideosState`, the hash of `haylen.graphics.Videos.State`.
static const uint64_t HAYLEN_GRAPHICS_VIDEOS_STATE_TYPE = 0x1C6B116192139D14ULL;

// A renderer of a plugin that draws into the frames that the composer composes, as the 2D and the 3D renderers of the engine do. It adds entries while the app draws, such as the views of a renderer of its own, which the composer orders with the canvases of 2D and the views of 3D by their order, and it renders them when the composer asks, on the frame thread. Every function runs on the frame thread, and a function that fails ends the frame as a draw that fails does.
typedef struct HaylenGraphicsFrameSourceTable {
    // Starts a frame, before the app draws it.
    // The pointer may be null. A call then does nothing.
    HaylenResult (*beginFrame)(void* self, const HaylenGraphicsFrameSourceFrame* frame, HaylenError* error);
    // Ends the entry that the source has open, as a capture begins or ends, so what the app draws next opens an entry in the new destination.
    // The pointer may be null. A call then does nothing.
    HaylenResult (*closeEntry)(void* self, HaylenError* error);
    // Makes what the passes of the frame need, once the app drew the frame and before its textures upload.
    // The pointer may be null. A call then does nothing.
    HaylenResult (*prepare)(void* self, HaylenError* error);
    // Writes the buffers of the frame, once its textures uploaded.
    // The pointer may be null. A call then does nothing.
    HaylenResult (*upload)(void* self, HaylenError* error);
    // Returns whether an entry of the screen reads what lies under it in its destination, so the screen draws into an image of its own first.
    // The pointer may be null. The screen draws straight into its window, so an entry that samples what lies under it finds nothing there.
    bool (*readsScreen)(void* self);
    // Renders the passes of its own that an entry needs before it reaches its destination, in the order the entries began, outside every pass of the composer.
    // The pointer may be null. A call then does nothing.
    HaylenResult (*renderOffscreen)(void* self, uint64_t entry, HaylenError* error);
    // Draws an entry into the pass of its destination, which the composer opened.
    HaylenResult (*composite)(void* self, uint64_t entry, const HaylenGraphicsFrameSourcePass* pass, HaylenError* error);
    // Drops what the frame recorded, after the frame was submitted or failed, so the next frame starts clean.
    // The pointer may be null. A call then does nothing.
    void (*endFrame)(void* self);
    // Returns what the source did in the last frame.
    // The pointer may be null. The statistics of the app count no passes and no draw calls of the source.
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

// The qualified name by which plugins provide and require the service whose table is `HaylenGraphicsTexturesTable`.
static const char HAYLEN_GRAPHICS_TEXTURES_SERVICE[] = "haylen.graphics.Textures";

// The textures of plugins, which the UI, 2D, the materials of 3D and the shaders sample as they sample any other texture. Each one lives until it is released or its owner ends, and as long as something that draws still holds it. Its handle stays valid when another GPU device replaces a lost one. A texture then comes back with the pixels it was made of, unless `discardContent` let go of them, while a dynamic texture and a storage texture come back empty. A plugin hears of it through the event `GraphicsRestored` of `haylen.core.Events` and asks `describe` whether its texture is `emptied`, which stays so until new pixels cover the whole texture.
typedef struct HaylenGraphicsTexturesTable {
    // Makes a texture. It fails with `unsupported` for a type, a size, a format, a filter or a usage that the device lacks, with a sentence that says what it lacks, with `invalid` for pixels of another count than the shape takes, and with `failed` when the device has no room for the texture.
    HaylenResult (*create)(void* self, HaylenOwner owner, const HaylenGraphicsTexturesOptions* options, HaylenHandle* result, HaylenError* error);
    // Reads the bytes of an image file on a worker thread, in every format that the engine and the plugins of `haylen.graphics.ImageDecoders` read, KTX2 files among them, and makes a texture of it. The callback runs once on the frame thread. The end of the owner gives the decode up and drops the callback.
    HaylenResult (*decode)(void* self, varn_dataview* encoded, const HaylenGraphicsTexturesDecodeOptions* options, HaylenOwner owner, HaylenCallback decoded, HaylenError* error);
    // Makes a texture that shows a range of the mip levels and layers of another one, with its settings, and keeps that texture alive. It fails with `unsupported` on a device without views, and with `invalid` for a type that the texture has no view of, for a range that it does not hold and for a view of a view.
    HaylenResult (*createView)(void* self, HaylenOwner owner, HaylenHandle texture, const HaylenGraphicsTexturesViewOptions* options, HaylenHandle* result, HaylenError* error);
    // Changes the pixels of a region of a dynamic texture from the pixels of the region alone, which the engine copies before the call returns. Every draw of the frame shows them, and the GPU receives only the regions that changed, each pixel once. It fails with `invalid` for a texture that is not dynamic or that shows a frame of `importImage`, for a layer or a region outside the texture and for pixels that end before the region does.
    HaylenResult (*update)(void* self, HaylenHandle texture, const HaylenGraphicsTexturesUpdate* update, HaylenError* error);
    // Gives a texture another image of any size, which everything that holds the texture shows from the next draw on. It fails with `invalid` for pixels of another count than the size takes, for a view, for a storage texture and for a texture of a render target.
    HaylenResult (*replace)(void* self, HaylenHandle texture, const HaylenGraphicsTexturesImage* image, HaylenError* error);
    // Shows a frame in a buffer of the platform, such as one of a camera, of a video decoder or of another renderer, in a flat dynamic texture, until an image of pixels replaces it. The texture takes the size of the frame, and the GPU converts the frame into the image of the texture in the next frame of the app, video of YUV included. The callback runs once on the frame thread when the GPU read the buffer, or at once when the call fails, so the plugin takes its buffer back only then. It fails with `invalid` for a texture that is not flat and dynamic, and with `unsupported` for a size that the device lacks and for a kind or a format that the graphics API does not import, with a sentence that names it.
    HaylenResult (*importImage)(void* self, HaylenHandle texture, const HaylenGpuPlatformFrame* frame, HaylenCallback released, uint32_t* result, HaylenError* error);
    // Returns what a texture is now.
    HaylenResult (*describe)(void* self, HaylenHandle texture, HaylenGraphicsTexturesDescription* result, HaylenError* error);
    // Returns the id of the GPU image behind a texture, which `haylen.gpu.NativeInterop` and the passes of a plugin take. The id holds while `update` and dispatches change the pixels. It ends when `replace`, `importImage` or a decode into the texture gives it another image, when a streamed texture loads or drops levels, when another GPU device replaces a lost one and once the last holder of the texture lets go, so a plugin asks again in each frame that uses it. The call allocates nothing.
    HaylenResult (*getGpuImage)(void* self, HaylenHandle texture, uint64_t* result, HaylenError* error);
    // Names a texture for the debug tools.
    HaylenResult (*setLabel)(void* self, HaylenHandle texture, HaylenString label, HaylenError* error);
    // Returns a texture as an object of the registered type `Texture`, which an event, a result of a method or a value of a module hands to scripts, where it is the texture of `haylen.graphics`. The object is valid while the handle is, and scripts keep the texture itself for as long as they need it.
    HaylenResult (*getInstance)(void* self, HaylenHandle texture, HaylenInstance* result, HaylenError* error);
    // Returns a handle of a texture that C++ or a script handed over as an object of the registered type `Texture`, such as one of `haylen.graphics`, which both sides then share. The object of a script is valid only during the call that hands it over, so a plugin that keeps the texture takes its handle here. It fails with `invalid` for an object of another type.
    HaylenResult (*fromInstance)(void* self, HaylenInstance instance, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Lets a texture go, whose memory returns once nothing draws it.
    HaylenResult (*release)(void* self, HaylenHandle texture, HaylenError* error);
} HaylenGraphicsTexturesTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenGraphicsReadbacksTable`.
static const char HAYLEN_GRAPHICS_READBACKS_SERVICE[] = "haylen.graphics.Readbacks";

// The pixels of textures and render targets back on the CPU, such as for a file, a test or a network stream. A read copies what the frame that asks for it leaves in the image, and its callback runs on the frame thread in a later frame, once the GPU finished the copy, so no read holds a frame up.
typedef struct HaylenGraphicsReadbacksTable {
    // Reads one layer of one mip level of a texture. It fails with `invalid` for a level or a layer that the texture lacks and for a format that has no colors to read.
    HaylenResult (*readTexture)(void* self, HaylenHandle texture, const HaylenGraphicsReadbacksLayer* layer, HaylenOwner owner, HaylenCallback read, HaylenError* error);
    // Reads the first color of a render target. It fails with `invalid` for a target of `importImages`.
    HaylenResult (*readTarget)(void* self, HaylenHandle target, uint32_t values, HaylenOwner owner, HaylenCallback read, HaylenError* error);
} HaylenGraphicsReadbacksTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenGraphicsRenderTargetsTable`.
static const char HAYLEN_GRAPHICS_RENDER_TARGETS_SERVICE[] = "haylen.graphics.RenderTargets";

// The render targets of plugins, images that passes draw into and that draws sample later, each with up to four colors and an optional depth. A target lives until it is released or its owner ends, and its textures as long as something still samples them. After another GPU device replaced a lost one, its handle stays valid and it comes back empty, as `describe` tells with `emptied` until something draws into it again.
typedef struct HaylenGraphicsRenderTargetsTable {
    // Makes a render target. It fails with `unsupported` for a size, a format, a count of samples or a resolve that the device lacks, with a sentence that says what it lacks, with `invalid` for attachments that no target combines, and with `failed` when the device has no room for the target.
    HaylenResult (*create)(void* self, HaylenOwner owner, const HaylenGraphicsRenderTargetsOptions* options, HaylenHandle* result, HaylenError* error);
    // Makes a render target that draws into images of the graphics API that the plugin owns, such as the images of a runtime that shows them itself. The target neither samples nor reads them, and the plugin keeps them until it released the target and the GPU finished the frames that drew into them. It fails with `unsupported` on a device that draws into no images of others and for a format or a size that it lacks.
    HaylenResult (*importImages)(void* self, HaylenOwner owner, const HaylenGraphicsRenderTargetsExternal* images, HaylenHandle* result, HaylenError* error);
    // Returns the texture of a color of a target, which draws sample as any other texture. It fails with `invalid` for a color that the target lacks and for a target of `importImages`.
    HaylenResult (*getTexture)(void* self, HaylenHandle target, uint32_t color, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Returns the texture of the depth of a target. It fails with `invalid` for a target made without `depthTexture`.
    HaylenResult (*getDepthTexture)(void* self, HaylenHandle target, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Fills the smaller levels of a target that keeps mipmaps from its first color, after a pass of the plugin drew into it. Canvases do this by themselves. A target without mipmaps takes nothing.
    HaylenResult (*generateMipmaps)(void* self, HaylenHandle target, HaylenError* error);
    // Returns what a target is now.
    HaylenResult (*describe)(void* self, HaylenHandle target, HaylenGraphicsRenderTargetsDescription* result, HaylenError* error);
    // Returns the id of the GPU image behind the texture of a color, which `haylen.gpu.NativeInterop` and the passes of a plugin sample, with the samples of each pixel resolved. The id ends when another GPU device replaces a lost one and once the last holder of the target lets go. The call allocates nothing.
    HaylenResult (*getGpuImage)(void* self, HaylenHandle target, uint32_t color, uint64_t* result, HaylenError* error);
    // Returns the id of the GPU image that a pass of a plugin draws a color into: the samples of a target with several of them, which the pass resolves into the image of `getGpuImage`, and that image itself otherwise. The id ends when another GPU device replaces a lost one and once the last holder of the target lets go.
    HaylenResult (*getColorAttachment)(void* self, HaylenHandle target, uint32_t color, uint64_t* result, HaylenError* error);
    // Returns the id of the GPU image that a pass of a plugin draws the depth of a target into, or 0 for a target without a depth. The id ends when another GPU device replaces a lost one and once the last holder of the target lets go.
    HaylenResult (*getDepthAttachment)(void* self, HaylenHandle target, uint64_t* result, HaylenError* error);
    // Returns a render target as an object of the registered type `RenderTarget`, which an event, a result of a method or a value of a module hands to scripts, where it is the render target of `haylen.graphics`. The object is valid while the handle is, and scripts keep the render target itself for as long as they need it.
    HaylenResult (*getInstance)(void* self, HaylenHandle target, HaylenInstance* result, HaylenError* error);
    // Returns a handle of a render target that C++ or a script handed over as an object of the registered type `RenderTarget`, such as one of `haylen.graphics`, which both sides then share. The object of a script is valid only during the call that hands it over, so a plugin that keeps the render target takes its handle here. It fails with `invalid` for an object of another type.
    HaylenResult (*fromInstance)(void* self, HaylenInstance instance, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Lets a target go, whose memory returns once nothing draws it.
    HaylenResult (*release)(void* self, HaylenHandle target, HaylenError* error);
} HaylenGraphicsRenderTargetsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenGraphicsVideosTable`.
static const char HAYLEN_GRAPHICS_VIDEOS_SERVICE[] = "haylen.graphics.Videos";

// The videos of the app, each a file that plays into a texture with its sound through the mixer. A decoder of `haylen.graphics.VideoDecoders` or of the platform reads the file on the workers, so neither opening nor decoding holds a frame up.
typedef struct HaylenGraphicsVideosTable {
    // Opens the video at a path of the assets of the app, such as `videos/intro.mp4`, which downloads first when it is not on the device. The call returns at once, and a file that cannot load or play fails the video later, which the listener hears. The video closes with its owner, with `close` and with the app.
    HaylenResult (*open)(void* self, HaylenString path, const HaylenGraphicsVideosOptions* options, HaylenCallback listener, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Plays from the current time, or from the start once the video ended. A video that still loads plays once it is ready.
    HaylenResult (*play)(void* self, HaylenHandle video, HaylenError* error);
    // Holds the video where it is.
    HaylenResult (*pause)(void* self, HaylenHandle video, HaylenError* error);
    // Moves the video to a time within it, whose picture shows as soon as it is decoded.
    HaylenResult (*seek)(void* self, HaylenHandle video, double seconds, HaylenError* error);
    // Moves the video to the time that another clock gives in every frame, such as that of a timeline, around the end for a video that loops. A step ahead plays on and a jump seeks, so a video that a person scrubs shows its pictures on the way.
    HaylenResult (*follow)(void* self, HaylenHandle video, double seconds, HaylenError* error);
    // Changes how the video plays.
    HaylenResult (*setPlayback)(void* self, HaylenHandle video, const HaylenGraphicsVideosPlayback* playback, HaylenError* error);
    // Returns what the video is now.
    HaylenResult (*getState)(void* self, HaylenHandle video, HaylenGraphicsVideosState* result, HaylenError* error);
    // Returns the texture of the picture, which stays the same for the life of the video and is transparent until the first frame. `haylen.graphics2d.DrawLists` draws it, and a script takes its object of `getInstance`.
    HaylenResult (*getTexture)(void* self, HaylenHandle video, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Stops the video and lets go of its decoder. A texture of it that somebody holds keeps the last picture.
    HaylenResult (*close)(void* self, HaylenHandle video, HaylenError* error);
} HaylenGraphicsVideosTable;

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
