// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `e4425b8be3b48d2cc328769afbd697d0576a0f9b0d37c30a70fdde55a95ffc7a`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGpu.h"

namespace haylen::gpu {

// What the device can do, from its GPU when it starts, so the values differ between machines. The sizes are in pixels and the bytes are bytes.
struct DeviceCapabilities {
    static constexpr std::uint64_t kType = HAYLEN_GPU_DEVICE_CAPABILITIES_TYPE;
    static constexpr std::string_view kTypeName = "haylen.gpu.DeviceCapabilities";

    std::int32_t maxTextureSize{};
    std::int32_t maxArrayLayers{};
    std::int32_t maxVolumeSize{};
    std::int32_t maxCubeSize{};
    bool cubeArrays{};
    bool imageViews{};
    bool multisampledTextures{};
    bool depthLayers{};
    bool colorlessFragmentDepth{};
    bool depthReadsBesideComparisons{};
    bool largeComputePrograms{};
    bool zeroToOneDepth{};
    bool independentBlend{};
    std::uint32_t depthResolves{};
    bool memorylessAttachments{};
    bool mobileGpu{};
    bool gpuTiming{};
    bool passTiming{};
    bool occlusionQueries{};
    std::int32_t maxAnisotropy{};
    float maxLodBias{};
    bool borderColors{};
    std::uint64_t maxBufferSize{};
    std::int32_t maxVertexStorageBuffers{};
    std::int32_t maxFragmentStorageBuffers{};
    std::uint64_t maxStorageBufferSize{};
    bool indirectBuffers{};
    bool multiDrawIndirect{};
    bool indirectDrawCount{};
    bool indirectFirstInstance{};
    bool nativeBundles{};
    bool compute{};
    std::int32_t maxComputeStorageBuffers{};
    std::int32_t maxStorageImages{};
    bool readableStorageImages{};
    std::int32_t maxWorkgroupSizeX{};
    std::int32_t maxWorkgroupSizeY{};
    std::int32_t maxWorkgroupSizeZ{};
    std::int32_t maxWorkgroupInvocations{};
    std::int32_t maxWorkgroupCount{};
    bool subgroups{};
    bool multiview{};
    bool multiviewFaces{};
    std::int32_t shadingRateTile{};
    bool externalImages{};
    bool externalFramebuffers{};
    bool foveatedImages{};
    std::uint32_t frameImports{};
    std::uint32_t frameFormats{};
    std::uint64_t maxUniformBlockSize{};
    const HaylenStruct* next = nullptr;

