#include "TallyPlugin.h"

#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenGpu.h"

// The most graphics APIs that the plugin lays a factory over.
enum { TALLY_APIS = 16 };

// A factory of the plugin, which lies over the devices of one graphics API.
typedef struct TallyFactory {
    struct TallyState* state;
    uint32_t api;
    HaylenHandle handle;
} TallyFactory;

// What the plugin keeps for the process, which its definition points to: the services that it provides and requires, the owner of its factories, the factories and its counts.
typedef struct TallyState {
    HaylenServiceProvision provisions[1];
    HaylenServiceRequirement requirements[2];
    HaylenObject lifetimes;
    HaylenObject devices;
    HaylenOwner owner;
    TallyFactory factories[TALLY_APIS];
    size_t factoryCount;
    uint32_t alive;
    uint32_t passes;
    uint32_t commits;
} TallyState;

// A device that passes every call on to the device under it, which it releases with itself.
typedef struct TallyDevice {
    TallyState* state;
    HaylenObject under;
} TallyDevice;

static HaylenString tallyText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

static const HaylenGpuGraphicsDeviceTable* getUnder(const TallyDevice* device) {
    return (const HaylenGpuGraphicsDeviceTable*)device->under.table;
}

static uint32_t deviceGetApi(void* self) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->getApi(device->under.self);
}

static uint32_t deviceGetLanguage(void* self) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->getLanguage(device->under.self);
}

static void deviceGetCapabilities(void* self, HaylenGpuDeviceCapabilities* result) {
    const TallyDevice* device = (const TallyDevice*)self;
    getUnder(device)->getCapabilities(device->under.self, result);
}

static void deviceGetFormatSupport(void* self, uint32_t format, HaylenGpuGraphicsDeviceFormatSupport* result) {
    const TallyDevice* device = (const TallyDevice*)self;
    getUnder(device)->getFormatSupport(device->under.self, format, result);
}

static void deviceGetNativeHandles(void* self, HaylenGpuNativeHandles* result) {
    const TallyDevice* device = (const TallyDevice*)self;
    getUnder(device)->getNativeHandles(device->under.self, result);
}

static HaylenResult deviceGetNativeImage(void* self, HaylenHandle image, HaylenGpuNativeInteropImage* result, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->getNativeImage(device->under.self, image, result, error);
}

static HaylenResult deviceGetNativeBuffer(void* self, HaylenHandle buffer, HaylenGpuNativeInteropBuffer* result, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->getNativeBuffer(device->under.self, buffer, result, error);
}

static HaylenResult deviceBeginNativeScope(void* self, const HaylenGpuNativeInteropUse* uses, size_t usesCount, HaylenGpuNativeInteropScope* result, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->beginNativeScope(device->under.self, uses, usesCount, result, error);
}

static HaylenResult deviceEndNativeScope(void* self, const HaylenGpuNativeInteropUse* left, size_t leftCount, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->endNativeScope(device->under.self, left, leftCount, error);
}

static HaylenResult deviceGetAdapterName(void* self, HaylenString* result, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->getAdapterName(device->under.self, result, error);
}

static void deviceGetFrameTime(void* self, HaylenGpuGraphicsDeviceFrameTime* result) {
    const TallyDevice* device = (const TallyDevice*)self;
    getUnder(device)->getFrameTime(device->under.self, result);
}

static HaylenResult deviceSetPassTiming(void* self, bool enabled, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->setPassTiming(device->under.self, enabled, error);
}

static void deviceReadPassTimes(void* self, HaylenSink times) {
    const TallyDevice* device = (const TallyDevice*)self;
    getUnder(device)->readPassTimes(device->under.self, times);
}

static double deviceGetInputAge(void* self) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->getInputAge(device->under.self);
}

static HaylenResult deviceReadPools(void* self, HaylenSink pools, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->readPools(device->under.self, pools, error);
}

static uint64_t deviceGetSpareBytes(void* self) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->getSpareBytes(device->under.self);
}

static bool deviceIsLost(void* self) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->isLost(device->under.self);
}

static HaylenResult deviceMakeBuffer(void* self, const HaylenGpuGraphicsDeviceBufferOptions* options, HaylenHandle* result, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->makeBuffer(device->under.self, options, result, error);
}

