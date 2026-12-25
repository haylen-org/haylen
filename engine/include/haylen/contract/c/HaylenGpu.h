// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `179317b8ce66ec3573414205d5832470995a6bffe2c62e4f57e39be979aa7340`.
#pragma once

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The GPU device of an app, which the built-in plugin `haylen.graphics` starts for the first graphics API of the order of the app that starts on the machine: the graphics API it draws through, the shader language it runs, what it can do and the tool that captures its frames, so a plugin of any language picks the code and the formats it hands the device, and the kinds of surface that a window gives a device to draw into.

// A graphics API that a GPU device draws through. The device of the headless platform draws through none, and `port` is the API of the device that a port of the engine to another platform adds, since a build holds at most one port.
enum HaylenGpuApi { HAYLEN_GPU_API_NONE = 0, HAYLEN_GPU_API_METAL = 1, HAYLEN_GPU_API_DIRECT3D11 = 2, HAYLEN_GPU_API_DIRECT3D12 = 3, HAYLEN_GPU_API_VULKAN = 4, HAYLEN_GPU_API_OPEN_GL = 5, HAYLEN_GPU_API_OPEN_GL_ES = 6, HAYLEN_GPU_API_WEB_GL2 = 7, HAYLEN_GPU_API_WEB_GPU = 8, HAYLEN_GPU_API_PORT = 9 };

// What the native handles of a surface that a GPU device draws into are.
enum HaylenGpuSurfaceKind { HAYLEN_GPU_SURFACE_KIND_METAL_LAYER = 0, HAYLEN_GPU_SURFACE_KIND_WIN32 = 1, HAYLEN_GPU_SURFACE_KIND_DIRECT_COMPOSITION = 2, HAYLEN_GPU_SURFACE_KIND_XLIB = 3, HAYLEN_GPU_SURFACE_KIND_WAYLAND = 4, HAYLEN_GPU_SURFACE_KIND_ANDROID = 5, HAYLEN_GPU_SURFACE_KIND_WEB_CANVAS = 6, HAYLEN_GPU_SURFACE_KIND_GL = 7, HAYLEN_GPU_SURFACE_KIND_PORT = 8 };

// The shader language that a GPU device runs, which picks the code of a program in a shader package. Every language but `glsl300es` and `none` reads storage buffers.
enum HaylenGpuLanguage { HAYLEN_GPU_LANGUAGE_NONE = 0, HAYLEN_GPU_LANGUAGE_METAL_MACOS = 1, HAYLEN_GPU_LANGUAGE_METAL_IOS = 2, HAYLEN_GPU_LANGUAGE_METAL_IOS_SIMULATOR = 3, HAYLEN_GPU_LANGUAGE_HLSL5 = 4, HAYLEN_GPU_LANGUAGE_DXIL = 5, HAYLEN_GPU_LANGUAGE_GLSL430 = 6, HAYLEN_GPU_LANGUAGE_GLSL300ES = 7, HAYLEN_GPU_LANGUAGE_GLSL310ES = 8, HAYLEN_GPU_LANGUAGE_WGSL = 9, HAYLEN_GPU_LANGUAGE_SPIRV = 10, HAYLEN_GPU_LANGUAGE_PORT = 11 };

// The tool of a graphics API that records the commands of frames into a capture file, which its debugger opens.
enum HaylenGpuCaptureTool { HAYLEN_GPU_CAPTURE_TOOL_NONE = 0, HAYLEN_GPU_CAPTURE_TOOL_METAL_FRAME_CAPTURE = 1, HAYLEN_GPU_CAPTURE_TOOL_RENDER_DOC = 2, HAYLEN_GPU_CAPTURE_TOOL_PIX = 3 };

// The window system that a context of OpenGL or OpenGL ES of a GPU device belongs to, whose handles a runtime that shares the context takes.
enum HaylenGpuWindowing { HAYLEN_GPU_WINDOWING_NONE = 0, HAYLEN_GPU_WINDOWING_WGL = 1, HAYLEN_GPU_WINDOWING_GLX = 2, HAYLEN_GPU_WINDOWING_EGL = 3 };

// The buffers of the platforms that hold frames on the GPU, which a device samples without a copy of their pixels, such as the frames of a camera, a decoder of video or a renderer of a plugin.
enum HaylenGpuFrameKind { HAYLEN_GPU_FRAME_KIND_PIXEL_BUFFER = 0, HAYLEN_GPU_FRAME_KIND_IO_SURFACE = 1, HAYLEN_GPU_FRAME_KIND_HARDWARE_BUFFER = 2, HAYLEN_GPU_FRAME_KIND_VIDEO_FRAME = 3, HAYLEN_GPU_FRAME_KIND_SHARED_HANDLE = 4, HAYLEN_GPU_FRAME_KIND_DMA_BUF = 5 };

// The pixel formats of the frames in buffers of the platform: colors of four bytes per pixel in one plane, or video in a luma plane and a chroma plane of half the width and height.
enum HaylenGpuFrameFormat { HAYLEN_GPU_FRAME_FORMAT_RGBA8 = 0, HAYLEN_GPU_FRAME_FORMAT_BGRA8 = 1, HAYLEN_GPU_FRAME_FORMAT_NV12 = 2, HAYLEN_GPU_FRAME_FORMAT_P010 = 3 };

// The colors of the primaries that the luma and chroma of a frame of video encode.
enum HaylenGpuColorMatrix { HAYLEN_GPU_COLOR_MATRIX_UNKNOWN = 0, HAYLEN_GPU_COLOR_MATRIX_BT601 = 1, HAYLEN_GPU_COLOR_MATRIX_BT709 = 2, HAYLEN_GPU_COLOR_MATRIX_BT2020 = 3 };

// The span of the values of the luma and chroma of a frame of video.
enum HaylenGpuColorRange { HAYLEN_GPU_COLOR_RANGE_UNKNOWN = 0, HAYLEN_GPU_COLOR_RANGE_VIDEO = 1, HAYLEN_GPU_COLOR_RANGE_FULL = 2 };

// The formats of the images of the GPU device. The depth formats belong to the depth of render targets, and a device without `depth24Stencil8` gives `depth32FloatStencil8` its place. The formats of the BC, ETC2, EAC and ASTC families hold compressed blocks of pixels, which a device samples as they are and which no pass draws into. `GraphicsDevice.getFormatSupport` tells what a device does with a format.
enum HaylenGpuPixelFormat { HAYLEN_GPU_PIXEL_FORMAT_R8 = 0, HAYLEN_GPU_PIXEL_FORMAT_RG8 = 1, HAYLEN_GPU_PIXEL_FORMAT_RGBA8 = 2, HAYLEN_GPU_PIXEL_FORMAT_RGBA8_SRGB = 3, HAYLEN_GPU_PIXEL_FORMAT_BGRA8 = 4, HAYLEN_GPU_PIXEL_FORMAT_RGB10_A2 = 5, HAYLEN_GPU_PIXEL_FORMAT_RG11_B10_FLOAT = 6, HAYLEN_GPU_PIXEL_FORMAT_R16_FLOAT = 7, HAYLEN_GPU_PIXEL_FORMAT_RG16_FLOAT = 8, HAYLEN_GPU_PIXEL_FORMAT_RGBA16_FLOAT = 9, HAYLEN_GPU_PIXEL_FORMAT_R32_FLOAT = 10, HAYLEN_GPU_PIXEL_FORMAT_RG32_FLOAT = 11, HAYLEN_GPU_PIXEL_FORMAT_RGBA32_FLOAT = 12, HAYLEN_GPU_PIXEL_FORMAT_DEPTH16 = 13, HAYLEN_GPU_PIXEL_FORMAT_DEPTH32_FLOAT = 14, HAYLEN_GPU_PIXEL_FORMAT_DEPTH24_STENCIL8 = 15, HAYLEN_GPU_PIXEL_FORMAT_DEPTH32_FLOAT_STENCIL8 = 16, HAYLEN_GPU_PIXEL_FORMAT_BC1 = 17, HAYLEN_GPU_PIXEL_FORMAT_BC1_SRGB = 18, HAYLEN_GPU_PIXEL_FORMAT_BC2 = 19, HAYLEN_GPU_PIXEL_FORMAT_BC2_SRGB = 20, HAYLEN_GPU_PIXEL_FORMAT_BC3 = 21, HAYLEN_GPU_PIXEL_FORMAT_BC3_SRGB = 22, HAYLEN_GPU_PIXEL_FORMAT_BC4 = 23, HAYLEN_GPU_PIXEL_FORMAT_BC4_SNORM = 24, HAYLEN_GPU_PIXEL_FORMAT_BC5 = 25, HAYLEN_GPU_PIXEL_FORMAT_BC5_SNORM = 26, HAYLEN_GPU_PIXEL_FORMAT_BC6H_UFLOAT = 27, HAYLEN_GPU_PIXEL_FORMAT_BC6H_FLOAT = 28, HAYLEN_GPU_PIXEL_FORMAT_BC7 = 29, HAYLEN_GPU_PIXEL_FORMAT_BC7_SRGB = 30, HAYLEN_GPU_PIXEL_FORMAT_ETC2_RGB8 = 31, HAYLEN_GPU_PIXEL_FORMAT_ETC2_RGB8_SRGB = 32, HAYLEN_GPU_PIXEL_FORMAT_ETC2_RGB8_A1 = 33, HAYLEN_GPU_PIXEL_FORMAT_ETC2_RGB8_A1_SRGB = 34, HAYLEN_GPU_PIXEL_FORMAT_ETC2_RGBA8 = 35, HAYLEN_GPU_PIXEL_FORMAT_ETC2_RGBA8_SRGB = 36, HAYLEN_GPU_PIXEL_FORMAT_EAC_R11 = 37, HAYLEN_GPU_PIXEL_FORMAT_EAC_R11_SNORM = 38, HAYLEN_GPU_PIXEL_FORMAT_EAC_RG11 = 39, HAYLEN_GPU_PIXEL_FORMAT_EAC_RG11_SNORM = 40, HAYLEN_GPU_PIXEL_FORMAT_ASTC4X4 = 41, HAYLEN_GPU_PIXEL_FORMAT_ASTC4X4_SRGB = 42, HAYLEN_GPU_PIXEL_FORMAT_ASTC4X4_HDR = 43, HAYLEN_GPU_PIXEL_FORMAT_ASTC5X4 = 44, HAYLEN_GPU_PIXEL_FORMAT_ASTC5X4_SRGB = 45, HAYLEN_GPU_PIXEL_FORMAT_ASTC5X4_HDR = 46, HAYLEN_GPU_PIXEL_FORMAT_ASTC5X5 = 47, HAYLEN_GPU_PIXEL_FORMAT_ASTC5X5_SRGB = 48, HAYLEN_GPU_PIXEL_FORMAT_ASTC5X5_HDR = 49, HAYLEN_GPU_PIXEL_FORMAT_ASTC6X5 = 50, HAYLEN_GPU_PIXEL_FORMAT_ASTC6X5_SRGB = 51, HAYLEN_GPU_PIXEL_FORMAT_ASTC6X5_HDR = 52, HAYLEN_GPU_PIXEL_FORMAT_ASTC6X6 = 53, HAYLEN_GPU_PIXEL_FORMAT_ASTC6X6_SRGB = 54, HAYLEN_GPU_PIXEL_FORMAT_ASTC6X6_HDR = 55, HAYLEN_GPU_PIXEL_FORMAT_ASTC8X5 = 56, HAYLEN_GPU_PIXEL_FORMAT_ASTC8X5_SRGB = 57, HAYLEN_GPU_PIXEL_FORMAT_ASTC8X5_HDR = 58, HAYLEN_GPU_PIXEL_FORMAT_ASTC8X6 = 59, HAYLEN_GPU_PIXEL_FORMAT_ASTC8X6_SRGB = 60, HAYLEN_GPU_PIXEL_FORMAT_ASTC8X6_HDR = 61, HAYLEN_GPU_PIXEL_FORMAT_ASTC8X8 = 62, HAYLEN_GPU_PIXEL_FORMAT_ASTC8X8_SRGB = 63, HAYLEN_GPU_PIXEL_FORMAT_ASTC8X8_HDR = 64, HAYLEN_GPU_PIXEL_FORMAT_ASTC10X5 = 65, HAYLEN_GPU_PIXEL_FORMAT_ASTC10X5_SRGB = 66, HAYLEN_GPU_PIXEL_FORMAT_ASTC10X5_HDR = 67, HAYLEN_GPU_PIXEL_FORMAT_ASTC10X6 = 68, HAYLEN_GPU_PIXEL_FORMAT_ASTC10X6_SRGB = 69, HAYLEN_GPU_PIXEL_FORMAT_ASTC10X6_HDR = 70, HAYLEN_GPU_PIXEL_FORMAT_ASTC10X8 = 71, HAYLEN_GPU_PIXEL_FORMAT_ASTC10X8_SRGB = 72, HAYLEN_GPU_PIXEL_FORMAT_ASTC10X8_HDR = 73, HAYLEN_GPU_PIXEL_FORMAT_ASTC10X10 = 74, HAYLEN_GPU_PIXEL_FORMAT_ASTC10X10_SRGB = 75, HAYLEN_GPU_PIXEL_FORMAT_ASTC10X10_HDR = 76, HAYLEN_GPU_PIXEL_FORMAT_ASTC12X10 = 77, HAYLEN_GPU_PIXEL_FORMAT_ASTC12X10_SRGB = 78, HAYLEN_GPU_PIXEL_FORMAT_ASTC12X10_HDR = 79, HAYLEN_GPU_PIXEL_FORMAT_ASTC12X12 = 80, HAYLEN_GPU_PIXEL_FORMAT_ASTC12X12_SRGB = 81, HAYLEN_GPU_PIXEL_FORMAT_ASTC12X12_HDR = 82 };

