// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `978f6812d146ceb0ebaa63762797a22cf291478e0e7fd76821295b25e702f9f0`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/platform/GpuSurface.hpp"
#include "haylen/platform/OutputsClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.Outputs`, whose object fills the table of the contract with the functions of the class.
class OutputsProvider {
  public:
    virtual ~OutputsProvider() = default;

    OutputsProvider(const OutputsProvider&) = delete;
    OutputsProvider& operator=(const OutputsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] OutputsClient getClient() noexcept {
        return OutputsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static OutputsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<OutputsProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] OutputsClient getInner() const noexcept {
        return OutputsClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual std::string_view open(std::uint32_t number, std::string_view display, const OutputsClient::Options& options) = 0;
    virtual void close(std::uint32_t number) noexcept = 0;
    [[nodiscard]] virtual OutputsClient::Report getReport(std::uint32_t number) noexcept = 0;
    [[nodiscard]] virtual GpuSurface prepareSurface(std::uint32_t number, const GpuSurface& native) = 0;
    virtual void releaseSurface(std::uint32_t number) noexcept = 0;
    virtual void setExternalDisplays(bool value) noexcept = 0;

  protected:
    OutputsProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult openEntry(void* self, uint32_t number, HaylenString display, const HaylenPlatformOutputsOptions* options, HaylenString* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, OutputsClient::kName, "open", {{options == nullptr ? nullptr : &options->header, HAYLEN_PLATFORM_OUTPUTS_OPTIONS_TYPE, "haylen.platform.Outputs.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<OutputsProvider*>(self)->getKnownChains(), OutputsClient::kName, "open");
            *result = haylen::core::ContractValues::toC(static_cast<OutputsProvider*>(self)->open(number, haylen::core::ContractValues::fromC(display), OutputsClient::Options::fromC(*options)));
        });
        // clang-format on
    }

    static void closeEntry(void* self, uint32_t number) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, OutputsClient::kName, "close", {}}, [&]() noexcept { static_cast<OutputsProvider*>(self)->close(number); });
    }

    static void getReportEntry(void* self, uint32_t number, HaylenPlatformOutputsReport* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, OutputsClient::kName, "getReport", {}}, [&]() noexcept { *result = OutputsClient::Report::toC(static_cast<OutputsProvider*>(self)->getReport(number)); });
    }

    static HaylenResult prepareSurfaceEntry(void* self, uint32_t number, const HaylenPlatformGpuSurface* native, HaylenPlatformGpuSurface* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, OutputsClient::kName, "prepareSurface", {{native == nullptr ? nullptr : &native->header, HAYLEN_PLATFORM_GPU_SURFACE_TYPE, "haylen.platform.GpuSurface"}}}, [&] {
            haylen::core::ContractChain::requireKnown(native->header.next, static_cast<OutputsProvider*>(self)->getKnownChains(), OutputsClient::kName, "prepareSurface");
            *result = GpuSurface::toC(static_cast<OutputsProvider*>(self)->prepareSurface(number, GpuSurface::fromC(*native)));
        });
        // clang-format on
    }

    static void releaseSurfaceEntry(void* self, uint32_t number) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, OutputsClient::kName, "releaseSurface", {}}, [&]() noexcept { static_cast<OutputsProvider*>(self)->releaseSurface(number); });
    }

    static void setExternalDisplaysEntry(void* self, bool value) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, OutputsClient::kName, "setExternalDisplays", {}}, [&]() noexcept { static_cast<OutputsProvider*>(self)->setExternalDisplays(value); });
    }

    [[nodiscard]] static const HaylenPlatformOutputsTable& getTable() noexcept {
        static constexpr HaylenPlatformOutputsTable table{.open = &OutputsProvider::openEntry, .close = &OutputsProvider::closeEntry, .getReport = &OutputsProvider::getReportEntry, .prepareSurface = &OutputsProvider::prepareSurfaceEntry, .releaseSurface = &OutputsProvider::releaseSurfaceEntry, .setExternalDisplays = &OutputsProvider::setExternalDisplaysEntry};
        return table;
    }
};

} // namespace haylen::platform