static HaylenResult deviceMakeImage(void* self, const HaylenGpuGraphicsDeviceImageOptions* options, HaylenHandle* result, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->makeImage(device->under.self, options, result, error);
}

static HaylenResult deviceMakeSampler(void* self, const HaylenGpuGraphicsDeviceSamplerOptions* options, HaylenHandle* result, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->makeSampler(device->under.self, options, result, error);
}

static HaylenResult deviceMakeProgram(void* self, const HaylenGpuGraphicsDeviceProgramOptions* options, HaylenHandle* result, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->makeProgram(device->under.self, options, result, error);
}

static HaylenResult deviceMakePipeline(void* self, const HaylenGpuGraphicsDevicePipelineOptions* options, HaylenHandle* result, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->makePipeline(device->under.self, options, result, error);
}

static HaylenResult deviceMakeComputePipeline(void* self, const HaylenGpuGraphicsDeviceComputePipelineOptions* options, HaylenHandle* result, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->makeComputePipeline(device->under.self, options, result, error);
}

static HaylenResult deviceMakeView(void* self, const HaylenGpuGraphicsDeviceViewOptions* options, HaylenHandle* result, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->makeView(device->under.self, options, result, error);
}

static HaylenResult deviceImportImage(void* self, const HaylenGpuGraphicsDeviceExternalImage* image, HaylenHandle* result, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->importImage(device->under.self, image, result, error);
}

static HaylenResult deviceImportFrame(void* self, const HaylenGpuGraphicsDeviceExternalFrame* frame, HaylenHandle* result, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->importFrame(device->under.self, frame, result, error);
}

static HaylenResult devicePrepareProgram(void* self, const HaylenGpuGraphicsDeviceProgramOptions* program, HaylenObject queue, HaylenObject* result, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->prepareProgram(device->under.self, program, queue, result, error);
}

static HaylenResult deviceGetPipelineState(void* self, HaylenHandle pipeline, uint32_t* result, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->getPipelineState(device->under.self, pipeline, result, error);
}

static void deviceGetPipelineCounts(void* self, HaylenGpuGraphicsDevicePipelineCounts* result) {
    const TallyDevice* device = (const TallyDevice*)self;
    getUnder(device)->getPipelineCounts(device->under.self, result);
}

static HaylenResult deviceKeepPipelines(void* self, HaylenObject queue, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->keepPipelines(device->under.self, queue, error);
}

static HaylenResult deviceGetTileLayout(void* self, const HaylenGpuGraphicsDeviceImageOptions* options, HaylenGpuGraphicsDeviceTileLayout* result, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->getTileLayout(device->under.self, options, result, error);
}

static HaylenResult deviceMakeTilePool(void* self, const HaylenGpuGraphicsDeviceTilePoolOptions* options, HaylenHandle* result, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->makeTilePool(device->under.self, options, result, error);
}

static HaylenResult deviceMakeQuerySet(void* self, const HaylenGpuGraphicsDeviceQuerySetOptions* options, HaylenHandle* result, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->makeQuerySet(device->under.self, options, result, error);
}

static HaylenResult deviceGetOcclusion(void* self, HaylenHandle queries, int32_t index, uint32_t* result, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->getOcclusion(device->under.self, queries, index, result, error);
}

static void deviceContinueHandles(void* self, uint32_t losses, uint64_t slots) {
    const TallyDevice* device = (const TallyDevice*)self;
    getUnder(device)->continueHandles(device->under.self, losses, slots);
}

static uint64_t deviceGetLastSlot(void* self) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->getLastSlot(device->under.self);
}

static void deviceDestroyBuffer(void* self, HaylenHandle buffer) {
    const TallyDevice* device = (const TallyDevice*)self;
    getUnder(device)->destroyBuffer(device->under.self, buffer);
}

static void deviceDestroyImage(void* self, HaylenHandle image) {
    const TallyDevice* device = (const TallyDevice*)self;
    getUnder(device)->destroyImage(device->under.self, image);
}