// The types of textures.
enum HaylenGpuTextureType { HAYLEN_GPU_TEXTURE_TYPE_FLAT = 0, HAYLEN_GPU_TEXTURE_TYPE_ARRAY = 1, HAYLEN_GPU_TEXTURE_TYPE_VOLUME = 2, HAYLEN_GPU_TEXTURE_TYPE_CUBE = 3, HAYLEN_GPU_TEXTURE_TYPE_CUBE_ARRAY = 4 };

// Which adapter a GPU device draws with. A device whose graphics API does not tell its GPUs apart or has no software rasterizer takes the adapter that its system gives it.
enum HaylenGpuAdapter { HAYLEN_GPU_ADAPTER_HIGH_PERFORMANCE = 0, HAYLEN_GPU_ADAPTER_LOW_POWER = 1, HAYLEN_GPU_ADAPTER_SOFTWARE = 2 };

// The formats of vertex attributes. The normalized and float formats feed float inputs of the shader, from 0 to 1 for an unsigned one and from -1 to 1 for a signed one, and `uByte4`, `short2`, `uShort4` and `uInt` feed integer inputs.
enum HaylenGpuVertexFormat { HAYLEN_GPU_VERTEX_FORMAT_FLOAT = 0, HAYLEN_GPU_VERTEX_FORMAT_FLOAT2 = 1, HAYLEN_GPU_VERTEX_FORMAT_FLOAT3 = 2, HAYLEN_GPU_VERTEX_FORMAT_FLOAT4 = 3, HAYLEN_GPU_VERTEX_FORMAT_HALF2 = 4, HAYLEN_GPU_VERTEX_FORMAT_HALF4 = 5, HAYLEN_GPU_VERTEX_FORMAT_U_BYTE4 = 6, HAYLEN_GPU_VERTEX_FORMAT_U_BYTE4_NORMALIZED = 7, HAYLEN_GPU_VERTEX_FORMAT_BYTE4_NORMALIZED = 8, HAYLEN_GPU_VERTEX_FORMAT_SHORT2 = 9, HAYLEN_GPU_VERTEX_FORMAT_SHORT2_NORMALIZED = 10, HAYLEN_GPU_VERTEX_FORMAT_U_SHORT2_NORMALIZED = 11, HAYLEN_GPU_VERTEX_FORMAT_SHORT4_NORMALIZED = 12, HAYLEN_GPU_VERTEX_FORMAT_U_SHORT4 = 13, HAYLEN_GPU_VERTEX_FORMAT_U_SHORT4_NORMALIZED = 14, HAYLEN_GPU_VERTEX_FORMAT_U_INT = 15, HAYLEN_GPU_VERTEX_FORMAT_U_INT1010102_NORMALIZED = 16 };

// What the vertices of a draw form.
enum HaylenGpuPrimitive { HAYLEN_GPU_PRIMITIVE_TRIANGLES = 0, HAYLEN_GPU_PRIMITIVE_TRIANGLE_STRIP = 1, HAYLEN_GPU_PRIMITIVE_LINES = 2, HAYLEN_GPU_PRIMITIVE_LINE_STRIP = 3, HAYLEN_GPU_PRIMITIVE_POINTS = 4 };

// The type of the indices of a draw.
enum HaylenGpuIndexType { HAYLEN_GPU_INDEX_TYPE_NONE = 0, HAYLEN_GPU_INDEX_TYPE_UINT16 = 1, HAYLEN_GPU_INDEX_TYPE_UINT32 = 2 };

// What a blend multiplies a color by.
enum HaylenGpuBlendFactor { HAYLEN_GPU_BLEND_FACTOR_ZERO = 0, HAYLEN_GPU_BLEND_FACTOR_ONE = 1, HAYLEN_GPU_BLEND_FACTOR_SOURCE_COLOR = 2, HAYLEN_GPU_BLEND_FACTOR_ONE_MINUS_SOURCE_COLOR = 3, HAYLEN_GPU_BLEND_FACTOR_SOURCE_ALPHA = 4, HAYLEN_GPU_BLEND_FACTOR_ONE_MINUS_SOURCE_ALPHA = 5, HAYLEN_GPU_BLEND_FACTOR_DESTINATION_COLOR = 6, HAYLEN_GPU_BLEND_FACTOR_ONE_MINUS_DESTINATION_COLOR = 7, HAYLEN_GPU_BLEND_FACTOR_DESTINATION_ALPHA = 8, HAYLEN_GPU_BLEND_FACTOR_ONE_MINUS_DESTINATION_ALPHA = 9, HAYLEN_GPU_BLEND_FACTOR_SOURCE_ALPHA_SATURATED = 10, HAYLEN_GPU_BLEND_FACTOR_BLEND_COLOR = 11, HAYLEN_GPU_BLEND_FACTOR_ONE_MINUS_BLEND_COLOR = 12 };

// How a blend joins the color of the draw, the source, and the color under it, the destination.
enum HaylenGpuBlendOperation { HAYLEN_GPU_BLEND_OPERATION_ADD = 0, HAYLEN_GPU_BLEND_OPERATION_SUBTRACT = 1, HAYLEN_GPU_BLEND_OPERATION_REVERSE_SUBTRACT = 2, HAYLEN_GPU_BLEND_OPERATION_MINIMUM = 3, HAYLEN_GPU_BLEND_OPERATION_MAXIMUM = 4 };

// A comparison of a new value with the one that is there.
enum HaylenGpuCompareFunction { HAYLEN_GPU_COMPARE_FUNCTION_NEVER = 0, HAYLEN_GPU_COMPARE_FUNCTION_LESS = 1, HAYLEN_GPU_COMPARE_FUNCTION_EQUAL = 2, HAYLEN_GPU_COMPARE_FUNCTION_LESS_EQUAL = 3, HAYLEN_GPU_COMPARE_FUNCTION_GREATER = 4, HAYLEN_GPU_COMPARE_FUNCTION_NOT_EQUAL = 5, HAYLEN_GPU_COMPARE_FUNCTION_GREATER_EQUAL = 6, HAYLEN_GPU_COMPARE_FUNCTION_ALWAYS = 7 };

// What a draw does with the stencil under it.
enum HaylenGpuStencilOperation { HAYLEN_GPU_STENCIL_OPERATION_KEEP = 0, HAYLEN_GPU_STENCIL_OPERATION_ZERO = 1, HAYLEN_GPU_STENCIL_OPERATION_REPLACE = 2, HAYLEN_GPU_STENCIL_OPERATION_INCREMENT_CLAMP = 3, HAYLEN_GPU_STENCIL_OPERATION_DECREMENT_CLAMP = 4, HAYLEN_GPU_STENCIL_OPERATION_INVERT = 5, HAYLEN_GPU_STENCIL_OPERATION_INCREMENT_WRAP = 6, HAYLEN_GPU_STENCIL_OPERATION_DECREMENT_WRAP = 7 };

// The faces that a pipeline leaves out.
enum HaylenGpuCullMode { HAYLEN_GPU_CULL_MODE_NONE = 0, HAYLEN_GPU_CULL_MODE_FRONT = 1, HAYLEN_GPU_CULL_MODE_BACK = 2 };

// The order of the vertices of a front face on the screen.
enum HaylenGpuFrontFace { HAYLEN_GPU_FRONT_FACE_COUNTER_CLOCKWISE = 0, HAYLEN_GPU_FRONT_FACE_CLOCKWISE = 1 };

// How a sampler reads between texels.
enum HaylenGpuFilter { HAYLEN_GPU_FILTER_NEAREST = 0, HAYLEN_GPU_FILTER_LINEAR = 1 };

// How a sampler reads coordinates outside the image.
enum HaylenGpuWrap { HAYLEN_GPU_WRAP_CLAMP_TO_EDGE = 0, HAYLEN_GPU_WRAP_REPEAT = 1, HAYLEN_GPU_WRAP_MIRRORED_REPEAT = 2, HAYLEN_GPU_WRAP_CLAMP_TO_BORDER = 3 };

// The border colors that every graphics API with border colors has.
enum HaylenGpuBorderColor { HAYLEN_GPU_BORDER_COLOR_TRANSPARENT_BLACK = 0, HAYLEN_GPU_BORDER_COLOR_OPAQUE_BLACK = 1, HAYLEN_GPU_BORDER_COLOR_OPAQUE_WHITE = 2 };

// The stages of programs.
enum HaylenGpuStage { HAYLEN_GPU_STAGE_VERTEX = 0, HAYLEN_GPU_STAGE_FRAGMENT = 1, HAYLEN_GPU_STAGE_COMPUTE = 2 };

// What a texture slot of a program reads.
enum HaylenGpuSampleType { HAYLEN_GPU_SAMPLE_TYPE_FLOAT = 0, HAYLEN_GPU_SAMPLE_TYPE_UNFILTERABLE_FLOAT = 1, HAYLEN_GPU_SAMPLE_TYPE_DEPTH = 2, HAYLEN_GPU_SAMPLE_TYPE_SIGNED_INTEGER = 3, HAYLEN_GPU_SAMPLE_TYPE_UNSIGNED_INTEGER = 4 };

// What a sampler slot of a program does.
enum HaylenGpuSamplerType { HAYLEN_GPU_SAMPLER_TYPE_FILTERING = 0, HAYLEN_GPU_SAMPLER_TYPE_NON_FILTERING = 1, HAYLEN_GPU_SAMPLER_TYPE_COMPARISON = 2 };

// How the contents of a buffer change.
enum HaylenGpuBufferUpdate { HAYLEN_GPU_BUFFER_UPDATE_IMMUTABLE = 0, HAYLEN_GPU_BUFFER_UPDATE_DYNAMIC = 1, HAYLEN_GPU_BUFFER_UPDATE_STREAM = 2 };

// What an image serves as.
enum HaylenGpuImageKind { HAYLEN_GPU_IMAGE_KIND_TEXTURE = 0, HAYLEN_GPU_IMAGE_KIND_DYNAMIC = 1, HAYLEN_GPU_IMAGE_KIND_RENDER_TARGET = 2, HAYLEN_GPU_IMAGE_KIND_DEPTH_STENCIL = 3, HAYLEN_GPU_IMAGE_KIND_STORAGE = 4, HAYLEN_GPU_IMAGE_KIND_SHADING_RATE = 5, HAYLEN_GPU_IMAGE_KIND_SPARSE = 6 };

// What the handle of an image that something outside the device owns names.
enum HaylenGpuExternalImageKind { HAYLEN_GPU_EXTERNAL_IMAGE_KIND_TEXTURE = 0, HAYLEN_GPU_EXTERNAL_IMAGE_KIND_CUBE = 1, HAYLEN_GPU_EXTERNAL_IMAGE_KIND_FRAMEBUFFER = 2 };

// What a pass starts an attachment with.
enum HaylenGpuLoad { HAYLEN_GPU_LOAD_CLEAR = 0, HAYLEN_GPU_LOAD_KEEP = 1, HAYLEN_GPU_LOAD_DONT_CARE = 2 };

// What a pass leaves of an attachment, which tile GPUs skip writing back to memory when the pass discards it.
enum HaylenGpuStore { HAYLEN_GPU_STORE_STORE = 0, HAYLEN_GPU_STORE_DISCARD = 1 };

// How a depth resolve turns the samples of each pixel into one depth.
enum HaylenGpuDepthResolve { HAYLEN_GPU_DEPTH_RESOLVE_SAMPLE_ZERO = 0, HAYLEN_GPU_DEPTH_RESOLVE_MIN = 1, HAYLEN_GPU_DEPTH_RESOLVE_MAX = 2 };

// How far a device came with a pipeline.
enum HaylenGpuPipelineState { HAYLEN_GPU_PIPELINE_STATE_READY = 0, HAYLEN_GPU_PIPELINE_STATE_COMPILING = 1, HAYLEN_GPU_PIPELINE_STATE_FAILED = 2 };

// The layout of the pixels of a copy of an image, red, green, blue and alpha in that order.
enum HaylenGpuReadbackLayout { HAYLEN_GPU_READBACK_LAYOUT_RGBA8 = 0, HAYLEN_GPU_READBACK_LAYOUT_RGBA_FLOAT = 1 };

// What the device can do, from its GPU when it starts, so the values differ between machines. The sizes are in pixels and the bytes are bytes.
typedef struct HaylenGpuDeviceCapabilities {
    HaylenStruct header;
    int32_t maxImageSize;
    int32_t maxArrayLayers;
    int32_t maxVolumeSize;
    int32_t maxCubeSize;
    bool cubeArrays;
    bool imageViews;
    bool multisampledTextures;
    bool depthLayers;
    bool colorlessFragmentDepth;
    bool depthReadsBesideComparisons;
    bool zeroToOneDepth;
    bool independentBlend;
    uint32_t depthResolves;
    bool memorylessAttachments;
    bool mobileGpu;
    bool gpuTiming;
    bool passTiming;
    bool occlusionQueries;
    int32_t maxAnisotropy;
    float maxLodBias;
    bool borderColors;
    uint64_t maxBufferSize;
    int32_t maxVertexStorageBuffers;
    int32_t maxFragmentStorageBuffers;
    uint64_t maxStorageBufferSize;
    bool indirectBuffers;
    bool multiDrawIndirect;
    bool indirectDrawCount;
    bool indirectFirstInstance;
    bool nativeBundles;
    bool compute;
    int32_t maxComputeStorageBuffers;
    int32_t maxStorageImages;
    bool readableStorageImages;
    int32_t maxWorkgroupSizeX;
    int32_t maxWorkgroupSizeY;
    int32_t maxWorkgroupSizeZ;
    int32_t maxWorkgroupInvocations;
    int32_t maxWorkgroupCount;
    bool subgroups;
    bool multiview;
    int32_t shadingRateTile;
    bool sparseImages;
    bool externalImages;
    bool externalFramebuffers;
    bool foveatedImages;
    uint32_t frameImports;
    uint32_t frameFormats;
    uint64_t maxUniformBlockSize;
} HaylenGpuDeviceCapabilities;

