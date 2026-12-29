// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `5d3c8551551826e928a6d4fa2f297c5a42e1e94e71f4ea2b878101a39a89c7b5`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/platform/NativeOverlayClient.hpp"
#include "haylen/platform/NativeViewClient.hpp"
#include "haylen/platform/NativeViewsClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.NativeViews`, whose object fills the table of the contract with the functions of the class.
class NativeViewsProvider {
  public:
    virtual ~NativeViewsProvider() = default;

    NativeViewsProvider(const NativeViewsProvider&) = delete;
    NativeViewsProvider& operator=(const NativeViewsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] NativeViewsClient getClient() noexcept {
        return NativeViewsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static NativeViewsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<NativeViewsProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] NativeViewsClient getInner() const noexcept {
        return NativeViewsClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    // Releases the callbacks and the objects that the structs of a chain hand over, for a call that is refused before the provider runs, which a provider that reads such structs overrides.
    virtual void releaseChain(const HaylenStruct* /*next*/) noexcept {}

    [[nodiscard]] virtual NativeViewsClient::Stacking getStacking() noexcept = 0;
    [[nodiscard]] virtual NativeOverlayClient openOverlay(std::uint32_t output) = 0;
    [[nodiscard]] virtual NativeViewClient create(HaylenCallback events, const NativeViewsClient::Options& options) = 0;

  protected:
    NativeViewsProvider() = default;

  private:
    HaylenObject inner{};

    static uint32_t getStackingEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, NativeViewsClient::kName, "getStacking", {}}, [&]() noexcept { return static_cast<std::uint32_t>(static_cast<NativeViewsProvider*>(self)->getStacking()); });
    }

    static HaylenResult openOverlayEntry(void* self, uint32_t output, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NativeViewsClient::kName, "openOverlay", {}}, [&] { *result = static_cast<NativeViewsProvider*>(self)->openOverlay(output).getObject(); });
    }

    static HaylenResult createEntry(void* self, HaylenCallback events, const HaylenPlatformNativeViewsOptions* options, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NativeViewsClient::kName, "create", {{options == nullptr ? nullptr : &options->header, HAYLEN_PLATFORM_NATIVE_VIEWS_OPTIONS_TYPE, "haylen.platform.NativeViews.Options"}}}, [&]() noexcept {
            haylen::core::ContractArguments::release(events);
            if (options != nullptr && options->header.type == HAYLEN_PLATFORM_NATIVE_VIEWS_OPTIONS_TYPE) {
                static_cast<NativeViewsProvider*>(self)->releaseChain(options->header.next);
            }
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<NativeViewsProvider*>(self)->getKnownChains(), NativeViewsClient::kName, "create");
            const auto optionsValue = NativeViewsClient::Options::fromC(*options);
            handed.pass();
            *result = static_cast<NativeViewsProvider*>(self)->create(events, optionsValue).getObject();
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenPlatformNativeViewsTable& getTable() noexcept {
        static constexpr HaylenPlatformNativeViewsTable table{.getStacking = &NativeViewsProvider::getStackingEntry, .openOverlay = &NativeViewsProvider::openOverlayEntry, .create = &NativeViewsProvider::createEntry};
        return table;
    }
};

} // namespace haylen::platform
