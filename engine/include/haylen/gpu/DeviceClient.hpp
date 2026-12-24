// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `7af1c0f1872c2ac8f45b27aef5eef9a379f2905acc48252c7768cdc85103f8de`.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGpu.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/gpu/Api.hpp"
#include "haylen/gpu/CaptureTool.hpp"
#include "haylen/gpu/Language.hpp"

namespace haylen::gpu {

// The client of the service `haylen.gpu.Device`, which calls the table of its provider. The GPU device that draws every frame of the app, as the plugin `haylen.graphics` started it. A device that the engine replaces after a loss keeps its graphics API, so what this service answers stays the same while the app runs.
class DeviceClient final {
  public:
    // What the device can do, from its GPU when it starts, so the values differ between machines. The sizes are in pixels and the bytes are bytes.
    struct Capabilities {
        std::int32_t maxImageSize{};
        std::int32_t maxArrayLayers{};
        std::int32_t maxVolumeSize{};
        std::int32_t maxCubeSize{};
        bool cubeArrays{};
        bool imageViews{};
        bool multisampledTextures{};
        bool depthLayers{};
        bool colorlessFragmentDepth{};
        bool depthReadsBesideComparisons{};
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
        std::int32_t shadingRateTile{};
        bool externalImages{};
        bool externalFramebuffers{};
        bool foveatedImages{};
        std::uint32_t frameImports{};
        std::uint32_t frameFormats{};
        std::uint64_t maxUniformBlockSize{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGpuDeviceCapabilities toC(const Capabilities& value) noexcept {
            HaylenGpuDeviceCapabilities result{};
            result.header.type = HAYLEN_GPU_DEVICE_CAPABILITIES_TYPE;
            result.header.next = value.next;
            result.maxImageSize = value.maxImageSize;
            result.maxArrayLayers = value.maxArrayLayers;
            result.maxVolumeSize = value.maxVolumeSize;
            result.maxCubeSize = value.maxCubeSize;
            result.cubeArrays = value.cubeArrays;
            result.imageViews = value.imageViews;
            result.multisampledTextures = value.multisampledTextures;
            result.depthLayers = value.depthLayers;
            result.colorlessFragmentDepth = value.colorlessFragmentDepth;
            result.depthReadsBesideComparisons = value.depthReadsBesideComparisons;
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
            result.shadingRateTile = value.shadingRateTile;
            result.externalImages = value.externalImages;
            result.externalFramebuffers = value.externalFramebuffers;
            result.foveatedImages = value.foveatedImages;
            result.frameImports = value.frameImports;
            result.frameFormats = value.frameFormats;
            result.maxUniformBlockSize = value.maxUniformBlockSize;
            return result;
        }
        [[nodiscard]] static Capabilities fromC(const HaylenGpuDeviceCapabilities& value) noexcept {
            Capabilities result;
            result.maxImageSize = value.maxImageSize;
            result.maxArrayLayers = value.maxArrayLayers;
            result.maxVolumeSize = value.maxVolumeSize;
            result.maxCubeSize = value.maxCubeSize;
            result.cubeArrays = value.cubeArrays;
            result.imageViews = value.imageViews;
            result.multisampledTextures = value.multisampledTextures;
            result.depthLayers = value.depthLayers;
            result.colorlessFragmentDepth = value.colorlessFragmentDepth;
            result.depthReadsBesideComparisons = value.depthReadsBesideComparisons;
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

    static constexpr std::string_view kName = "haylen.gpu.Device";
    static constexpr std::string_view kAbsent = "This app has no GPU device.";

    DeviceClient() = default;
    explicit DeviceClient(HaylenObject object) noexcept : table(static_cast<const HaylenGpuDeviceTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] Api getApi() const noexcept {
        if (table == nullptr) {
            return {};
        }
        return static_cast<Api>(table->getApi(self));
    }

    [[nodiscard]] Language getLanguage() const noexcept {
        if (table == nullptr) {
            return {};
        }
        return static_cast<Language>(table->getLanguage(self));
    }

    [[nodiscard]] DeviceClient::Capabilities getCapabilities() const noexcept {
        if (table == nullptr) {
            return {};
        }
        HaylenGpuDeviceCapabilities result{};
        table->getCapabilities(self, &result);
        return DeviceClient::Capabilities::fromC(result);
    }

    [[nodiscard]] CaptureTool getCaptureTool() const {
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        uint32_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getCaptureTool(self, &result, failure.getError());
        failure.check(code, kName, "getCaptureTool");
        return static_cast<CaptureTool>(result);
    }

  private:
    const HaylenGpuDeviceTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::gpu