// The id of the type of `HaylenGpuDeviceCapabilities`, the hash of `haylen.gpu.DeviceCapabilities`.
static const uint64_t HAYLEN_GPU_DEVICE_CAPABILITIES_TYPE = 0xBE4454CF45BDB012ULL;

// A frame in a buffer of the platform on the GPU, which the device samples without a copy of its pixels. The producer keeps the buffer as it is, and its fence open, until the engine tells that it let go of the frame.
typedef struct HaylenGpuPlatformFrame {
    HaylenStruct header;
    uint32_t kind;
    uint64_t handle;
    uint32_t width;
    uint32_t height;
    uint32_t format;
    uint32_t matrix;
    uint32_t range;
    uint32_t stride;
    uint32_t offset;
    int64_t chromaHandle;
    uint32_t chromaStride;
    uint32_t chromaOffset;
    uint64_t modifier;
    int64_t fence;
    uint64_t fenceValue;
} HaylenGpuPlatformFrame;

// The id of the type of `HaylenGpuPlatformFrame`, the hash of `haylen.gpu.PlatformFrame`.
static const uint64_t HAYLEN_GPU_PLATFORM_FRAME_TYPE = 0x0E5C3ED685293B5AULL;

// The objects of the graphics API that a GPU device draws with, as the API of the system takes them, such as a pointer or a handle, which a runtime that draws with the same GPU takes, such as the XR runtime of the system when it opens a session. A field that the graphics API of the device does not have is 0.
typedef struct HaylenGpuNativeHandles {
    HaylenStruct header;
    uint32_t api;
    uint64_t instance;
    uint64_t physicalDevice;
    uint64_t device;
    uint64_t queue;
    uint32_t queueFamily;
    uint32_t queueIndex;
    uint32_t windowing;
    uint64_t display;
    uint64_t config;
    uint64_t context;
    uint64_t drawable;
    uint64_t visual;
    uint64_t adapter;
} HaylenGpuNativeHandles;

// The id of the type of `HaylenGpuNativeHandles`, the hash of `haylen.gpu.NativeHandles`.
static const uint64_t HAYLEN_GPU_NATIVE_HANDLES_TYPE = 0x52DFCAADD5633338ULL;

// What an item of a request names.
enum HaylenGpuDeviceRequesterItemKind { HAYLEN_GPU_DEVICE_REQUESTER_ITEM_KIND_LIBRARY = 0, HAYLEN_GPU_DEVICE_REQUESTER_ITEM_KIND_VULKAN_INSTANCE_EXTENSION = 1, HAYLEN_GPU_DEVICE_REQUESTER_ITEM_KIND_VULKAN_DEVICE_EXTENSION = 2, HAYLEN_GPU_DEVICE_REQUESTER_ITEM_KIND_VULKAN_LAYER = 3, HAYLEN_GPU_DEVICE_REQUESTER_ITEM_KIND_VULKAN_FEATURES = 4, HAYLEN_GPU_DEVICE_REQUESTER_ITEM_KIND_WEB_GPU_FEATURE = 5 };

// How the device of a graphics API started with a request.
enum HaylenGpuDeviceRequesterOutcome { HAYLEN_GPU_DEVICE_REQUESTER_OUTCOME_MET = 0, HAYLEN_GPU_DEVICE_REQUESTER_OUTCOME_DECLINED = 1, HAYLEN_GPU_DEVICE_REQUESTER_OUTCOME_FAILED = 2 };

// What the requester asks of the device of a graphics API.
typedef struct HaylenGpuDeviceRequesterRequest {
    HaylenStruct header;
    bool asks;
    bool required;
    uint32_t oldestMajor;
    uint32_t oldestMinor;
    uint64_t adapter;
    bool makesVulkanObjects;
} HaylenGpuDeviceRequesterRequest;

// The id of the type of `HaylenGpuDeviceRequesterRequest`, the hash of `haylen.gpu.DeviceRequester.Request`.
static const uint64_t HAYLEN_GPU_DEVICE_REQUESTER_REQUEST_TYPE = 0xD15C8C818BB415F1ULL;

// An item of a request.
typedef struct HaylenGpuDeviceRequesterItem {
    HaylenStruct header;
    uint32_t kind;
    HaylenString name;
    uint32_t value;
    HaylenBytes data;
} HaylenGpuDeviceRequesterItem;

// The id of the type of `HaylenGpuDeviceRequesterItem`, the hash of `haylen.gpu.DeviceRequester.Item`.
static const uint64_t HAYLEN_GPU_DEVICE_REQUESTER_ITEM_TYPE = 0x9DCE8FA2A7AC9F1FULL;

// An object of Vulkan that the requester made.
typedef struct HaylenGpuDeviceRequesterMade {
    HaylenStruct header;
    int32_t vkResult;
    uint64_t handle;
} HaylenGpuDeviceRequesterMade;

// The id of the type of `HaylenGpuDeviceRequesterMade`, the hash of `haylen.gpu.DeviceRequester.Made`.
static const uint64_t HAYLEN_GPU_DEVICE_REQUESTER_MADE_TYPE = 0xA6A4E6C56FDB93C5ULL;

// What the requester makes the Vulkan instance with.
typedef struct HaylenGpuDeviceRequesterVulkanInstanceOptions {
    HaylenStruct header;
    uint64_t info;
    uint64_t getInstanceProcAddress;
} HaylenGpuDeviceRequesterVulkanInstanceOptions;

// The id of the type of `HaylenGpuDeviceRequesterVulkanInstanceOptions`, the hash of `haylen.gpu.DeviceRequester.VulkanInstanceOptions`.
static const uint64_t HAYLEN_GPU_DEVICE_REQUESTER_VULKAN_INSTANCE_OPTIONS_TYPE = 0x2F7A6F29B156E70AULL;

// What the requester makes the Vulkan device with.
typedef struct HaylenGpuDeviceRequesterVulkanDeviceOptions {
    HaylenStruct header;
    uint64_t physicalDevice;
    uint64_t info;
    uint64_t getInstanceProcAddress;
} HaylenGpuDeviceRequesterVulkanDeviceOptions;

// The id of the type of `HaylenGpuDeviceRequesterVulkanDeviceOptions`, the hash of `haylen.gpu.DeviceRequester.VulkanDeviceOptions`.
static const uint64_t HAYLEN_GPU_DEVICE_REQUESTER_VULKAN_DEVICE_OPTIONS_TYPE = 0xC76290F17AC2F75DULL;

// What an occlusion query answers.
enum HaylenGpuGraphicsDeviceOcclusion { HAYLEN_GPU_GRAPHICS_DEVICE_OCCLUSION_PENDING = 0, HAYLEN_GPU_GRAPHICS_DEVICE_OCCLUSION_HIDDEN = 1, HAYLEN_GPU_GRAPHICS_DEVICE_OCCLUSION_VISIBLE = 2 };

// What the device does with one pixel format.
typedef struct HaylenGpuGraphicsDeviceFormatSupport {
    HaylenStruct header;
    bool sample;
    bool filter;
    bool render;
    bool blend;
    bool storage;
    bool mipmaps;
    bool blockCopies;
    bool sparse;
    bool compareFilter;
    uint32_t sampleCounts;
    uint32_t sampledCounts;
} HaylenGpuGraphicsDeviceFormatSupport;

// The id of the type of `HaylenGpuGraphicsDeviceFormatSupport`, the hash of `haylen.gpu.GraphicsDevice.FormatSupport`.
static const uint64_t HAYLEN_GPU_GRAPHICS_DEVICE_FORMAT_SUPPORT_TYPE = 0x4BEAE0E4A356D7E5ULL;

// The size of a surface in pixels.
typedef struct HaylenGpuGraphicsDeviceSize {
    HaylenStruct header;
    int32_t width;
    int32_t height;
    int32_t windowWidth;
    int32_t windowHeight;
} HaylenGpuGraphicsDeviceSize;

// The id of the type of `HaylenGpuGraphicsDeviceSize`, the hash of `haylen.gpu.GraphicsDevice.Size`.
static const uint64_t HAYLEN_GPU_GRAPHICS_DEVICE_SIZE_TYPE = 0xF848056A9D190A08ULL;

// A window that a device draws into, as the platform hands it over.
typedef struct HaylenGpuGraphicsDeviceSurface {
    HaylenStruct header;
    uint32_t kind;
    uint64_t layer;
    uint64_t window;
    uint64_t display;
    HaylenString canvas;
    HaylenObject gl;
    HaylenGpuGraphicsDeviceSize size;
    int32_t sampleCount;
    bool vsync;
    bool transparent;
    HaylenObject transactions;
} HaylenGpuGraphicsDeviceSurface;

// The id of the type of `HaylenGpuGraphicsDeviceSurface`, the hash of `haylen.gpu.GraphicsDevice.Surface`.
static const uint64_t HAYLEN_GPU_GRAPHICS_DEVICE_SURFACE_TYPE = 0xC96D1FB0C12851C0ULL;

// What a buffer serves as. A uniform buffer is nothing else besides the source and the destination of copies, and an index buffer is no vertex buffer.
typedef struct HaylenGpuGraphicsDeviceBufferUsage {
    HaylenStruct header;
    bool vertex;
    bool index;
    bool uniform;
    bool storage;
    bool indirect;
    bool copySource;
    bool copyDestination;
} HaylenGpuGraphicsDeviceBufferUsage;

// The id of the type of `HaylenGpuGraphicsDeviceBufferUsage`, the hash of `haylen.gpu.GraphicsDevice.BufferUsage`.
static const uint64_t HAYLEN_GPU_GRAPHICS_DEVICE_BUFFER_USAGE_TYPE = 0x1FA959A6F4C4F0DEULL;

// A buffer to make.
typedef struct HaylenGpuGraphicsDeviceBufferOptions {
    HaylenStruct header;
    uint64_t size;
    HaylenBytes data;
    HaylenGpuGraphicsDeviceBufferUsage usage;
    uint32_t update;
    HaylenString label;
    HaylenHandle kept;
} HaylenGpuGraphicsDeviceBufferOptions;

// The id of the type of `HaylenGpuGraphicsDeviceBufferOptions`, the hash of `haylen.gpu.GraphicsDevice.BufferOptions`.
static const uint64_t HAYLEN_GPU_GRAPHICS_DEVICE_BUFFER_OPTIONS_TYPE = 0x420E9209A6157A0BULL;

// An image to make.
typedef struct HaylenGpuGraphicsDeviceImageOptions {
    HaylenStruct header;
    uint32_t type;
    int32_t width;
    int32_t height;
    int32_t layers;
    int32_t mipLevels;
    int32_t sampleCount;
    uint32_t format;
    uint32_t kind;
    bool transient;
    HaylenHandle tilePool;
    const HaylenBytes* levels;
    size_t levelsCount;
    HaylenString label;
    HaylenHandle kept;
} HaylenGpuGraphicsDeviceImageOptions;

// The id of the type of `HaylenGpuGraphicsDeviceImageOptions`, the hash of `haylen.gpu.GraphicsDevice.ImageOptions`.
static const uint64_t HAYLEN_GPU_GRAPHICS_DEVICE_IMAGE_OPTIONS_TYPE = 0xF328A2D9A99712F0ULL;

// A view of a range of the mip levels and layers of an image, which bindings take in the place of an image.
typedef struct HaylenGpuGraphicsDeviceViewOptions {
    HaylenStruct header;
    HaylenHandle image;
    uint32_t type;
    int32_t baseMipLevel;
    int32_t mipLevels;
    int32_t baseLayer;
    int32_t layers;
    HaylenString label;
    HaylenHandle kept;
} HaylenGpuGraphicsDeviceViewOptions;

// The id of the type of `HaylenGpuGraphicsDeviceViewOptions`, the hash of `haylen.gpu.GraphicsDevice.ViewOptions`.
static const uint64_t HAYLEN_GPU_GRAPHICS_DEVICE_VIEW_OPTIONS_TYPE = 0x883C5E16D0415C3AULL;

// A sampler to make.
typedef struct HaylenGpuGraphicsDeviceSamplerOptions {
    HaylenStruct header;
    uint32_t minification;
    uint32_t magnification;
    uint32_t mipmap;
    uint32_t wrapU;
    uint32_t wrapV;
    uint32_t wrapW;
    float minLod;
    float maxLod;
    float lodBias;
    int32_t maxAnisotropy;
    bool compares;
    uint32_t compare;
    uint32_t borderColor;
    HaylenString label;
    HaylenHandle kept;
} HaylenGpuGraphicsDeviceSamplerOptions;

// The id of the type of `HaylenGpuGraphicsDeviceSamplerOptions`, the hash of `haylen.gpu.GraphicsDevice.SamplerOptions`.
static const uint64_t HAYLEN_GPU_GRAPHICS_DEVICE_SAMPLER_OPTIONS_TYPE = 0x034D8F267223DFB7ULL;

// An image of the graphics API that something outside the device owns, such as the image of an eye that an XR runtime gives a frame.
typedef struct HaylenGpuGraphicsDeviceExternalImage {
    HaylenStruct header;
    uint32_t kind;
    uint64_t handle;
    int32_t width;
    int32_t height;
    int32_t layer;
    int32_t layers;
    uint32_t format;
    uint64_t foveation;
    HaylenString label;
    HaylenHandle kept;
} HaylenGpuGraphicsDeviceExternalImage;

// The id of the type of `HaylenGpuGraphicsDeviceExternalImage`, the hash of `haylen.gpu.GraphicsDevice.ExternalImage`.
static const uint64_t HAYLEN_GPU_GRAPHICS_DEVICE_EXTERNAL_IMAGE_TYPE = 0xE058D74EE2F7B75BULL;

