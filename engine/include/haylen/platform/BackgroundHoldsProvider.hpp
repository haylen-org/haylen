// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `c536fdbd53f853d4cc4f8656786e5b144a4c48c02c7b510fa71c2feca8719500`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/platform/BackgroundHoldClient.hpp"
#include "haylen/platform/BackgroundHoldsClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.BackgroundHolds`, whose object fills the table of the contract with the functions of the class.
class BackgroundHoldsProvider {
  public:
    virtual ~BackgroundHoldsProvider() = default;

    BackgroundHoldsProvider(const BackgroundHoldsProvider&) = delete;
    BackgroundHoldsProvider& operator=(const BackgroundHoldsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] BackgroundHoldsClient getClient() noexcept {
        return BackgroundHoldsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static BackgroundHoldsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<BackgroundHoldsProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] BackgroundHoldsClient getInner() const noexcept {
        return BackgroundHoldsClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    // Releases the callbacks and the objects that the structs of a chain hand over, for a call that is refused before the provider runs, which a provider that reads such structs overrides.
    virtual void releaseChain(const HaylenStruct* /*next*/) noexcept {}

    [[nodiscard]] virtual BackgroundHoldClient hold(HaylenCallback expired, const BackgroundHoldsClient::Options& options) = 0;

  protected:
    BackgroundHoldsProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult holdEntry(void* self, HaylenCallback expired, const HaylenPlatformBackgroundHoldsOptions* options, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, BackgroundHoldsClient::kName, "hold", {{options == nullptr ? nullptr : &options->header, HAYLEN_PLATFORM_BACKGROUND_HOLDS_OPTIONS_TYPE, "haylen.platform.BackgroundHolds.Options"}}}, [&]() noexcept {
            haylen::core::ContractArguments::release(expired);
            if (options != nullptr && options->header.type == HAYLEN_PLATFORM_BACKGROUND_HOLDS_OPTIONS_TYPE) {
                static_cast<BackgroundHoldsProvider*>(self)->releaseChain(options->header.next);
            }
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<BackgroundHoldsProvider*>(self)->getKnownChains(), BackgroundHoldsClient::kName, "hold");
            const auto optionsValue = BackgroundHoldsClient::Options::fromC(*options);
            handed.pass();
            *result = static_cast<BackgroundHoldsProvider*>(self)->hold(expired, optionsValue).getObject();
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenPlatformBackgroundHoldsTable& getTable() noexcept {
        static constexpr HaylenPlatformBackgroundHoldsTable table{.hold = &BackgroundHoldsProvider::holdEntry};
        return table;
    }
};

} // namespace haylen::platform