static void deviceDestroySampler(void* self, HaylenHandle sampler) {
    const TallyDevice* device = (const TallyDevice*)self;
    getUnder(device)->destroySampler(device->under.self, sampler);
}

static void deviceDestroyProgram(void* self, HaylenHandle program) {
    const TallyDevice* device = (const TallyDevice*)self;
    getUnder(device)->destroyProgram(device->under.self, program);
}

static void deviceDestroyPipeline(void* self, HaylenHandle pipeline) {
    const TallyDevice* device = (const TallyDevice*)self;
    getUnder(device)->destroyPipeline(device->under.self, pipeline);
}

static void deviceDestroyBundle(void* self, HaylenHandle bundle) {
    const TallyDevice* device = (const TallyDevice*)self;
    getUnder(device)->destroyBundle(device->under.self, bundle);
}

static void deviceDestroyQuerySet(void* self, HaylenHandle queries) {
    const TallyDevice* device = (const TallyDevice*)self;
    getUnder(device)->destroyQuerySet(device->under.self, queries);
}

static void deviceDestroyTilePool(void* self, HaylenHandle pool) {
    const TallyDevice* device = (const TallyDevice*)self;
    getUnder(device)->destroyTilePool(device->under.self, pool);
}

static HaylenResult deviceWriteBuffer(void* self, HaylenHandle buffer, uint64_t offset, HaylenBytes data, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->writeBuffer(device->under.self, buffer, offset, data, error);
}

static HaylenResult deviceCopyBuffer(void* self, HaylenHandle source, uint64_t sourceOffset, HaylenHandle destination, uint64_t destinationOffset, uint64_t size, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->copyBuffer(device->under.self, source, sourceOffset, destination, destinationOffset, size, error);
}

static HaylenResult deviceCopyBlocks(void* self, HaylenHandle source, uint64_t offset, HaylenHandle destination, int32_t mipLevel, int32_t layer, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->copyBlocks(device->under.self, source, offset, destination, mipLevel, layer, error);
}

static HaylenResult deviceBindTiles(void* self, const HaylenGpuGraphicsDeviceTileBinding* bindings, size_t bindingsCount, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->bindTiles(device->under.self, bindings, bindingsCount, error);
}

static HaylenResult deviceWriteImages(void* self, const HaylenGpuGraphicsDeviceImageWrite* writes, size_t writesCount, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->writeImages(device->under.self, writes, writesCount, error);
}

static HaylenResult deviceGenerateMipmaps(void* self, HaylenHandle image, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->generateMipmaps(device->under.self, image, error);
}

static HaylenResult deviceBeginPass(void* self, const HaylenGpuGraphicsDevicePassOptions* options, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    ++device->state->passes;
    return getUnder(device)->beginPass(device->under.self, options, error);
}

static int32_t deviceGetPassTurns(void* self) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->getPassTurns(device->under.self);
}

static HaylenResult deviceApplyViewport(void* self, HaylenRect pixels, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->applyViewport(device->under.self, pixels, error);
}

static HaylenResult deviceApplyScissor(void* self, HaylenRect pixels, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->applyScissor(device->under.self, pixels, error);
}

static HaylenResult deviceApplyPipeline(void* self, HaylenHandle pipeline, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->applyPipeline(device->under.self, pipeline, error);
}

static HaylenResult deviceApplyBindings(void* self, const HaylenGpuGraphicsDeviceBindings* bindings, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->applyBindings(device->under.self, bindings, error);
}

static HaylenResult deviceApplyUniforms(void* self, int32_t slot, HaylenBytes data, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->applyUniforms(device->under.self, slot, data, error);
}

static HaylenResult deviceApplyStencilReference(void* self, uint32_t value, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->applyStencilReference(device->under.self, value, error);
}

static HaylenResult deviceApplyBlendColor(void* self, HaylenColor value, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->applyBlendColor(device->under.self, value, error);
}

static HaylenResult deviceDraw(void* self, int32_t first, int32_t count, int32_t instances, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->draw(device->under.self, first, count, instances, error);
}

static HaylenResult deviceDrawIndirect(void* self, const HaylenGpuGraphicsDeviceIndirectDraws* draws, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->drawIndirect(device->under.self, draws, error);
}

