// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `83c581e394b5041efd36b0c4ed6d0b4be4615a9a96b50928c8a80dd1699597a1`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/platform/AppOutputsClient.hpp"
#include "haylen/platform/OutputsClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.AppOutputs`, whose object fills the table of the contract with the functions of the class.
class AppOutputsProvider {
  public:
    virtual ~AppOutputsProvider() = default;

    AppOutputsProvider(const AppOutputsProvider&) = delete;
    AppOutputsProvider& operator=(const AppOutputsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] AppOutputsClient getClient() noexcept {
        return AppOutputsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static AppOutputsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<AppOutputsProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] AppOutputsClient getInner() const noexcept {
        return AppOutputsClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual std::uint32_t open(std::string_view display, const OutputsClient::Options& options, HaylenOwner owner) = 0;
    virtual void listOutputs(HaylenSink outputs) noexcept = 0;
    [[nodiscard]] virtual AppOutputsClient::Description describe(std::uint32_t output) = 0;
    [[nodiscard]] virtual HaylenHandle getTarget(std::uint32_t output, HaylenOwner owner) = 0;
    virtual void close(std::uint32_t output) = 0;

  protected:
    AppOutputsProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult openEntry(void* self, HaylenString display, const HaylenPlatformOutputsOptions* options, HaylenOwner owner, uint32_t* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AppOutputsClient::kName, "open", {{options == nullptr ? nullptr : &options->header, HAYLEN_PLATFORM_OUTPUTS_OPTIONS_TYPE, "haylen.platform.Outputs.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<AppOutputsProvider*>(self)->getKnownChains(), AppOutputsClient::kName, "open");
            *result = static_cast<AppOutputsProvider*>(self)->open(haylen::core::ContractValues::fromC(display), OutputsClient::Options::fromC(*options), owner);
        });
        // clang-format on
    }

    static void listOutputsEntry(void* self, HaylenSink outputs) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, AppOutputsClient::kName, "listOutputs", {}}, [&]() noexcept { static_cast<AppOutputsProvider*>(self)->listOutputs(outputs); });
    }

    static HaylenResult describeEntry(void* self, uint32_t output, HaylenPlatformAppOutputsDescription* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AppOutputsClient::kName, "describe", {}}, [&] { *result = AppOutputsClient::Description::toC(static_cast<AppOutputsProvider*>(self)->describe(output)); });
    }

    static HaylenResult getTargetEntry(void* self, uint32_t output, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AppOutputsClient::kName, "getTarget", {}}, [&] { *result = static_cast<AppOutputsProvider*>(self)->getTarget(output, owner); });
    }

    static HaylenResult closeEntry(void* self, uint32_t output, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AppOutputsClient::kName, "close", {}}, [&] { static_cast<AppOutputsProvider*>(self)->close(output); });
    }

    [[nodiscard]] static const HaylenPlatformAppOutputsTable& getTable() noexcept {
        static constexpr HaylenPlatformAppOutputsTable table{.open = &AppOutputsProvider::openEntry, .listOutputs = &AppOutputsProvider::listOutputsEntry, .describe = &AppOutputsProvider::describeEntry, .getTarget = &AppOutputsProvider::getTargetEntry, .close = &AppOutputsProvider::closeEntry};
        return table;
    }
};

} // namespace haylen::platform