// Tells the producer of a frame of the platform that the GPU no longer reads its buffer.
typedef struct HaylenGpuGraphicsDeviceFrameRelease {
    HaylenStruct header;
    uint64_t handle;
} HaylenGpuGraphicsDeviceFrameRelease;

// The id of the type of `HaylenGpuGraphicsDeviceFrameRelease`, the hash of `haylen.gpu.GraphicsDevice.FrameRelease`.
static const uint64_t HAYLEN_GPU_GRAPHICS_DEVICE_FRAME_RELEASE_TYPE = 0xBF2AB28C9EA62FABULL;

// A frame of a buffer of the platform that programs sample without a copy.
typedef struct HaylenGpuGraphicsDeviceExternalFrame {
    HaylenStruct header;
    HaylenGpuPlatformFrame frame;
    HaylenCallback released;
    HaylenString label;
    HaylenHandle kept;
} HaylenGpuGraphicsDeviceExternalFrame;

// The id of the type of `HaylenGpuGraphicsDeviceExternalFrame`, the hash of `haylen.gpu.GraphicsDevice.ExternalFrame`.
static const uint64_t HAYLEN_GPU_GRAPHICS_DEVICE_EXTERNAL_FRAME_TYPE = 0x02306FC58669A1E7ULL;

// One stage of a program in the language of the device.
typedef struct HaylenGpuGraphicsDeviceStageCode {
    HaylenStruct header;
    HaylenString source;
    HaylenBytes bytecode;
    HaylenString entry;
    HaylenString profile;
} HaylenGpuGraphicsDeviceStageCode;

// The id of the type of `HaylenGpuGraphicsDeviceStageCode`, the hash of `haylen.gpu.GraphicsDevice.StageCode`.
static const uint64_t HAYLEN_GPU_GRAPHICS_DEVICE_STAGE_CODE_TYPE = 0x365231EA80AB57A8ULL;

// A vertex input of a program.
typedef struct HaylenGpuGraphicsDeviceAttribute {
    HaylenStruct header;
    int32_t location;
    HaylenString name;
} HaylenGpuGraphicsDeviceAttribute;

// The id of the type of `HaylenGpuGraphicsDeviceAttribute`, the hash of `haylen.gpu.GraphicsDevice.Attribute`.
static const uint64_t HAYLEN_GPU_GRAPHICS_DEVICE_ATTRIBUTE_TYPE = 0xD41CC379BE4609F3ULL;

// A uniform block of a program.
typedef struct HaylenGpuGraphicsDeviceBlockBinding {
    HaylenStruct header;
    int32_t slot;
    bool vertex;
    bool fragment;
    bool compute;
    uint32_t size;
    int32_t binding;
    int32_t set;
    HaylenString glslName;
} HaylenGpuGraphicsDeviceBlockBinding;

// The id of the type of `HaylenGpuGraphicsDeviceBlockBinding`, the hash of `haylen.gpu.GraphicsDevice.BlockBinding`.
static const uint64_t HAYLEN_GPU_GRAPHICS_DEVICE_BLOCK_BINDING_TYPE = 0x177B79A4892F4C33ULL;

// A storage buffer of a program.
typedef struct HaylenGpuGraphicsDeviceStorageBinding {
    HaylenStruct header;
    int32_t slot;
    uint32_t stage;
    uint32_t size;
    uint32_t stride;
    int32_t binding;
    int32_t set;
    bool writable;
} HaylenGpuGraphicsDeviceStorageBinding;

// The id of the type of `HaylenGpuGraphicsDeviceStorageBinding`, the hash of `haylen.gpu.GraphicsDevice.StorageBinding`.
static const uint64_t HAYLEN_GPU_GRAPHICS_DEVICE_STORAGE_BINDING_TYPE = 0x1566E5D6F33BE01FULL;

// A storage image of a compute program.
typedef struct HaylenGpuGraphicsDeviceStorageImageBinding {
    HaylenStruct header;
    int32_t slot;
    uint32_t type;
    uint32_t format;
    bool readable;
    int32_t binding;
    int32_t set;
} HaylenGpuGraphicsDeviceStorageImageBinding;

// The id of the type of `HaylenGpuGraphicsDeviceStorageImageBinding`, the hash of `haylen.gpu.GraphicsDevice.StorageImageBinding`.
static const uint64_t HAYLEN_GPU_GRAPHICS_DEVICE_STORAGE_IMAGE_BINDING_TYPE = 0xDAB0D09E37A7D888ULL;

// A texture slot of a program.
typedef struct HaylenGpuGraphicsDeviceTextureBinding {
    HaylenStruct header;
    int32_t slot;
    uint32_t stage;
    uint32_t type;
    uint32_t sampleType;
    bool multisampled;
    int32_t binding;
    int32_t set;
} HaylenGpuGraphicsDeviceTextureBinding;

// The id of the type of `HaylenGpuGraphicsDeviceTextureBinding`, the hash of `haylen.gpu.GraphicsDevice.TextureBinding`.
static const uint64_t HAYLEN_GPU_GRAPHICS_DEVICE_TEXTURE_BINDING_TYPE = 0x7916D83FF9CD0279ULL;

// A sampler slot of a program.
typedef struct HaylenGpuGraphicsDeviceSamplerBinding {
    HaylenStruct header;
    int32_t slot;
    uint32_t stage;
    uint32_t type;
    int32_t binding;
    int32_t set;
} HaylenGpuGraphicsDeviceSamplerBinding;

// The id of the type of `HaylenGpuGraphicsDeviceSamplerBinding`, the hash of `haylen.gpu.GraphicsDevice.SamplerBinding`.
static const uint64_t HAYLEN_GPU_GRAPHICS_DEVICE_SAMPLER_BINDING_TYPE = 0x320475382EB45CCCULL;

// A texture and a sampler that the OpenGL languages combine into one sampler object.
typedef struct HaylenGpuGraphicsDeviceTexturePair {
    HaylenStruct header;
    uint32_t stage;
    int32_t texture;
    int32_t sampler;
    HaylenString glslName;
} HaylenGpuGraphicsDeviceTexturePair;

// The id of the type of `HaylenGpuGraphicsDeviceTexturePair`, the hash of `haylen.gpu.GraphicsDevice.TexturePair`.
static const uint64_t HAYLEN_GPU_GRAPHICS_DEVICE_TEXTURE_PAIR_TYPE = 0xAFB6AD08870292FCULL;

// A stream frame of a program, which samples an image that `importFrame` made, or another flat image of floats.
typedef struct HaylenGpuGraphicsDeviceFrameBinding {
    HaylenStruct header;
    uint32_t stage;
    int32_t texture;
    bool planes;
    int32_t chroma;
    int32_t conversion;
} HaylenGpuGraphicsDeviceFrameBinding;

// The id of the type of `HaylenGpuGraphicsDeviceFrameBinding`, the hash of `haylen.gpu.GraphicsDevice.FrameBinding`.
static const uint64_t HAYLEN_GPU_GRAPHICS_DEVICE_FRAME_BINDING_TYPE = 0xCB29C1CB428A6037ULL;

// A program to make. A render program has a vertex and a fragment stage, and a compute program a compute stage alone.
typedef struct HaylenGpuGraphicsDeviceProgramOptions {
    HaylenStruct header;
    HaylenGpuGraphicsDeviceStageCode vertex;
    HaylenGpuGraphicsDeviceStageCode fragment;
    HaylenGpuGraphicsDeviceStageCode compute;
    int32_t workgroupSizeX;
    int32_t workgroupSizeY;
    int32_t workgroupSizeZ;
    const HaylenGpuGraphicsDeviceAttribute* attributes;
    size_t attributesCount;
    const HaylenGpuGraphicsDeviceBlockBinding* blocks;
    size_t blocksCount;
    const HaylenGpuGraphicsDeviceStorageBinding* storageBuffers;
    size_t storageBuffersCount;
    const HaylenGpuGraphicsDeviceStorageImageBinding* storageImages;
    size_t storageImagesCount;
    const HaylenGpuGraphicsDeviceTextureBinding* textures;
    size_t texturesCount;
    const HaylenGpuGraphicsDeviceSamplerBinding* samplers;
    size_t samplersCount;
    const HaylenGpuGraphicsDeviceTexturePair* pairs;
    size_t pairsCount;
    const HaylenGpuGraphicsDeviceFrameBinding* frames;
    size_t framesCount;
    int32_t views;
    uint64_t constants;
    HaylenString label;
    HaylenHandle kept;
} HaylenGpuGraphicsDeviceProgramOptions;

// The id of the type of `HaylenGpuGraphicsDeviceProgramOptions`, the hash of `haylen.gpu.GraphicsDevice.ProgramOptions`.
static const uint64_t HAYLEN_GPU_GRAPHICS_DEVICE_PROGRAM_OPTIONS_TYPE = 0xE197F304A0CA2DEBULL;

// How a pipeline steps through a vertex buffer.
typedef struct HaylenGpuGraphicsDeviceVertexBufferLayout {
    HaylenStruct header;
    int32_t stride;
    bool perInstance;
} HaylenGpuGraphicsDeviceVertexBufferLayout;

// The id of the type of `HaylenGpuGraphicsDeviceVertexBufferLayout`, the hash of `haylen.gpu.GraphicsDevice.VertexBufferLayout`.
static const uint64_t HAYLEN_GPU_GRAPHICS_DEVICE_VERTEX_BUFFER_LAYOUT_TYPE = 0x2D7FEC383229D05BULL;

// Where an attribute lies in each element of its buffer.
typedef struct HaylenGpuGraphicsDeviceVertexAttribute {
    HaylenStruct header;
    int32_t location;
    int32_t buffer;
    int32_t offset;
    uint32_t format;
} HaylenGpuGraphicsDeviceVertexAttribute;

// The id of the type of `HaylenGpuGraphicsDeviceVertexAttribute`, the hash of `haylen.gpu.GraphicsDevice.VertexAttribute`.
static const uint64_t HAYLEN_GPU_GRAPHICS_DEVICE_VERTEX_ATTRIBUTE_TYPE = 0xB0F6C08194650BD1ULL;

// How the colors of draws join those under them.
typedef struct HaylenGpuGraphicsDeviceBlend {
    HaylenStruct header;
    bool enabled;
    uint32_t sourceColor;
    uint32_t destinationColor;
    uint32_t colorOperation;
    uint32_t sourceAlpha;
    uint32_t destinationAlpha;
    uint32_t alphaOperation;
} HaylenGpuGraphicsDeviceBlend;

// The id of the type of `HaylenGpuGraphicsDeviceBlend`, the hash of `haylen.gpu.GraphicsDevice.Blend`.
static const uint64_t HAYLEN_GPU_GRAPHICS_DEVICE_BLEND_TYPE = 0xBA8AFF99AE12C2A4ULL;

// A color target of a pipeline.
typedef struct HaylenGpuGraphicsDeviceColorTarget {
    HaylenStruct header;
    uint32_t format;
    uint32_t writeMask;
    HaylenGpuGraphicsDeviceBlend blend;
} HaylenGpuGraphicsDeviceColorTarget;

// The id of the type of `HaylenGpuGraphicsDeviceColorTarget`, the hash of `haylen.gpu.GraphicsDevice.ColorTarget`.
static const uint64_t HAYLEN_GPU_GRAPHICS_DEVICE_COLOR_TARGET_TYPE = 0xBA716C90C62C8DA5ULL;

// The stencil test of the front or the back faces.
typedef struct HaylenGpuGraphicsDeviceStencilFace {
    HaylenStruct header;
    uint32_t compare;
    uint32_t fail;
    uint32_t depthFail;
    uint32_t pass;
} HaylenGpuGraphicsDeviceStencilFace;

// The id of the type of `HaylenGpuGraphicsDeviceStencilFace`, the hash of `haylen.gpu.GraphicsDevice.StencilFace`.
static const uint64_t HAYLEN_GPU_GRAPHICS_DEVICE_STENCIL_FACE_TYPE = 0xC75BE9AE14142D56ULL;

// The depth and stencil tests of a pipeline.
typedef struct HaylenGpuGraphicsDeviceDepthStencil {
    HaylenStruct header;
    bool attached;
    uint32_t format;
    uint32_t depthCompare;
    bool depthWrite;
    bool stencilEnabled;
    HaylenGpuGraphicsDeviceStencilFace stencilFront;
    HaylenGpuGraphicsDeviceStencilFace stencilBack;
    uint32_t stencilReadMask;
    uint32_t stencilWriteMask;
    float depthBias;
    float depthBiasSlope;
} HaylenGpuGraphicsDeviceDepthStencil;

// The id of the type of `HaylenGpuGraphicsDeviceDepthStencil`, the hash of `haylen.gpu.GraphicsDevice.DepthStencil`.
static const uint64_t HAYLEN_GPU_GRAPHICS_DEVICE_DEPTH_STENCIL_TYPE = 0xA0D20A8D10203882ULL;

// A pipeline of draws to make.
typedef struct HaylenGpuGraphicsDevicePipelineOptions {
    HaylenStruct header;
    HaylenHandle program;
    const HaylenGpuGraphicsDeviceVertexBufferLayout* buffers;
    size_t buffersCount;
    const HaylenGpuGraphicsDeviceVertexAttribute* attributes;
    size_t attributesCount;
    uint32_t primitive;
    uint32_t indexType;
    const HaylenGpuGraphicsDeviceColorTarget* colors;
    size_t colorsCount;
    HaylenGpuGraphicsDeviceDepthStencil depthStencil;
    uint32_t cullMode;
    uint32_t frontFace;
    int32_t sampleCount;
    bool alphaToCoverage;
    bool swapchain;
    bool coarseShading;
    HaylenObject queue;
    HaylenString label;
    HaylenHandle kept;
} HaylenGpuGraphicsDevicePipelineOptions;