static HaylenResult deviceEndPass(void* self, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->endPass(device->under.self, error);
}

static HaylenResult deviceBeginOcclusionQuery(void* self, int32_t index, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->beginOcclusionQuery(device->under.self, index, error);
}

static HaylenResult deviceEndOcclusionQuery(void* self, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->endOcclusionQuery(device->under.self, error);
}

static HaylenResult deviceBeginBundle(void* self, const HaylenGpuGraphicsDeviceBundleOptions* options, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->beginBundle(device->under.self, options, error);
}

static HaylenResult deviceEndBundle(void* self, HaylenHandle* result, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->endBundle(device->under.self, result, error);
}

static HaylenResult deviceRunBundle(void* self, HaylenHandle bundle, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->runBundle(device->under.self, bundle, error);
}

static HaylenResult deviceBeginComputePass(void* self, HaylenString label, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->beginComputePass(device->under.self, label, error);
}

static HaylenResult deviceApplyComputePipeline(void* self, HaylenHandle pipeline, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->applyComputePipeline(device->under.self, pipeline, error);
}

static HaylenResult deviceApplyComputeBindings(void* self, const HaylenGpuGraphicsDeviceBindings* bindings, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->applyComputeBindings(device->under.self, bindings, error);
}

static HaylenResult deviceDispatch(void* self, int32_t x, int32_t y, int32_t z, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->dispatch(device->under.self, x, y, z, error);
}

static HaylenResult deviceDispatchIndirect(void* self, HaylenHandle buffer, uint64_t offset, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->dispatchIndirect(device->under.self, buffer, offset, error);
}

static HaylenResult deviceEndComputePass(void* self, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->endComputePass(device->under.self, error);
}

static HaylenResult devicePushDebugGroup(void* self, HaylenString name, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->pushDebugGroup(device->under.self, name, error);
}

static HaylenResult devicePopDebugGroup(void* self, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->popDebugGroup(device->under.self, error);
}

static HaylenResult deviceCommit(void* self, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    ++device->state->commits;
    return getUnder(device)->commit(device->under.self, error);
}

static HaylenResult devicePresentWithWindow(void* self, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->presentWithWindow(device->under.self, error);
}

static HaylenResult deviceWaitForDisplay(void* self, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->waitForDisplay(device->under.self, error);
}

static bool deviceCanTakeFrame(void* self) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->canTakeFrame(device->under.self);
}

static HaylenResult devicePaceWindow(void* self, int32_t framesPerSecond, HaylenObject pacer, bool* result, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->paceWindow(device->under.self, framesPerSecond, pacer, result, error);
}

static HaylenResult deviceTrim(void* self, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->trim(device->under.self, error);
}

static HaylenResult deviceResizeSurface(void* self, int32_t surface, const HaylenGpuGraphicsDeviceSize* size, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->resizeSurface(device->under.self, surface, size, error);
}

static HaylenResult deviceSetVsync(void* self, bool value, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->setVsync(device->under.self, value, error);
}

static HaylenResult deviceDetachSurface(void* self, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->detachSurface(device->under.self, error);
}

static HaylenResult deviceAttachSurface(void* self, const HaylenGpuGraphicsDeviceSurface* surface, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->attachSurface(device->under.self, surface, error);
}

static HaylenResult deviceAddSurface(void* self, const HaylenGpuGraphicsDeviceSurface* surface, int32_t* result, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->addSurface(device->under.self, surface, result, error);
}

static HaylenResult deviceRemoveSurface(void* self, int32_t surface, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->removeSurface(device->under.self, surface, error);
}

static HaylenResult deviceReadImage(void* self, HaylenHandle image, int32_t width, int32_t height, uint32_t layout, HaylenObject* result, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->readImage(device->under.self, image, width, height, layout, result, error);
}

static HaylenResult deviceReadBuffer(void* self, HaylenHandle buffer, uint64_t offset, uint64_t size, HaylenObject* result, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->readBuffer(device->under.self, buffer, offset, size, result, error);
}

static HaylenResult deviceGetCaptureSupport(void* self, HaylenGpuGraphicsDeviceCaptureSupport* result, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->getCaptureSupport(device->under.self, result, error);
}

