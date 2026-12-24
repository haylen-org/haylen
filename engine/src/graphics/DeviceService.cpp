#include "graphics/DeviceService.hpp"

#include "haylen/core/ContractError.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Device.hpp"

namespace haylen::graphics {

void DeviceService::start(Device& value) noexcept {
    device = &value;
}

void DeviceService::stop() noexcept {
    device = nullptr;
}

gpu::Device& DeviceService::getGpu() const noexcept {
    return device->getGpu();
}

gpu::Api DeviceService::getApi() noexcept {
    return getGpu().getApi();
}

gpu::Language DeviceService::getLanguage() noexcept {
    return getGpu().getLanguage();
}

gpu::DeviceClient::Capabilities DeviceService::getCapabilities() noexcept {
    const gpu::Device::Capabilities& capabilities = getGpu().getCapabilities();
    return {
        .maxImageSize = capabilities.maxImageSize,
        .maxArrayLayers = capabilities.maxArrayLayers,
        .maxVolumeSize = capabilities.maxVolumeSize,
        .maxCubeSize = capabilities.maxCubeSize,
        .cubeArrays = capabilities.cubeArrays,
        .imageViews = capabilities.imageViews,
        .multisampledTextures = capabilities.multisampledTextures,
        .depthLayers = capabilities.depthLayers,
        .colorlessFragmentDepth = capabilities.colorlessFragmentDepth,
        .depthReadsBesideComparisons = capabilities.depthReadsBesideComparisons,
        .zeroToOneDepth = capabilities.depthRange == math::Mat4::DepthRange::ZeroToOne,
        .independentBlend = capabilities.independentBlend,
        .memorylessAttachments = capabilities.memorylessAttachments,
        .mobileGpu = capabilities.mobileGpu,
        .gpuTiming = capabilities.gpuTiming,
        .passTiming = capabilities.passTiming,
        .occlusionQueries = capabilities.occlusionQueries,
        .maxAnisotropy = capabilities.maxAnisotropy,
        .maxLodBias = capabilities.maxLodBias,
        .borderColors = capabilities.borderColors,
        .maxBufferSize = capabilities.maxBufferSize,
        .maxVertexStorageBuffers = capabilities.maxVertexStorageBuffers,
        .maxFragmentStorageBuffers = capabilities.maxFragmentStorageBuffers,
        .maxStorageBufferSize = capabilities.maxStorageBufferSize,
        .indirectBuffers = capabilities.indirectBuffers,
        .multiDrawIndirect = capabilities.multiDrawIndirect,
        .indirectDrawCount = capabilities.indirectDrawCount,
        .indirectFirstInstance = capabilities.indirectFirstInstance,
        .nativeBundles = capabilities.nativeBundles,
        .compute = capabilities.compute,
        .maxComputeStorageBuffers = capabilities.maxComputeStorageBuffers,
        .maxStorageImages = capabilities.maxStorageImages,
        .readableStorageImages = capabilities.readableStorageImages,
        .maxWorkgroupSizeX = capabilities.maxWorkgroupSize[0],
        .maxWorkgroupSizeY = capabilities.maxWorkgroupSize[1],
        .maxWorkgroupSizeZ = capabilities.maxWorkgroupSize[2],
        .maxWorkgroupInvocations = capabilities.maxWorkgroupInvocations,
        .maxWorkgroupCount = capabilities.maxWorkgroupCount,
        .subgroups = capabilities.subgroups,
        .multiview = capabilities.multiview,
        .shadingRateTile = capabilities.shadingRateTile,
        .externalImages = capabilities.externalImages,
        .frameImports = capabilities.frameImports,
        .frameFormats = Device::getFrameFormats(capabilities),
        .maxUniformBlockSize = capabilities.maxUniformBlockSize,
    };
}

gpu::CaptureTool DeviceService::getCaptureTool() {
    const gpu::Device::CaptureSupport support = getGpu().getCaptureSupport();
    if (support.tool == gpu::CaptureTool::None) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, support.missing);
    }

    return support.tool;
}

} // namespace haylen::graphics