// The id of the type of `HaylenGpuGraphicsDevicePipelineOptions`, the hash of `haylen.gpu.GraphicsDevice.PipelineOptions`.
static const uint64_t HAYLEN_GPU_GRAPHICS_DEVICE_PIPELINE_OPTIONS_TYPE = 0x9BD1119BF88965B3ULL;

// A pipeline of dispatches to make.
typedef struct HaylenGpuGraphicsDeviceComputePipelineOptions {
    HaylenStruct header;
    HaylenHandle program;
    HaylenObject queue;
    HaylenString label;
    HaylenHandle kept;
} HaylenGpuGraphicsDeviceComputePipelineOptions;

// The id of the type of `HaylenGpuGraphicsDeviceComputePipelineOptions`, the hash of `haylen.gpu.GraphicsDevice.ComputePipelineOptions`.
static const uint64_t HAYLEN_GPU_GRAPHICS_DEVICE_COMPUTE_PIPELINE_OPTIONS_TYPE = 0x2667BF9F2638AE86ULL;

// A color attachment of an offscreen pass.
typedef struct HaylenGpuGraphicsDeviceColorAttachment {
    HaylenStruct header;
    HaylenHandle image;
    int32_t mipLevel;
    int32_t layer;
    uint32_t load;
    uint32_t store;
    HaylenColor clear;
    HaylenHandle resolve;
    int32_t resolveMipLevel;
    int32_t resolveLayer;
} HaylenGpuGraphicsDeviceColorAttachment;

// The id of the type of `HaylenGpuGraphicsDeviceColorAttachment`, the hash of `haylen.gpu.GraphicsDevice.ColorAttachment`.
static const uint64_t HAYLEN_GPU_GRAPHICS_DEVICE_COLOR_ATTACHMENT_TYPE = 0x6F266B1297F91EF9ULL;

// The depth and stencil attachment of an offscreen pass.
typedef struct HaylenGpuGraphicsDeviceDepthStencilAttachment {
    HaylenStruct header;
    HaylenHandle image;
    int32_t mipLevel;
    int32_t layer;
    uint32_t depthLoad;
    uint32_t depthStore;
    float clearDepth;
    uint32_t stencilLoad;
    uint32_t stencilStore;
    uint32_t clearStencil;
    HaylenHandle resolve;
    int32_t resolveMipLevel;
    int32_t resolveLayer;
    uint32_t resolveMode;
} HaylenGpuGraphicsDeviceDepthStencilAttachment;

// The id of the type of `HaylenGpuGraphicsDeviceDepthStencilAttachment`, the hash of `haylen.gpu.GraphicsDevice.DepthStencilAttachment`.
static const uint64_t HAYLEN_GPU_GRAPHICS_DEVICE_DEPTH_STENCIL_ATTACHMENT_TYPE = 0x44D5CAEF3668C1FFULL;

// A pass of draws. A pass without attachments draws into the swapchain of its surface, whose load, clear color, clear depth and clear stencil are those of the pass.
typedef struct HaylenGpuGraphicsDevicePassOptions {
    HaylenStruct header;
    const HaylenGpuGraphicsDeviceColorAttachment* colors;
    size_t colorsCount;
    HaylenGpuGraphicsDeviceDepthStencilAttachment depthStencil;
    uint32_t load;
    HaylenColor clear;
    float clearDepth;
    uint32_t clearStencil;
    HaylenString label;
    int32_t surface;
    int32_t views;
    HaylenHandle queries;
    HaylenHandle shadingRates;
} HaylenGpuGraphicsDevicePassOptions;

// The id of the type of `HaylenGpuGraphicsDevicePassOptions`, the hash of `haylen.gpu.GraphicsDevice.PassOptions`.
static const uint64_t HAYLEN_GPU_GRAPHICS_DEVICE_PASS_OPTIONS_TYPE = 0x1F77B8BD9FB828F2ULL;

// What the draws and the dispatches after them read, each list by the bind slots of the program, with 0 for a slot that it leaves empty.
typedef struct HaylenGpuGraphicsDeviceBindings {
    HaylenStruct header;
    const HaylenHandle* vertexBuffers;
    size_t vertexBuffersCount;
    const int32_t* vertexOffsets;
    size_t vertexOffsetsCount;
    HaylenHandle indexBuffer;
    int32_t indexOffset;
    const HaylenHandle* uniformBuffers;
    size_t uniformBuffersCount;
    const uint64_t* uniformOffsets;
    size_t uniformOffsetsCount;
    const HaylenHandle* storageBuffers;
    size_t storageBuffersCount;
    const HaylenHandle* textures;
    size_t texturesCount;
    const HaylenHandle* samplers;
    size_t samplersCount;
    const HaylenHandle* storageImages;
    size_t storageImagesCount;
    const int32_t* storageLevels;
    size_t storageLevelsCount;
} HaylenGpuGraphicsDeviceBindings;

// The id of the type of `HaylenGpuGraphicsDeviceBindings`, the hash of `haylen.gpu.GraphicsDevice.Bindings`.
static const uint64_t HAYLEN_GPU_GRAPHICS_DEVICE_BINDINGS_TYPE = 0x8BD3632C958FA807ULL;

// The draws that one call reads from a buffer of indirect arguments, `count` records of four words without indices, the vertices, the instances, the first vertex and the first instance, or of five with them, the indices, the instances, the first index, the base added to each index and the first instance.
typedef struct HaylenGpuGraphicsDeviceIndirectDraws {
    HaylenStruct header;
    HaylenHandle arguments;
    uint64_t offset;
    int32_t count;
    uint64_t stride;
    HaylenHandle countBuffer;
    uint64_t countOffset;
} HaylenGpuGraphicsDeviceIndirectDraws;

// The id of the type of `HaylenGpuGraphicsDeviceIndirectDraws`, the hash of `haylen.gpu.GraphicsDevice.IndirectDraws`.
static const uint64_t HAYLEN_GPU_GRAPHICS_DEVICE_INDIRECT_DRAWS_TYPE = 0xDF3ABFE7AC43291EULL;

// The attachments of the passes that a bundle runs in.
typedef struct HaylenGpuGraphicsDeviceBundleOptions {
    HaylenStruct header;
    const uint32_t* colors;
    size_t colorsCount;
    bool hasDepthStencil;
    uint32_t depthStencil;
    int32_t sampleCount;
    int32_t views;
    bool swapchain;
    HaylenString label;
} HaylenGpuGraphicsDeviceBundleOptions;

// The id of the type of `HaylenGpuGraphicsDeviceBundleOptions`, the hash of `haylen.gpu.GraphicsDevice.BundleOptions`.
static const uint64_t HAYLEN_GPU_GRAPHICS_DEVICE_BUNDLE_OPTIONS_TYPE = 0x429EDDD4BEF0C9C9ULL;

// The memory that sparse images share, made whole.
typedef struct HaylenGpuGraphicsDeviceTilePoolOptions {
    HaylenStruct header;
    int32_t tiles;
    HaylenString label;
    HaylenHandle kept;
} HaylenGpuGraphicsDeviceTilePoolOptions;

// The id of the type of `HaylenGpuGraphicsDeviceTilePoolOptions`, the hash of `haylen.gpu.GraphicsDevice.TilePoolOptions`.
static const uint64_t HAYLEN_GPU_GRAPHICS_DEVICE_TILE_POOL_OPTIONS_TYPE = 0x07FE26F7A04A4697ULL;

// How the device lays a sparse image out in tiles.
typedef struct HaylenGpuGraphicsDeviceTileLayout {
    HaylenStruct header;
    int32_t tileWidth;
    int32_t tileHeight;
    int32_t tailLevel;
    int32_t tailTiles;
} HaylenGpuGraphicsDeviceTileLayout;

// The id of the type of `HaylenGpuGraphicsDeviceTileLayout`, the hash of `haylen.gpu.GraphicsDevice.TileLayout`.
static const uint64_t HAYLEN_GPU_GRAPHICS_DEVICE_TILE_LAYOUT_TYPE = 0xC9430672E411D3BFULL;

// A tile of a sparse image that takes memory of the pool of the image or gives it back.
typedef struct HaylenGpuGraphicsDeviceTileBinding {
    HaylenStruct header;
    HaylenHandle image;
    int32_t mipLevel;
    int32_t x;
    int32_t y;
    bool bound;
} HaylenGpuGraphicsDeviceTileBinding;

// The id of the type of `HaylenGpuGraphicsDeviceTileBinding`, the hash of `haylen.gpu.GraphicsDevice.TileBinding`.
static const uint64_t HAYLEN_GPU_GRAPHICS_DEVICE_TILE_BINDING_TYPE = 0xBA70AF940DDA1C82ULL;

// A set of occlusion queries to make.
typedef struct HaylenGpuGraphicsDeviceQuerySetOptions {
    HaylenStruct header;
    int32_t count;
    HaylenString label;
    HaylenHandle kept;
} HaylenGpuGraphicsDeviceQuerySetOptions;

// The id of the type of `HaylenGpuGraphicsDeviceQuerySetOptions`, the hash of `haylen.gpu.GraphicsDevice.QuerySetOptions`.
static const uint64_t HAYLEN_GPU_GRAPHICS_DEVICE_QUERY_SET_OPTIONS_TYPE = 0x8A9037CC485940B5ULL;

// New pixels for a region of a dynamic image or for whole tiles of a sparse one, whose region ends at the edge of the level or of a tile.
typedef struct HaylenGpuGraphicsDeviceImageWrite {
    HaylenStruct header;
    HaylenHandle image;
    int32_t mipLevel;
    int32_t layer;
    int32_t x;
    int32_t y;
    int32_t width;
    int32_t height;
    HaylenBytes pixels;
} HaylenGpuGraphicsDeviceImageWrite;

// The id of the type of `HaylenGpuGraphicsDeviceImageWrite`, the hash of `haylen.gpu.GraphicsDevice.ImageWrite`.
static const uint64_t HAYLEN_GPU_GRAPHICS_DEVICE_IMAGE_WRITE_TYPE = 0x1A36606FF514FFB9ULL;

// The time that the GPU took for a pass of a frame.
typedef struct HaylenGpuGraphicsDevicePassTime {
    HaylenStruct header;
    HaylenString label;
    bool compute;
    double seconds;
    uint64_t frame;
} HaylenGpuGraphicsDevicePassTime;

// The id of the type of `HaylenGpuGraphicsDevicePassTime`, the hash of `haylen.gpu.GraphicsDevice.PassTime`.
static const uint64_t HAYLEN_GPU_GRAPHICS_DEVICE_PASS_TIME_TYPE = 0x840C41FAE161C1ADULL;

// The time that the GPU took for a frame.
typedef struct HaylenGpuGraphicsDeviceFrameTime {
    HaylenStruct header;
    bool measured;
    double seconds;
    uint64_t frame;
} HaylenGpuGraphicsDeviceFrameTime;

// The id of the type of `HaylenGpuGraphicsDeviceFrameTime`, the hash of `haylen.gpu.GraphicsDevice.FrameTime`.
static const uint64_t HAYLEN_GPU_GRAPHICS_DEVICE_FRAME_TIME_TYPE = 0xB85FA8616EE0858BULL;

// How many objects of one kind exist.
typedef struct HaylenGpuGraphicsDevicePool {
    HaylenStruct header;
    HaylenString name;
    int32_t used;
    int32_t size;
} HaylenGpuGraphicsDevicePool;

// The id of the type of `HaylenGpuGraphicsDevicePool`, the hash of `haylen.gpu.GraphicsDevice.Pool`.
static const uint64_t HAYLEN_GPU_GRAPHICS_DEVICE_POOL_TYPE = 0xD84CE85E982201AFULL;

// How many pipelines a device made since it started.
typedef struct HaylenGpuGraphicsDevicePipelineCounts {
    HaylenStruct header;
    uint64_t compiled;
    uint64_t restored;
} HaylenGpuGraphicsDevicePipelineCounts;

// The id of the type of `HaylenGpuGraphicsDevicePipelineCounts`, the hash of `haylen.gpu.GraphicsDevice.PipelineCounts`.
static const uint64_t HAYLEN_GPU_GRAPHICS_DEVICE_PIPELINE_COUNTS_TYPE = 0xA0A67FE39224F497ULL;

// The tool that captures the frames of the device.
typedef struct HaylenGpuGraphicsDeviceCaptureSupport {
    HaylenStruct header;
    uint32_t tool;
    HaylenString missing;
} HaylenGpuGraphicsDeviceCaptureSupport;

// The id of the type of `HaylenGpuGraphicsDeviceCaptureSupport`, the hash of `haylen.gpu.GraphicsDevice.CaptureSupport`.
static const uint64_t HAYLEN_GPU_GRAPHICS_DEVICE_CAPTURE_SUPPORT_TYPE = 0x86E2B12E070AB2A8ULL;

// The range of the swapchains of the device.
typedef struct HaylenGpuGraphicsDeviceDynamicRange {
    HaylenStruct header;
    bool extended;
    HaylenString missing;
} HaylenGpuGraphicsDeviceDynamicRange;

// The id of the type of `HaylenGpuGraphicsDeviceDynamicRange`, the hash of `haylen.gpu.GraphicsDevice.DynamicRange`.
static const uint64_t HAYLEN_GPU_GRAPHICS_DEVICE_DYNAMIC_RANGE_TYPE = 0xDC041D9AA9563A2FULL;

// The colors of the swapchains of the device.
typedef struct HaylenGpuGraphicsDeviceGamut {
    HaylenStruct header;
    bool displayP3;
    HaylenString missing;
} HaylenGpuGraphicsDeviceGamut;

// The id of the type of `HaylenGpuGraphicsDeviceGamut`, the hash of `haylen.gpu.GraphicsDevice.Gamut`.
static const uint64_t HAYLEN_GPU_GRAPHICS_DEVICE_GAMUT_TYPE = 0xB7A166BEFBC35C35ULL;

