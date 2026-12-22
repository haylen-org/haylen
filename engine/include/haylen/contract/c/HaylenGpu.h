// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `d181ed6fcb0cb42c168a40a4d70c7f25874f4c2302b3dc17e344834df3056600`.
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
enum HaylenGpuLanguage { HAYLEN_GPU_LANGUAGE_NONE = 0, HAYLEN_GPU_LANGUAGE_METAL_MACOS = 1, HAYLEN_GPU_LANGUAGE_METAL_IOS = 2, HAYLEN_GPU_LANGUAGE_METAL_IOS_SIMULATOR = 3, HAYLEN_GPU_LANGUAGE_HLSL5 = 4, HAYLEN_GPU_LANGUAGE_GLSL430 = 5, HAYLEN_GPU_LANGUAGE_GLSL300ES = 6, HAYLEN_GPU_LANGUAGE_GLSL310ES = 7, HAYLEN_GPU_LANGUAGE_WGSL = 8, HAYLEN_GPU_LANGUAGE_SPIRV = 9, HAYLEN_GPU_LANGUAGE_PORT = 10 };

// The tool of a graphics API that records the commands of frames into a capture file, which its debugger opens.
enum HaylenGpuCaptureTool { HAYLEN_GPU_CAPTURE_TOOL_NONE = 0, HAYLEN_GPU_CAPTURE_TOOL_METAL_FRAME_CAPTURE = 1, HAYLEN_GPU_CAPTURE_TOOL_RENDER_DOC = 2, HAYLEN_GPU_CAPTURE_TOOL_PIX = 3 };

// The window system that a context of OpenGL or OpenGL ES of a GPU device belongs to, whose handles a runtime that shares the context takes.
enum HaylenGpuWindowing { HAYLEN_GPU_WINDOWING_NONE = 0, HAYLEN_GPU_WINDOWING_WGL = 1, HAYLEN_GPU_WINDOWING_GLX = 2, HAYLEN_GPU_WINDOWING_EGL = 3 };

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
    bool gpuTiming;
    int32_t maxAnisotropy;
    float maxLodBias;
    bool borderColors;
    int32_t maxVertexStorageBuffers;
    int32_t maxFragmentStorageBuffers;
    uint64_t maxStorageBufferSize;
    bool indirectBuffers;
    bool multiDrawIndirect;
    bool indirectDrawCount;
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
    bool externalImages;
    uint64_t maxUniformBlockSize;
} HaylenGpuDeviceCapabilities;

// The id of the type of `HaylenGpuDeviceCapabilities`, the hash of `haylen.gpu.Device.Capabilities`.
static const uint64_t HAYLEN_GPU_DEVICE_CAPABILITIES_TYPE = 0xC35E0F1D9D0ECBA0ULL;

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
    // Returns the objects of the graphics API that the device draws with, which stay the same while the device lives.
    void (*getNativeHandles)(void* self, HaylenGpuNativeHandles* result);
} HaylenGpuDeviceTable;

#ifdef __cplusplus
}
#endif
