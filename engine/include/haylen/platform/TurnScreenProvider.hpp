// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `6ba3230f25b32e31f7a82e15da997cc41bea04b59fb5c4478a1d251e21bd15ce`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/platform/TurnScreenClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.TurnScreen`, whose object fills the table of the contract with the functions of the class.
class TurnScreenProvider {
  public:
    virtual ~TurnScreenProvider() = default;

    TurnScreenProvider(const TurnScreenProvider&) = delete;
    TurnScreenProvider& operator=(const TurnScreenProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] TurnScreenClient getClient() noexcept {
        return TurnScreenClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static TurnScreenProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<TurnScreenProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] TurnScreenClient getInner() const noexcept {
        return TurnScreenClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual bool isWindowShapeFree() noexcept = 0;
    [[nodiscard]] virtual bool isWindowFillingScreen() noexcept = 0;
    virtual void show(const TurnScreenClient::Request& request) = 0;
    virtual void hide() noexcept = 0;

  protected:
    TurnScreenProvider() = default;

  private:
    HaylenObject inner{};

    static bool isWindowShapeFreeEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, TurnScreenClient::kName, "isWindowShapeFree", {}}, [&]() noexcept { return static_cast<TurnScreenProvider*>(self)->isWindowShapeFree(); });
    }

    static bool isWindowFillingScreenEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, TurnScreenClient::kName, "isWindowFillingScreen", {}}, [&]() noexcept { return static_cast<TurnScreenProvider*>(self)->isWindowFillingScreen(); });
    }

    static HaylenResult showEntry(void* self, const HaylenPlatformTurnScreenRequest* request, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TurnScreenClient::kName, "show", {{request == nullptr ? nullptr : &request->header, HAYLEN_PLATFORM_TURN_SCREEN_REQUEST_TYPE, "haylen.platform.TurnScreen.Request"}}}, [&] {
            haylen::core::ContractChain::requireKnown(request->header.next, static_cast<TurnScreenProvider*>(self)->getKnownChains(), TurnScreenClient::kName, "show");
            static_cast<TurnScreenProvider*>(self)->show(TurnScreenClient::Request::fromC(*request));
        });
        // clang-format on
    }

    static void hideEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, TurnScreenClient::kName, "hide", {}}, [&]() noexcept { static_cast<TurnScreenProvider*>(self)->hide(); });
    }

    [[nodiscard]] static const HaylenPlatformTurnScreenTable& getTable() noexcept {
        static constexpr HaylenPlatformTurnScreenTable table{.isWindowShapeFree = &TurnScreenProvider::isWindowShapeFreeEntry, .isWindowFillingScreen = &TurnScreenProvider::isWindowFillingScreenEntry, .show = &TurnScreenProvider::showEntry, .hide = &TurnScreenProvider::hideEntry};
        return table;
    }
};

} // namespace haylen::platform