// What a work of the queue receives on the thread of its worker.
typedef struct HaylenGpuGraphicsQueueRun {
    HaylenStruct header;
    uint64_t order;
} HaylenGpuGraphicsQueueRun;

// The id of the type of `HaylenGpuGraphicsQueueRun`, the hash of `haylen.gpu.GraphicsQueue.Run`.
static const uint64_t HAYLEN_GPU_GRAPHICS_QUEUE_RUN_TYPE = 0x8C6537253EC07755ULL;

// What the copy holds.
typedef struct HaylenGpuGraphicsReadbackCopy {
    HaylenStruct header;
    bool finished;
    HaylenBytes bytes;
} HaylenGpuGraphicsReadbackCopy;

// The id of the type of `HaylenGpuGraphicsReadbackCopy`, the hash of `haylen.gpu.GraphicsReadback.Copy`.
static const uint64_t HAYLEN_GPU_GRAPHICS_READBACK_COPY_TYPE = 0xD61868E71C1E2773ULL;

// The color space of the colors of a frame.
enum HaylenGpuWindowTransactionsColorSpace { HAYLEN_GPU_WINDOW_TRANSACTIONS_COLOR_SPACE_SRGB = 0, HAYLEN_GPU_WINDOW_TRANSACTIONS_COLOR_SPACE_DISPLAY_P3 = 1, HAYLEN_GPU_WINDOW_TRANSACTIONS_COLOR_SPACE_EXTENDED_LINEAR_SRGB = 2 };

// A frame that a buffer holds.
typedef struct HaylenGpuWindowTransactionsFrame {
    HaylenStruct header;
    uint32_t id;
    uint64_t buffer;
    int32_t fence;
    int32_t turns;
    int32_t width;
    int32_t height;
    uint32_t colorSpace;
    bool opaque;
} HaylenGpuWindowTransactionsFrame;

// The id of the type of `HaylenGpuWindowTransactionsFrame`, the hash of `haylen.gpu.WindowTransactions.Frame`.
static const uint64_t HAYLEN_GPU_WINDOW_TRANSACTIONS_FRAME_TYPE = 0xA0FA0A450F895B54ULL;

// Something that an owner asks of the device before it exists.
typedef struct HaylenGpuDeviceFactoryNamedRequester {
    HaylenStruct header;
    HaylenString owner;
    HaylenObject requester;
} HaylenGpuDeviceFactoryNamedRequester;

// The id of the type of `HaylenGpuDeviceFactoryNamedRequester`, the hash of `haylen.gpu.DeviceFactory.NamedRequester`.
static const uint64_t HAYLEN_GPU_DEVICE_FACTORY_NAMED_REQUESTER_TYPE = 0xAED603718B1014D1ULL;

// How a device starts.
typedef struct HaylenGpuDeviceFactoryOptions {
    HaylenStruct header;
    bool offscreen;
    bool validation;
    uint32_t adapter;
    bool extendedRange;
    bool displayP3;
    bool xrCompatible;
    HaylenString pipelineFolder;
    HaylenString pipelineBuild;
    const HaylenGpuDeviceFactoryNamedRequester* requesters;
    size_t requestersCount;
} HaylenGpuDeviceFactoryOptions;

// The id of the type of `HaylenGpuDeviceFactoryOptions`, the hash of `haylen.gpu.DeviceFactory.Options`.
static const uint64_t HAYLEN_GPU_DEVICE_FACTORY_OPTIONS_TYPE = 0x0B0FC3413EA1724AULL;

// The native object of an image and the state it rests in between the calls of the device.
typedef struct HaylenGpuNativeInteropImage {
    HaylenStruct header;
    uint64_t handle;
    uint32_t format;
    uint32_t state;
} HaylenGpuNativeInteropImage;

// The id of the type of `HaylenGpuNativeInteropImage`, the hash of `haylen.gpu.NativeInterop.Image`.
static const uint64_t HAYLEN_GPU_NATIVE_INTEROP_IMAGE_TYPE = 0xCFA90366F7A9992DULL;

// The native object of a buffer, where the buffer starts in it and the state it holds.
typedef struct HaylenGpuNativeInteropBuffer {
    HaylenStruct header;
    uint64_t handle;
    uint64_t offset;
    uint32_t state;
} HaylenGpuNativeInteropBuffer;

// The id of the type of `HaylenGpuNativeInteropBuffer`, the hash of `haylen.gpu.NativeInterop.Buffer`.
static const uint64_t HAYLEN_GPU_NATIVE_INTEROP_BUFFER_TYPE = 0xADE1C9F6091840EAULL;

// An image or a buffer that a native scope uses, with the state that the scope asks for it as it begins or leaves it in as it ends.
typedef struct HaylenGpuNativeInteropUse {
    HaylenStruct header;
    uint64_t image;
    uint64_t buffer;
    uint32_t state;
} HaylenGpuNativeInteropUse;

// The id of the type of `HaylenGpuNativeInteropUse`, the hash of `haylen.gpu.NativeInterop.Use`.
static const uint64_t HAYLEN_GPU_NATIVE_INTEROP_USE_TYPE = 0x55E6CEA428FE3513ULL;

// What a native scope hands the plugin. Every field is 0 where the frame records nothing, such as on a lost device or in a pass into a window that shows nothing, where the plugin records nothing either.
typedef struct HaylenGpuNativeInteropScope {
    HaylenStruct header;
    uint64_t commands;
    uint64_t encoder;
    uint64_t target;
    uint32_t colorFormat;
    uint32_t depthFormat;
    uint32_t samples;
} HaylenGpuNativeInteropScope;

// The id of the type of `HaylenGpuNativeInteropScope`, the hash of `haylen.gpu.NativeInterop.Scope`.
static const uint64_t HAYLEN_GPU_NATIVE_INTEROP_SCOPE_TYPE = 0x2AA9E9DD9FBE19B4ULL;

// A graphics API that has a device.
typedef struct HaylenGpuDevicesApiEntry {
    HaylenStruct header;
    uint32_t api;
} HaylenGpuDevicesApiEntry;

// The id of the type of `HaylenGpuDevicesApiEntry`, the hash of `haylen.gpu.Devices.ApiEntry`.
static const uint64_t HAYLEN_GPU_DEVICES_API_ENTRY_TYPE = 0x1627FD34AB8C28F5ULL;

// Asks the GPU device for what its plugin needs before the device starts, such as the extensions of Vulkan that an upscaler records with, the adapter that an XR runtime composes on or a library that hooks the graphics API, and hears how the device started. The platform asks it before it creates the device of each graphics API that it tries, on the frame thread, and a plugin may load what it needs then, since its request runs right before the device. The engine lets the requester go once with `release`, and no call reaches it after that.
typedef struct HaylenGpuDeviceRequesterTable {
    // Answers what the requester asks of the device of a graphics API, writing the items of its request into the sink.
    HaylenResult (*request)(void* self, uint32_t api, HaylenSink items, HaylenGpuDeviceRequesterRequest* result, HaylenError* error);
    // Tells the requester how the device of a graphics API that it asked something of started.
    HaylenResult (*answer)(void* self, uint32_t api, uint32_t outcome, HaylenString reason, HaylenError* error);
    // Makes the Vulkan instance of the device, for a request that makes the objects of Vulkan.
    HaylenResult (*createVulkanInstance)(void* self, const HaylenGpuDeviceRequesterVulkanInstanceOptions* options, HaylenGpuDeviceRequesterMade* result, HaylenError* error);
    // Names the GPU that the Vulkan device draws with, for a request that makes the objects of Vulkan.
    HaylenResult (*getVulkanPhysicalDevice)(void* self, uint64_t instance, uint64_t* result, HaylenError* error);
    // Makes the Vulkan device, for a request that makes the objects of Vulkan.
    HaylenResult (*createVulkanDevice)(void* self, const HaylenGpuDeviceRequesterVulkanDeviceOptions* options, HaylenGpuDeviceRequesterMade* result, HaylenError* error);
    // Lets the requester go once it was removed and no device starts with its request anymore.
    void (*release)(void* self);
} HaylenGpuDeviceRequesterTable;