static HaylenResult deviceGetDynamicRange(void* self, HaylenGpuGraphicsDeviceDynamicRange* result, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->getDynamicRange(device->under.self, result, error);
}

static HaylenResult deviceGetGamut(void* self, HaylenGpuGraphicsDeviceGamut* result, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->getGamut(device->under.self, result, error);
}

static HaylenResult deviceBeginCapture(void* self, HaylenString path, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->beginCapture(device->under.self, path, error);
}

static HaylenResult deviceEndCapture(void* self, HaylenString* result, HaylenError* error) {
    const TallyDevice* device = (const TallyDevice*)self;
    return getUnder(device)->endCapture(device->under.self, result, error);
}

static void deviceRelease(void* self) {
    TallyDevice* device = (TallyDevice*)self;
    getUnder(device)->release(device->under.self);
    --device->state->alive;
    free(device);
}

static HaylenResult factoryPrepare(void* self, const HaylenGpuDeviceFactoryOptions* options, bool* result, HaylenError* error) {
    const TallyFactory* factory = (const TallyFactory*)self;
    const TallyState* state = factory->state;
    const HaylenGpuDevicesTable* devices = (const HaylenGpuDevicesTable*)state->devices.table;
    return devices->prepareUnder(state->devices.self, factory->handle, options, result, error);
}

