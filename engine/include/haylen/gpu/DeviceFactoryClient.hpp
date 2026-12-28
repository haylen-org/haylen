// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `b70a86e1aef23337549bb9a8155da66bc32e58deaa66d72208d13b6e026b5e2b`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGpu.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/gpu/Adapter.hpp"
#include "haylen/gpu/DeviceRequesterClient.hpp"
#include "haylen/gpu/GraphicsDeviceClient.hpp"

namespace haylen::gpu {

// The client of the interface `haylen.gpu.DeviceFactory`, which calls the table of its provider. Makes the GPU devices of one graphics API, which a plugin adds to `haylen.gpu.Devices`: a device of an API that the build lacks, one that replaces the built-in device of its API or one that wraps the device under it, which `createUnder` makes.
class DeviceFactoryClient final {
  public:
    // Something that an owner asks of the device before it exists.
    struct NamedRequester {
        static constexpr std::uint64_t kType = HAYLEN_GPU_DEVICE_FACTORY_NAMED_REQUESTER_TYPE;
        static constexpr std::string_view kTypeName = "haylen.gpu.DeviceFactory.NamedRequester";

        std::string_view owner{};
        DeviceRequesterClient requester{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGpuDeviceFactoryNamedRequester toC(const NamedRequester& value) noexcept {
            HaylenGpuDeviceFactoryNamedRequester result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.owner = haylen::core::ContractValues::toC(value.owner);
            result.requester = value.requester.getObject();
            return result;
        }
        [[nodiscard]] static NamedRequester fromC(const HaylenGpuDeviceFactoryNamedRequester& value) noexcept {
            NamedRequester result;
            result.owner = haylen::core::ContractValues::fromC(value.owner);
            result.requester = DeviceRequesterClient(value.requester);
            result.next = value.header.next;
            return result;
        }
    };

    // How a device starts.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_GPU_DEVICE_FACTORY_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.gpu.DeviceFactory.Options";

        bool offscreen{};
        bool validation{};
        Adapter adapter{};
        bool extendedRange{};
        bool displayP3{};
        bool xrCompatible{};
        std::string_view pipelineFolder{};
        std::string_view pipelineBuild{};
        std::span<const HaylenGpuDeviceFactoryNamedRequester> requesters{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGpuDeviceFactoryOptions toC(const Options& value) noexcept {
            HaylenGpuDeviceFactoryOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.offscreen = value.offscreen;
            result.validation = value.validation;
            result.adapter = static_cast<std::uint32_t>(value.adapter);
            result.extendedRange = value.extendedRange;
            result.displayP3 = value.displayP3;
            result.xrCompatible = value.xrCompatible;
            result.pipelineFolder = haylen::core::ContractValues::toC(value.pipelineFolder);
            result.pipelineBuild = haylen::core::ContractValues::toC(value.pipelineBuild);
            result.requesters = value.requesters.data();
            result.requestersCount = value.requesters.size();
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenGpuDeviceFactoryOptions& value) noexcept {
            Options result;
            result.offscreen = value.offscreen;
            result.validation = value.validation;
            result.adapter = static_cast<Adapter>(value.adapter);
            result.extendedRange = value.extendedRange;
            result.displayP3 = value.displayP3;
            result.xrCompatible = value.xrCompatible;
            result.pipelineFolder = haylen::core::ContractValues::fromC(value.pipelineFolder);
            result.pipelineBuild = haylen::core::ContractValues::fromC(value.pipelineBuild);
            result.requesters = value.requestersCount == 0 ? std::span<const HaylenGpuDeviceFactoryNamedRequester>() : std::span<const HaylenGpuDeviceFactoryNamedRequester>(value.requesters, value.requestersCount);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.gpu.DeviceFactory";

    DeviceFactoryClient() = default;
    explicit DeviceFactoryClient(HaylenObject object) noexcept : table(static_cast<const HaylenGpuDeviceFactoryTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->prepare == nullptr) {
            return "the function \"prepare\"";
        }
        if (table->create == nullptr) {
            return "the function \"create\"";
        }
        if (table->release == nullptr) {
            return "the function \"release\"";
        }
        return {};
    }

    [[nodiscard]] bool prepare(const DeviceFactoryClient::Options& options) const {
        const HaylenGpuDeviceFactoryOptions optionsValue = DeviceFactoryClient::Options::toC(options);
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->prepare(self, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "prepare");
        return result;
    }

    [[nodiscard]] GraphicsDeviceClient create(const GraphicsDeviceClient::Surface& surface, const DeviceFactoryClient::Options& options) const {
        const HaylenGpuGraphicsDeviceSurface surfaceValue = GraphicsDeviceClient::Surface::toC(surface);
        const HaylenGpuDeviceFactoryOptions optionsValue = DeviceFactoryClient::Options::toC(options);
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->create(self, &surfaceValue, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "create");
        failure.requireWhole<GraphicsDeviceClient>(result, kName, "create");
        return GraphicsDeviceClient(result);
    }

    void release() const noexcept {
        if (table->release == nullptr) {
            return;
        }
        table->release(self);
    }

  private:
    const HaylenGpuDeviceFactoryTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::gpu