// A GPU device: the buffers, images, samplers, programs and pipelines that the renderers of the engine make, and the passes, draws and dispatches they record, with no type of the graphics API behind it. The engine draws every frame through one of them, so a plugin that makes one draws the whole engine through a graphics API or a driver of its own, and one that wraps the device under it changes a call and forwards the rest. Every function runs on the frame thread, and a call that breaks the rules of the device fails with `invalid`, or with `stale` for an object that is gone. The structs and bytes that a call receives last for the call alone.
typedef struct HaylenGpuGraphicsDeviceTable {
    // Returns the graphics API that the device draws through.
    uint32_t (*getApi)(void* self);
    // Returns the shader language that the device runs.
    uint32_t (*getLanguage)(void* self);
    // Returns what the device can do, which stays the same while it lives.
    void (*getCapabilities)(void* self, HaylenGpuDeviceCapabilities* result);
    // Returns what the device does with a pixel format, which stays the same while it lives.
    void (*getFormatSupport)(void* self, uint32_t format, HaylenGpuGraphicsDeviceFormatSupport* result);
    // Returns the objects of the graphics API that the device draws with.
    void (*getNativeHandles)(void* self, HaylenGpuNativeHandles* result);
    // Returns the object of the graphics API behind an image, as `getImage` of `haylen.gpu.NativeInterop` does. Fails with `stale` for an image that the device does not have.
    HaylenResult (*getNativeImage)(void* self, HaylenHandle image, HaylenGpuNativeInteropImage* result, HaylenError* error);
    // Returns the object of the graphics API behind a buffer, as `getBuffer` of `haylen.gpu.NativeInterop` does. Fails with `stale` for a buffer that the device does not have.
    HaylenResult (*getNativeBuffer)(void* self, HaylenHandle buffer, HaylenGpuNativeInteropBuffer* result, HaylenError* error);
    // Begins a native scope, as `beginScope` of `haylen.gpu.NativeInterop` describes. Until its end every call that records breaks the rules of the device. Fails with `stale` for an image or a buffer that the device does not have and with `invalid` for a scope that breaks the rules of native scopes.
    HaylenResult (*beginNativeScope)(void* self, const HaylenGpuNativeInteropUse* uses, size_t usesCount, HaylenGpuNativeInteropScope* result, HaylenError* error);
    // Ends the native scope. Fails with `stale` and `invalid` as `beginNativeScope` does.
    HaylenResult (*endNativeScope)(void* self, const HaylenGpuNativeInteropUse* left, size_t leftCount, HaylenError* error);
    // Returns the name of the GPU as its graphics API reports it, or an empty text.
    HaylenResult (*getAdapterName)(void* self, HaylenString* result, HaylenError* error);
    // Returns the time of the last frame that the GPU finished, on a device with `gpuTiming`.
    void (*getFrameTime)(void* self, HaylenGpuGraphicsDeviceFrameTime* result);
    // Measures the passes of the frames that begin from now on, or stops, on a device with `passTiming`, while every other device ignores it.
    HaylenResult (*setPassTiming)(void* self, bool enabled, HaylenError* error);
    // Writes the times of the passes of the last frame that the GPU finished, in the order they ran, without waiting.
    void (*readPassTimes)(void* self, HaylenSink times);
    // Returns the seconds from the moment the platform read the input of the last frame that the window showed until the display showed it, where the graphics API reports it.
    double (*getInputAge)(void* self);
    // Writes how many objects of each kind exist.
    HaylenResult (*readPools)(void* self, HaylenSink pools, HaylenError* error);
    // Returns the bytes of memory that the device holds for later beyond what its objects take, which `trim` gives back. A device whose allocator cannot tell them apart may count the free room of memory blocks that hold objects too, which stays after a trim.
    uint64_t (*getSpareBytes)(void* self);
    // Whether the device stopped working, such as after a reset of the GPU, after which the platform makes a new one that takes over its objects. A lost device records nothing, a read answers a copy that fails as it is polled, every pipeline reads as `ready`, and each object that it is asked to make takes a handle of its own, under which the new device makes it.
    bool (*isLost)(void* self);
    // Makes a buffer.
    HaylenResult (*makeBuffer)(void* self, const HaylenGpuGraphicsDeviceBufferOptions* options, HaylenHandle* result, HaylenError* error);
    // Makes an image.
    HaylenResult (*makeImage)(void* self, const HaylenGpuGraphicsDeviceImageOptions* options, HaylenHandle* result, HaylenError* error);
    // Makes a sampler.
    HaylenResult (*makeSampler)(void* self, const HaylenGpuGraphicsDeviceSamplerOptions* options, HaylenHandle* result, HaylenError* error);
    // Makes a program.
    HaylenResult (*makeProgram)(void* self, const HaylenGpuGraphicsDeviceProgramOptions* options, HaylenHandle* result, HaylenError* error);
    // Makes a pipeline of draws.
    HaylenResult (*makePipeline)(void* self, const HaylenGpuGraphicsDevicePipelineOptions* options, HaylenHandle* result, HaylenError* error);
    // Makes a pipeline of dispatches, on a device with `compute`.
    HaylenResult (*makeComputePipeline)(void* self, const HaylenGpuGraphicsDeviceComputePipelineOptions* options, HaylenHandle* result, HaylenError* error);
    // Makes a view of an image, on a device with `imageViews`. Destroying the image destroys its views with it.
    HaylenResult (*makeView)(void* self, const HaylenGpuGraphicsDeviceViewOptions* options, HaylenHandle* result, HaylenError* error);
    // Makes an image over an image that something outside the device owns, on a device with `externalImages`, and for a framebuffer with `externalFramebuffers`. Destroying it leaves the image of its owner as it was.
    HaylenResult (*importImage)(void* self, const HaylenGpuGraphicsDeviceExternalImage* image, HaylenHandle* result, HaylenError* error);
    // Makes a texture of one mip level over a frame of a buffer of the platform, whose kind and format the capabilities `frameImports` and `frameFormats` hold. The device releases the frame once on the frame thread, also every frame that it still holds as it goes, a lost one too.
    HaylenResult (*importFrame)(void* self, const HaylenGpuGraphicsDeviceExternalFrame* frame, HaylenHandle* result, HaylenError* error);
    // Starts compiling the stages of a program that `makeProgram` makes later, where the graphics API compiles them apart. The device copies what it needs from the options before the call returns.
    HaylenResult (*prepareProgram)(void* self, const HaylenGpuGraphicsDeviceProgramOptions* program, HaylenObject queue, HaylenObject* result, HaylenError* error);
    // Returns how far the device came with a pipeline, which a pass applies only once it is `ready`.
    HaylenResult (*getPipelineState)(void* self, HaylenHandle pipeline, uint32_t* result, HaylenError* error);
    // Returns how many pipelines the device made since it started.
    void (*getPipelineCounts)(void* self, HaylenGpuGraphicsDevicePipelineCounts* result);
    // Writes what the driver compiled since the last call into the files that the options of the device name, on the queue, from which the next run of the app takes it.
    HaylenResult (*keepPipelines)(void* self, HaylenObject queue, HaylenError* error);
    // Returns how the device would lay out a sparse image of the options, whose pool counts for nothing.
    HaylenResult (*getTileLayout)(void* self, const HaylenGpuGraphicsDeviceImageOptions* options, HaylenGpuGraphicsDeviceTileLayout* result, HaylenError* error);
    // Makes the memory that sparse images share, on a device with `sparseImages`.
    HaylenResult (*makeTilePool)(void* self, const HaylenGpuGraphicsDeviceTilePoolOptions* options, HaylenHandle* result, HaylenError* error);
    // Makes a set of occlusion queries, on a device with `occlusionQueries`.
    HaylenResult (*makeQuerySet)(void* self, const HaylenGpuGraphicsDeviceQuerySetOptions* options, HaylenHandle* result, HaylenError* error);
    // Returns whether any sample of the draws of a query passed the depth and stencil tests in the last frame that ran it and that the GPU finished, without waiting.
    HaylenResult (*getOcclusion)(void* self, HaylenHandle queries, int32_t index, uint32_t* result, HaylenError* error);
    // Starts the handles of a device that replaces a lost one past those of the devices lost before it, before it makes any object, so a handle that anything still keeps from them names nothing here, while an object made with the `kept` of its options takes that handle again.
    void (*continueHandles)(void* self, uint32_t losses, uint64_t slots);
    // Returns the largest number of a slot that a handle of the device names.
    uint64_t (*getLastSlot)(void* self);
    // Destroys a buffer once the frames in flight that use it finished on the GPU.
    void (*destroyBuffer)(void* self, HaylenHandle buffer);
    // Destroys an image or a view once the frames in flight that use it finished on the GPU.
    void (*destroyImage)(void* self, HaylenHandle image);
    // Destroys a sampler once the frames in flight that use it finished on the GPU.
    void (*destroySampler)(void* self, HaylenHandle sampler);
    // Destroys a program once the frames in flight that use it finished on the GPU, while its pipelines go on drawing.
    void (*destroyProgram)(void* self, HaylenHandle program);
    // Destroys a pipeline once the frames in flight that use it finished on the GPU.
    void (*destroyPipeline)(void* self, HaylenHandle pipeline);
    // Destroys a bundle once the frames in flight that use it finished on the GPU.
    void (*destroyBundle)(void* self, HaylenHandle bundle);
    // Destroys a set of queries once the frames in flight that use it finished on the GPU.
    void (*destroyQuerySet)(void* self, HaylenHandle queries);
    // Lets go of a tile pool, whose memory stays until the last image that takes tiles of it is destroyed.
    void (*destroyTilePool)(void* self, HaylenHandle pool);
    // Writes data into a buffer that is not immutable, outside a pass.
    HaylenResult (*writeBuffer)(void* self, HaylenHandle buffer, uint64_t offset, HaylenBytes data, HaylenError* error);
    // Copies bytes from a copy source into a copy destination, outside a pass.
    HaylenResult (*copyBuffer)(void* self, HaylenHandle source, uint64_t sourceOffset, HaylenHandle destination, uint64_t destinationOffset, uint64_t size, HaylenError* error);
    // Copies the blocks of a whole mip level and layer from a storage buffer that is a copy source into a dynamic image of a block compressed format with `blockCopies` or into a shading rate image, outside a pass, at any moment on the device of the app too. Every row takes the bytes of its blocks rounded up to a multiple of 256.
    HaylenResult (*copyBlocks)(void* self, HaylenHandle source, uint64_t offset, HaylenHandle destination, int32_t mipLevel, int32_t layer, HaylenError* error);
    // Gives tiles of sparse images memory of their pools and takes it back, in the order of the list, before the `writeImages` and the first pass of the frame. The frames before it read the tiles that they were recorded with. A tile that takes memory holds no pixels until they are written, and a draw that samples a tile without memory reads values that no graphics API agrees on.
    HaylenResult (*bindTiles)(void* self, const HaylenGpuGraphicsDeviceTileBinding* bindings, size_t bindingsCount, HaylenError* error);
    // Replaces the pixels of regions of dynamic images and of bound tiles of sparse images, whole tiles at a time, every image of a frame in one call before its first pass and its first `generateMipmaps`. No two writes reach the same pixel, so they run in any order. On the device of the app, every write waits for that call of the engine: a plugin writes into the dynamic images that it made at any moment until the frame wrote its images, as often as it likes, the later write keeps the pixels where two reach the same ones, and from then to the end of the frame the call fails with `invalid`.
    HaylenResult (*writeImages)(void* self, const HaylenGpuGraphicsDeviceImageWrite* writes, size_t writesCount, HaylenError* error);
    // Fills every smaller mip level of an image from its first level, outside a pass. On the device of the app, only once the frame wrote its images, as `beginPass`.
    HaylenResult (*generateMipmaps)(void* self, HaylenHandle image, HaylenError* error);
    // Begins a pass, with a viewport and a scissor over its attachments, a stencil reference of 0 and a transparent blend color. On the device of the app, passes begin only once the frame wrote its images, in an entry of a frame source, a step of the render graph, a pass or an effect, and before that the call fails with `invalid`.
    HaylenResult (*beginPass)(void* self, const HaylenGpuGraphicsDevicePassOptions* options, HaylenError* error);
    // Returns the quarter turns by which the draws of the pass turn their positions in clip space, which only a swapchain pass on a turned display has, while the device turns their viewports and scissors itself.
    int32_t (*getPassTurns)(void* self);
    // Sets the viewport of the draws after it.
    HaylenResult (*applyViewport)(void* self, HaylenRect pixels, HaylenError* error);
    // Sets the scissor of the draws after it.
    HaylenResult (*applyScissor)(void* self, HaylenRect pixels, HaylenError* error);
    // Sets the pipeline of the draws after it, which is `ready`.
    HaylenResult (*applyPipeline)(void* self, HaylenHandle pipeline, HaylenError* error);
    // Sets what the draws after it read.
    HaylenResult (*applyBindings)(void* self, const HaylenGpuGraphicsDeviceBindings* bindings, HaylenError* error);
    // Gives a uniform block of the pipeline its bytes for the draws after it.
    HaylenResult (*applyUniforms)(void* self, int32_t slot, HaylenBytes data, HaylenError* error);
    // Sets the reference of the stencil test of the draws after it.
    HaylenResult (*applyStencilReference)(void* self, uint32_t value, HaylenError* error);
    // Sets the blend color of the draws after it.
    HaylenResult (*applyBlendColor)(void* self, HaylenColor value, HaylenError* error);
    // Draws vertices, or indices with a pipeline that has them.
    HaylenResult (*draw)(void* self, int32_t first, int32_t count, int32_t instances, HaylenError* error);
    // Draws the records of a buffer, on a device with `indirectBuffers`.
    HaylenResult (*drawIndirect)(void* self, const HaylenGpuGraphicsDeviceIndirectDraws* draws, HaylenError* error);
    // Ends the pass.
    HaylenResult (*endPass)(void* self, HaylenError* error);
    // Runs a query of the set of the pass over the draws until its end. Queries never nest.
    HaylenResult (*beginOcclusionQuery)(void* self, int32_t index, HaylenError* error);
    // Ends the query.
    HaylenResult (*endOcclusionQuery)(void* self, HaylenError* error);
    // Begins to record a bundle outside a pass, which takes `applyPipeline`, `applyBindings`, `draw` and `drawIndirect` alone and which passes of later frames run with one call.
    HaylenResult (*beginBundle)(void* self, const HaylenGpuGraphicsDeviceBundleOptions* options, HaylenError* error);
    // Ends the bundle.
    HaylenResult (*endBundle)(void* self, HaylenHandle* result, HaylenError* error);
    // Runs a bundle in the pass that is open, which it leaves without a pipeline and without bindings.
    HaylenResult (*runBundle)(void* self, HaylenHandle bundle, HaylenError* error);
    // Begins a pass of dispatches between the passes of draws, on a device with `compute`. On the device of the app, only once the frame wrote its images, as `beginPass`.
    HaylenResult (*beginComputePass)(void* self, HaylenString label, HaylenError* error);
    // Sets the pipeline of the dispatches after it.
    HaylenResult (*applyComputePipeline)(void* self, HaylenHandle pipeline, HaylenError* error);
    // Sets what the dispatches after it read and write.
    HaylenResult (*applyComputeBindings)(void* self, const HaylenGpuGraphicsDeviceBindings* bindings, HaylenError* error);
    // Runs the compute program in workgroups.
    HaylenResult (*dispatch)(void* self, int32_t x, int32_t y, int32_t z, HaylenError* error);
    // Runs the compute program in the workgroups that a buffer names.
    HaylenResult (*dispatchIndirect)(void* self, HaylenHandle buffer, uint64_t offset, HaylenError* error);
    // Ends the pass of dispatches.
    HaylenResult (*endComputePass)(void* self, HaylenError* error);
    // Names the commands until the matching pop in the captures and traces of GPU debuggers.
    HaylenResult (*pushDebugGroup)(void* self, HaylenString name, HaylenError* error);
    // Ends the last group.
    HaylenResult (*popDebugGroup)(void* self, HaylenError* error);
    // Submits the passes of the frame and presents the swapchain of every surface that a pass drew into.
    HaylenResult (*commit)(void* self, HaylenError* error);
    // Presents the swapchains of the frame that records in one transaction with the changes of the window in the same frame, where the graphics API or the platform offers it. A device without such a transaction presents as always.
    HaylenResult (*presentWithWindow)(void* self, HaylenError* error);
    // Waits until every surface that the frames since the last wait presented can take another frame, which the platform calls between frames before it reads the input of the next one.
    HaylenResult (*waitForDisplay)(void* self, HaylenError* error);
    // Whether the GPU can take another frame without the device waiting for its frames in flight, which a device that waits by itself always answers with `true`.
    bool (*canTakeFrame)(void* self);
    // Paces the frames of the window where the graphics API does so itself, such as through a display link, by calling `play` of the pacer whenever the window can take another frame.
    HaylenResult (*paceWindow)(void* self, int32_t framesPerSecond, HaylenObject pacer, bool* result, HaylenError* error);
    // Gives back to the system the memory that the device holds for later, outside a pass and without waiting for the GPU.
    HaylenResult (*trim)(void* self, HaylenError* error);
    // Makes the swapchain of a surface follow a new size from the next frame, outside a pass. A surface that loses its pixels without a new size, such as a window that the person minimized, needs no call: a pass into it draws nothing and fails nothing meanwhile, and the device finds the pixels again by itself once they are back.
    HaylenResult (*resizeSurface)(void* self, int32_t surface, const HaylenGpuGraphicsDeviceSize* size, HaylenError* error);
    // Makes the swapchains of the window and of every surface beyond it wait for the refresh of their display before they show a frame, or show it without the wait, from the next frame. A surface that comes later follows the `vsync` of its `Surface`.
    HaylenResult (*setVsync)(void* self, bool value, HaylenError* error);
    // Lets go of the window while the platform has none, such as an app of Android in the background, keeping every object.
    HaylenResult (*detachSurface)(void* self, HaylenError* error);
    // Takes the new window after `detachSurface`. A device of OpenGL, OpenGL ES or WebGL2 keeps its objects in the context of the first window, so the new one names the same context.
    HaylenResult (*attachSurface)(void* self, const HaylenGpuGraphicsDeviceSurface* surface, HaylenError* error);
    // Makes a swapchain on a surface beyond the window, such as a window on another display, with the formats and samples of the swapchain of the window.
    HaylenResult (*addSurface)(void* self, const HaylenGpuGraphicsDeviceSurface* surface, int32_t* result, HaylenError* error);
    // Lets go of a surface that `addSurface` made.
    HaylenResult (*removeSurface)(void* self, int32_t surface, HaylenError* error);
    // Starts copying a region of the first mip level and layer of a render target, from its top row and its first column, after the frame that renders it was committed.
    HaylenResult (*readImage)(void* self, HaylenHandle image, int32_t width, int32_t height, uint32_t layout, HaylenObject* result, HaylenError* error);
    // Starts copying a range of a buffer that is a copy source, outside a pass and after the frame that wrote it was committed.
    HaylenResult (*readBuffer)(void* self, HaylenHandle buffer, uint64_t offset, uint64_t size, HaylenObject* result, HaylenError* error);
    // Returns the tool that captures the frames of the device, which the process loads before the device exists.
    HaylenResult (*getCaptureSupport)(void* self, HaylenGpuGraphicsDeviceCaptureSupport* result, HaylenError* error);
    // Returns the range of the swapchains of the device.
    HaylenResult (*getDynamicRange)(void* self, HaylenGpuGraphicsDeviceDynamicRange* result, HaylenError* error);
    // Returns the colors of the swapchains of the device.
    HaylenResult (*getGamut)(void* self, HaylenGpuGraphicsDeviceGamut* result, HaylenError* error);
    // Starts recording every command of the device into a capture of its capture tool, between frames.
    HaylenResult (*beginCapture)(void* self, HaylenString path, HaylenError* error);
    // Ends the capture after the commit of the last frame that it records.
    HaylenResult (*endCapture)(void* self, HaylenString* result, HaylenError* error);
    // Ends the device with every object that it made. The device that `haylen.gpu.Device` hands out belongs to the engine, so its `release` does nothing.
    void (*release)(void* self);
} HaylenGpuGraphicsDeviceTable;