static HaylenResult factoryCreate(void* self, const HaylenGpuGraphicsDeviceSurface* surface, const HaylenGpuDeviceFactoryOptions* options, HaylenObject* result, HaylenError* error) {
    static const HaylenGpuGraphicsDeviceTable table = {deviceGetApi, deviceGetLanguage, deviceGetCapabilities, deviceGetFormatSupport, deviceGetNativeHandles, deviceGetNativeImage, deviceGetNativeBuffer, deviceBeginNativeScope, deviceEndNativeScope, deviceGetAdapterName, deviceGetFrameTime, deviceSetPassTiming, deviceReadPassTimes, deviceGetInputAge, deviceReadPools, deviceGetSpareBytes, deviceIsLost, deviceMakeBuffer, deviceMakeImage, deviceMakeSampler, deviceMakeProgram, deviceMakePipeline, deviceMakeComputePipeline, deviceMakeView, deviceImportImage, deviceImportFrame, devicePrepareProgram, deviceGetPipelineState, deviceGetPipelineCounts, deviceKeepPipelines, deviceGetTileLayout, deviceMakeTilePool, deviceMakeQuerySet, deviceGetOcclusion, deviceContinueHandles, deviceGetLastSlot, deviceDestroyBuffer, deviceDestroyImage, deviceDestroySampler, deviceDestroyProgram, deviceDestroyPipeline, deviceDestroyBundle, deviceDestroyQuerySet, deviceDestroyTilePool, deviceWriteBuffer, deviceCopyBuffer, deviceCopyBlocks, deviceBindTiles, deviceWriteImages, deviceGenerateMipmaps, deviceBeginPass, deviceGetPassTurns, deviceApplyViewport, deviceApplyScissor, deviceApplyPipeline, deviceApplyBindings, deviceApplyUniforms, deviceApplyStencilReference, deviceApplyBlendColor, deviceDraw, deviceDrawIndirect, deviceEndPass, deviceBeginOcclusionQuery, deviceEndOcclusionQuery, deviceBeginBundle, deviceEndBundle, deviceRunBundle, deviceBeginComputePass, deviceApplyComputePipeline, deviceApplyComputeBindings, deviceDispatch, deviceDispatchIndirect, deviceEndComputePass, devicePushDebugGroup, devicePopDebugGroup, deviceCommit, devicePresentWithWindow, deviceWaitForDisplay, deviceCanTakeFrame, devicePaceWindow, deviceTrim, deviceResizeSurface, deviceSetVsync, deviceDetachSurface, deviceAttachSurface, deviceAddSurface, deviceRemoveSurface, deviceReadImage, deviceReadBuffer, deviceGetCaptureSupport, deviceGetDynamicRange, deviceGetGamut, deviceBeginCapture, deviceEndCapture, deviceRelease};
    const TallyFactory* factory = (const TallyFactory*)self;
    TallyState* state = factory->state;
    const HaylenGpuDevicesTable* devices = (const HaylenGpuDevicesTable*)state->devices.table;
    HaylenResult made = HAYLEN_RESULT_OK;
    TallyDevice* device = (TallyDevice*)calloc(1, sizeof *device);
    if (device == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    device->state = state;
    made = devices->createUnder(state->devices.self, factory->handle, surface, options, &device->under, error);
    if (made != HAYLEN_RESULT_OK) {
        free(device);
        return made;
    }

    ++state->alive;
    result->table = &table;
    result->self = device;
    return HAYLEN_RESULT_OK;
}

// The factories live in the state of the plugin, which goes with its definition.
static void factoryRelease(void* self) {
    TallyFactory* factory = (TallyFactory*)self;
    factory->handle = 0;
}

static uint32_t tallyGetAlive(void* self) {
    const TallyState* state = (const TallyState*)self;
    return state->alive;
}

static uint32_t tallyGetPasses(void* self) {
    const TallyState* state = (const TallyState*)self;
    return state->passes;
}

static uint32_t tallyGetCommits(void* self) {
    const TallyState* state = (const TallyState*)self;
    return state->commits;
}

static void tallyCollect(void* user, const void* item) {
    TallyState* state = (TallyState*)user;
    const HaylenGpuDevicesApiEntry* entry = (const HaylenGpuDevicesApiEntry*)item;
    if (state->factoryCount < TALLY_APIS) {
        state->factories[state->factoryCount].state = state;
        state->factories[state->factoryCount].api = entry->api;
        ++state->factoryCount;
    }
}

// Lays a factory over the devices of every graphics API of the machine, before the platform starts its device.
static HaylenResult tallyStart(void* self, const HaylenKernel* kernel, HaylenError* error) {
    static const HaylenGpuDeviceFactoryTable factoryTable = {factoryPrepare, factoryCreate, factoryRelease};
    TallyState* state = (TallyState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    const HaylenGpuDevicesTable* devices = (const HaylenGpuDevicesTable*)state->devices.table;
    const HaylenSink apis = {tallyCollect, state};
    HaylenCoreLifetimesOptions owner;
    HaylenResult result = HAYLEN_RESULT_OK;
    size_t index = 0;
    (void)kernel;

    memset(&owner, 0, sizeof owner);
    owner.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    result = lifetimes->create(state->lifetimes.self, &owner, &state->owner, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    result = devices->listApis(state->devices.self, apis, error);
    for (index = 0; result == HAYLEN_RESULT_OK && index < state->factoryCount; ++index) {
        TallyFactory* factory = &state->factories[index];
        const HaylenObject object = {&factoryTable, factory};
        result = devices->add(state->devices.self, factory->api, object, state->owner, &factory->handle, error);
    }

    return result;
}

static void tallyStop(void* self) {
    const TallyState* state = (const TallyState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    lifetimes->end(state->lifetimes.self, state->owner);
}

static void tallyRelease(void* self) {
    free(self);
}

HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_tally_process(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static const TestTallyTable table = {tallyGetAlive, tallyGetPasses, tallyGetCommits};
    TallyState* state = (TallyState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->provisions[0].service = tallyText(TEST_TALLY_SERVICE);
    state->provisions[0].object.table = &table;
    state->provisions[0].object.self = state;
    state->requirements[0].service = tallyText(HAYLEN_CORE_LIFETIMES_SERVICE);
    state->requirements[0].resolved = &state->lifetimes;
    state->requirements[1].service = tallyText(HAYLEN_GPU_DEVICES_SERVICE);
    state->requirements[1].resolved = &state->devices;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_PROCESS;
    definition->id = tallyText("c-tally");
    definition->name = tallyText("Tally of C");
    definition->version = tallyText("1.0.0");
    definition->provisions = state->provisions;
    definition->provisionCount = 1;
    definition->requirements = state->requirements;
    definition->requirementCount = 2;
    definition->self = state;
    definition->startProcess = tallyStart;
    definition->stopProcess = tallyStop;
    definition->release = tallyRelease;
    return HAYLEN_RESULT_OK;
}