    [[nodiscard]] static HaylenGpuDeviceCapabilities toC(const DeviceCapabilities& value) noexcept {
        HaylenGpuDeviceCapabilities result{};
        result.header.type = kType;
        result.header.next = value.next;
        result.maxTextureSize = value.maxTextureSize;
        result.maxArrayLayers = value.maxArrayLayers;
        result.maxVolumeSize = value.maxVolumeSize;
        result.maxCubeSize = value.maxCubeSize;
        result.cubeArrays = value.cubeArrays;
        result.imageViews = value.imageViews;
        result.multisampledTextures = value.multisampledTextures;
        result.depthLayers = value.depthLayers;
        result.colorlessFragmentDepth = value.colorlessFragmentDepth;
        result.depthReadsBesideComparisons = value.depthReadsBesideComparisons;
        result.largeComputePrograms = value.largeComputePrograms;
        result.zeroToOneDepth = value.zeroToOneDepth;
        result.independentBlend = value.independentBlend;
        result.depthResolves = value.depthResolves;
        result.memorylessAttachments = value.memorylessAttachments;
        result.mobileGpu = value.mobileGpu;
        result.gpuTiming = value.gpuTiming;
        result.passTiming = value.passTiming;
        result.occlusionQueries = value.occlusionQueries;
        result.maxAnisotropy = value.maxAnisotropy;
        result.maxLodBias = value.maxLodBias;
        result.borderColors = value.borderColors;
        result.maxBufferSize = value.maxBufferSize;
        result.maxVertexStorageBuffers = value.maxVertexStorageBuffers;
        result.maxFragmentStorageBuffers = value.maxFragmentStorageBuffers;
        result.maxStorageBufferSize = value.maxStorageBufferSize;
        result.indirectBuffers = value.indirectBuffers;
        result.multiDrawIndirect = value.multiDrawIndirect;
        result.indirectDrawCount = value.indirectDrawCount;
        result.indirectFirstInstance = value.indirectFirstInstance;
        result.nativeBundles = value.nativeBundles;
        result.compute = value.compute;
        result.maxComputeStorageBuffers = value.maxComputeStorageBuffers;
        result.maxStorageImages = value.maxStorageImages;
        result.readableStorageImages = value.readableStorageImages;
        result.maxWorkgroupSizeX = value.maxWorkgroupSizeX;
        result.maxWorkgroupSizeY = value.maxWorkgroupSizeY;
        result.maxWorkgroupSizeZ = value.maxWorkgroupSizeZ;
        result.maxWorkgroupInvocations = value.maxWorkgroupInvocations;
        result.maxWorkgroupCount = value.maxWorkgroupCount;
        result.subgroups = value.subgroups;
        result.multiview = value.multiview;
        result.multiviewFaces = value.multiviewFaces;
        result.shadingRateTile = value.shadingRateTile;
        result.externalImages = value.externalImages;
        result.externalFramebuffers = value.externalFramebuffers;
        result.foveatedImages = value.foveatedImages;
        result.frameImports = value.frameImports;
        result.frameFormats = value.frameFormats;
        result.maxUniformBlockSize = value.maxUniformBlockSize;
        return result;
    }
    [[nodiscard]] static DeviceCapabilities fromC(const HaylenGpuDeviceCapabilities& value) noexcept {
        DeviceCapabilities result;
        result.maxTextureSize = value.maxTextureSize;
        result.maxArrayLayers = value.maxArrayLayers;
        result.maxVolumeSize = value.maxVolumeSize;
        result.maxCubeSize = value.maxCubeSize;
        result.cubeArrays = value.cubeArrays;
        result.imageViews = value.imageViews;
        result.multisampledTextures = value.multisampledTextures;
        result.depthLayers = value.depthLayers;
        result.colorlessFragmentDepth = value.colorlessFragmentDepth;
        result.depthReadsBesideComparisons = value.depthReadsBesideComparisons;
        result.largeComputePrograms = value.largeComputePrograms;
        result.zeroToOneDepth = value.zeroToOneDepth;
        result.independentBlend = value.independentBlend;
        result.depthResolves = value.depthResolves;
        result.memorylessAttachments = value.memorylessAttachments;
        result.mobileGpu = value.mobileGpu;
        result.gpuTiming = value.gpuTiming;
        result.passTiming = value.passTiming;
        result.occlusionQueries = value.occlusionQueries;
        result.maxAnisotropy = value.maxAnisotropy;
        result.maxLodBias = value.maxLodBias;
        result.borderColors = value.borderColors;
        result.maxBufferSize = value.maxBufferSize;
        result.maxVertexStorageBuffers = value.maxVertexStorageBuffers;
        result.maxFragmentStorageBuffers = value.maxFragmentStorageBuffers;
        result.maxStorageBufferSize = value.maxStorageBufferSize;
        result.indirectBuffers = value.indirectBuffers;
        result.multiDrawIndirect = value.multiDrawIndirect;
        result.indirectDrawCount = value.indirectDrawCount;
        result.indirectFirstInstance = value.indirectFirstInstance;
        result.nativeBundles = value.nativeBundles;
        result.compute = value.compute;
        result.maxComputeStorageBuffers = value.maxComputeStorageBuffers;
        result.maxStorageImages = value.maxStorageImages;
        result.readableStorageImages = value.readableStorageImages;
        result.maxWorkgroupSizeX = value.maxWorkgroupSizeX;
        result.maxWorkgroupSizeY = value.maxWorkgroupSizeY;
        result.maxWorkgroupSizeZ = value.maxWorkgroupSizeZ;
        result.maxWorkgroupInvocations = value.maxWorkgroupInvocations;
        result.maxWorkgroupCount = value.maxWorkgroupCount;
        result.subgroups = value.subgroups;
        result.multiview = value.multiview;
        result.multiviewFaces = value.multiviewFaces;
        result.shadingRateTile = value.shadingRateTile;
        result.externalImages = value.externalImages;
        result.externalFramebuffers = value.externalFramebuffers;
        result.foveatedImages = value.foveatedImages;
        result.frameImports = value.frameImports;
        result.frameFormats = value.frameFormats;
        result.maxUniformBlockSize = value.maxUniformBlockSize;
        result.next = value.header.next;
        return result;
    }
};

} // namespace haylen::gpu