// A queue of the engine that runs work on its workers, one at a time in the order it was posted, on which a GPU device compiles and writes files. A queue that a call hands over lasts for that call and one of `haylen.gpu.Device` while that service runs, while the works that were posted go on after it, and a device of the engine takes the queues of the engine alone.
typedef struct HaylenGpuGraphicsQueueTable {
    // Runs a work once every work posted before it finished. The queue releases the work after it ran, on the thread that ran it, and a failure of the work reaches the app as an error of the engine.
    HaylenResult (*post)(void* self, HaylenCallback work, HaylenError* error);
} HaylenGpuGraphicsQueueTable;

// How far a GPU device came with the stages of a program that `prepareProgram` started.
typedef struct HaylenGpuGraphicsPreparationTable {
    // Whether making the program waits for no stage any more, also when one of them failed, whose reason `makeProgram` then gives.
    bool (*isDone)(void* self);
    // Lets go of the preparation, whose compilation goes on.
    void (*release)(void* self);
} HaylenGpuGraphicsPreparationTable;

// A copy of an image or a buffer to memory that the processor reads.
typedef struct HaylenGpuGraphicsReadbackTable {
    // Returns the copy once the GPU finished it, without waiting, which the caller asks no more after that. A copy that the GPU never finishes, as on a lost device, fails with `failed` once, and one that outlives its device returns what had finished by then or fails the same way.
    HaylenResult (*poll)(void* self, HaylenGpuGraphicsReadbackCopy* result, HaylenError* error);
    // Lets go of the copy, also before the GPU finished it.
    void (*release)(void* self);
} HaylenGpuGraphicsReadbackTable;

// Plays the frames of a window that its GPU device paces.
typedef struct HaylenGpuGraphicsPacerTable {
    // Plays a frame, which the device asks for whenever the window can take one.
    HaylenResult (*play)(void* self, HaylenError* error);
    // Lets go of the pacer, which plays no frame any more.
    void (*release)(void* self);
} HaylenGpuGraphicsPacerTable;

// The context of OpenGL, OpenGL ES or WebGL2 that the platform makes with a window, since the pixel format of such a window is chosen before it opens.
typedef struct HaylenGpuGlContextTable {
    // Makes the context current on the frame thread.
    HaylenResult (*makeCurrent)(void* self, HaylenError* error);
    // Shows what was drawn into the window.
    HaylenResult (*swapBuffers)(void* self, HaylenError* error);
    // Sets how many refreshes of the display each frame waits for.
    HaylenResult (*setSwapInterval)(void* self, int32_t value, HaylenError* error);
    // Returns the address of a function of the graphics API.
    HaylenResult (*getProcAddress)(void* self, HaylenString name, uint64_t* result, HaylenError* error);
    // Returns how many losses of the context the platform heard of, by which a device tells whether its objects are gone.
    int32_t (*getLossCount)(void* self);
    // Shows the colors of the drawables of the context as encoded colors of Display P3 from the next frame.
    HaylenResult (*showDisplayP3)(void* self, HaylenString* result, HaylenError* error);
    // Returns the handles of the window system of the context, with the fields of the graphics APIs left empty.
    HaylenResult (*getNativeHandles)(void* self, HaylenGpuNativeHandles* result, HaylenError* error);
} HaylenGpuGlContextTable;

// The transactions of a window that the platform hands a device whose swapchain joins none, such as the swapchain of Vulkan on Android. A frame that presents with the window draws into a buffer of the device, which the platform shows over the surface in the transaction that moves the native views of the frame, and the next frame that presents through the swapchain hides it again.
typedef struct HaylenGpuWindowTransactionsTable {
    // Whether the window takes frames now.
    HaylenResult (*isAvailable)(void* self, bool* result, HaylenError* error);
    // Sets the listener of the buffers.
    void (*listen)(void* self, HaylenObject listener);
    // Whether the window showed the last frame that it took, so another one may follow.
    bool (*isCommitted)(void* self);
    // Shows the frame with the native views of the frame that records.
    HaylenResult (*present)(void* self, const HaylenGpuWindowTransactionsFrame* frame, HaylenError* error);
    // Readies the next frame of the swapchain, which hides the frame that the window shows over it.
    HaylenResult (*preparePlainPresent)(void* self, bool* result, HaylenError* error);
} HaylenGpuWindowTransactionsTable;

// Hears what a window did with the buffers of its transactions, from any thread.
typedef struct HaylenGpuWindowTransactionsListenerTable {
    // The window no longer shows a buffer once a fence signals.
    void (*released)(void* self, uint32_t id, int32_t fence);
    // The window showed the last frame that it took.
    void (*committed)(void* self);
} HaylenGpuWindowTransactionsListenerTable;

// Makes the GPU devices of one graphics API, which a plugin adds to `haylen.gpu.Devices`: a device of an API that the build lacks, one that replaces the built-in device of its API or one that wraps the device under it, which `createUnder` makes.
typedef struct HaylenGpuDeviceFactoryTable {
    // Starts what the device needs before `create`, such as an adapter that arrives in a later turn of the event loop. The platform calls it before it opens the window and in every frame until it answers `true`.
    HaylenResult (*prepare)(void* self, const HaylenGpuDeviceFactoryOptions* options, bool* result, HaylenError* error);
    // Makes a device. A failure makes the platform try the next graphics API of the order of the app and log the sentence.
    HaylenResult (*create)(void* self, const HaylenGpuGraphicsDeviceSurface* surface, const HaylenGpuDeviceFactoryOptions* options, HaylenObject* result, HaylenError* error);
    // Lets go of the factory, whose devices live on until each is released.
    void (*release)(void* self);
} HaylenGpuDeviceFactoryTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenGpuDeviceTable`.
static const char HAYLEN_GPU_DEVICE_SERVICE[] = "haylen.gpu.Device";

// The GPU device that draws every frame of the app, as the plugin `haylen.graphics` started it. A device that the engine replaces after a loss keeps its graphics API, so what this service answers stays the same while the app runs.
typedef struct HaylenGpuDeviceTable {
    // Returns the graphics API that the device draws through.
    uint32_t (*getApi)(void* self);
    // Returns the shader language that the device runs, whose code of a shader package it reads.
    uint32_t (*getLanguage)(void* self);
    // Returns what the device can do.
    void (*getCapabilities)(void* self, HaylenGpuDeviceCapabilities* result);
    // Returns the tool that captures the frames of the device, or `none` with the sentence that says what is missing in the message of the error `unsupported`.
    HaylenResult (*getCaptureTool)(void* self, uint32_t* result, HaylenError* error);
    // Returns the device itself, by which a plugin makes buffers, images, programs and pipelines and records passes, draws and dispatches in the frames of the app, such as inside the calls of a frame source. The object stays the same and valid while the plugin `haylen.graphics` runs and reaches the device that draws the app at each call, also once another one replaced a lost one. What the plugin made does not come back by itself, so the plugin makes it again when it hears `GraphicsRestored`, and an app whose new device has another graphics API or other capabilities starts again with its plugins. The frame and the window belong to the engine, so `commit`, `presentWithWindow`, `waitForDisplay`, `paceWindow`, `attachSurface`, `detachSurface` and the changes of a surface that the plugin did not add fail with `failed`, while `release` and `continueHandles` do nothing, since the device belongs to the engine.
    HaylenResult (*getGraphicsDevice)(void* self, HaylenObject* result, HaylenError* error);
    // Returns the queue of the engine that compiles the stages of programs, for `prepareProgram` of the device.
    HaylenResult (*getPreparationQueue)(void* self, HaylenObject* result, HaylenError* error);
    // Returns the queue of the engine that compiles pipelines, which a pipeline names in its options to compile in the background while the frames go on.
    HaylenResult (*getPipelineQueue)(void* self, HaylenObject* result, HaylenError* error);
} HaylenGpuDeviceTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenGpuNativeInteropTable`.
static const char HAYLEN_GPU_NATIVE_INTEROP_SERVICE[] = "haylen.gpu.NativeInterop";

// The objects of the graphics API behind the GPU device and its images and buffers, and the native scopes that hand a plugin the commands of the frame, so a plugin records commands of the graphics API itself, such as an SDK that scales the image of a frame, a runtime of XR or the draws of a middleware of interfaces. An image or a buffer is named by the id that the services of the engine hand plugins with it. A scope between passes moves each image and buffer that it uses into the state of the graphics API that it asks for and takes back the states that the plugin leaves them in, while a scope inside a pass, such as the pass that the composer hands a frame source in `composite`, uses none and keeps the attachments of the pass. The states are a `VkImageLayout` on Vulkan and a `D3D12_RESOURCE_STATES` on Direct3D 12, and every other graphics API ignores them.
typedef struct HaylenGpuNativeInteropTable {
    // Returns the objects of the graphics API that the device draws with, which stay the same while the device lives.
    void (*getHandles)(void* self, HaylenGpuNativeHandles* result);
    // Returns the native object of an image, its format and the state it rests in.
    HaylenResult (*getImage)(void* self, uint64_t image, HaylenGpuNativeInteropImage* result, HaylenError* error);
    // Returns the native object of a buffer, where the buffer starts in it and the state it holds, which changes as the frame records.
    HaylenResult (*getBuffer)(void* self, uint64_t buffer, HaylenGpuNativeInteropBuffer* result, HaylenError* error);
    // Begins a native scope between the passes of the frame or inside the pass that is open. Between passes the device first ends what it records and makes every write of the frame visible to the scope, and moves each use into the state it asks for. Until `endScope`, every call of the engine that records, such as a pass, a draw or a copy, breaks the rules of the device. It fails with `invalid` for a scope inside a scope, a bundle or a compute pass, for uses inside a pass and for an image or a buffer that `uses` names twice or that names neither or both, and with `stale` for an image or a buffer that is gone.
    HaylenResult (*beginScope)(void* self, const HaylenGpuNativeInteropUse* uses, size_t usesCount, HaylenGpuNativeInteropScope* result, HaylenError* error);
    // Ends the native scope, makes every write of the scope visible to what follows and returns each use to the state it rests in. A pass then goes on as it began, with the viewport and the scissor over its attachments, the default stencil reference and blend color and no pipeline or bindings. It fails with `invalid` without a scope, for an end that leaves out a use of the scope or names one that the scope did not use, and with validation on Direct3D 12 for a state that the debug layer finds a resource not in.
    HaylenResult (*endScope)(void* self, const HaylenGpuNativeInteropUse* left, size_t leftCount, HaylenError* error);
} HaylenGpuNativeInteropTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenGpuDeviceRequestsTable`.
static const char HAYLEN_GPU_DEVICE_REQUESTS_SERVICE[] = "haylen.gpu.DeviceRequests";

// The requesters that plugins of the process add, which the platform asks in the order they were added before it creates the GPU device of each graphics API that it tries, the stage of the creation of the device: a requester asks for extensions, features, layers, the adapter, a library that loads first or makes the objects of Vulkan itself, and a required request that a graphics API cannot meet makes the platform try the next API of the order of the app.
typedef struct HaylenGpuDeviceRequestsTable {
    // Adds a requester after the requesters added before it, under an owner whose end removes it.
    HaylenResult (*add)(void* self, HaylenObject requester, HaylenString name, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a requester, so the devices that start from then on no longer ask it.
    HaylenResult (*remove)(void* self, HaylenHandle requester, HaylenError* error);
} HaylenGpuDeviceRequestsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenGpuDevicesTable`.
static const char HAYLEN_GPU_DEVICES_SERVICE[] = "haylen.gpu.Devices";

// The devices of every graphics API, which the platform tries in the order of the app when it opens its window. The devices of the build lie under every factory that plugins of the process add, and the factory added last answers for its API while its owner lasts. A device that is lost is replaced through the same factory, on which the app goes on with its objects.
typedef struct HaylenGpuDevicesTable {
    // Adds a factory of the devices of a graphics API over the factories that the API had, under an owner whose end removes it. The devices that start from then on come from it.
    HaylenResult (*add)(void* self, uint32_t api, HaylenObject factory, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a factory, while the devices that it made live on until each is released.
    HaylenResult (*remove)(void* self, HaylenHandle factory, HaylenError* error);
    // Writes the graphics APIs that have a device, in the order the platforms prefer.
    HaylenResult (*listApis)(void* self, HaylenSink apis, HaylenError* error);
    // Prepares the device of the factory under another one, which the `prepare` of a factory that wraps it calls.
    HaylenResult (*prepareUnder)(void* self, HaylenHandle factory, const HaylenGpuDeviceFactoryOptions* options, bool* result, HaylenError* error);
    // Makes the device of the factory under another one, which the `create` of a factory that wraps it calls. Fails with `failed` when no device lies under it or the device cannot start.
    HaylenResult (*createUnder)(void* self, HaylenHandle factory, const HaylenGpuGraphicsDeviceSurface* surface, const HaylenGpuDeviceFactoryOptions* options, HaylenObject* result, HaylenError* error);
} HaylenGpuDevicesTable;

#ifdef __cplusplus
}
#endif
