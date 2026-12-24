// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `f126953cbb0eac0d8d41d058d2830073ef84768230978e72d65297acf85171cc`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContractVersion.h"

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

// The formats of the images of the GPU device. The depth formats belong to the depth of render targets, and a device without `depth24Stencil8` gives `depth32FloatStencil8` its place. The formats of the BC, ETC2, EAC and ASTC families hold compressed blocks of pixels, which a device samples as they are and which no pass draws into. `Device.getCapabilities` tells which families a device samples.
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
enum HaylenGpuImageKind { HAYLEN_GPU_IMAGE_KIND_TEXTURE = 0, HAYLEN_GPU_IMAGE_KIND_DYNAMIC = 1, HAYLEN_GPU_IMAGE_KIND_RENDER_TARGET = 2, HAYLEN_GPU_IMAGE_KIND_DEPTH_STENCIL = 3, HAYLEN_GPU_IMAGE_KIND_STORAGE = 4, HAYLEN_GPU_IMAGE_KIND_SHADING_RATE = 5 };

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
    bool externalImages;
    uint32_t frameImports;
    uint32_t frameFormats;
    uint64_t maxUniformBlockSize;
} HaylenGpuDeviceCapabilities;

// The id of the type of `HaylenGpuDeviceCapabilities`, the hash of `haylen.gpu.Device.Capabilities`.
static const uint64_t HAYLEN_GPU_DEVICE_CAPABILITIES_TYPE = 0xC35E0F1D9D0ECBA0ULL;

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

#ifdef __cplusplus
}
#endif
