// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `f5f213991d98c650ec028cfccd7a0a8e9d72f845572a1fe159485111b0a9d103`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/platform/AccessibilityClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.Accessibility`, whose object fills the table of the contract with the functions of the class.
class AccessibilityProvider {
  public:
    virtual ~AccessibilityProvider() = default;

    AccessibilityProvider(const AccessibilityProvider&) = delete;
    AccessibilityProvider& operator=(const AccessibilityProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] AccessibilityClient getClient() noexcept {
        return AccessibilityClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static AccessibilityProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<AccessibilityProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual bool isWanted(std::uint32_t output) noexcept = 0;
    virtual void update(const AccessibilityClient::Update& update) = 0;
    virtual void announce(std::string_view text, AccessibilityClient::Live live) noexcept = 0;
    virtual void setOutputMirror(const AccessibilityClient::OutputMirror& mirror) = 0;

  protected:
    AccessibilityProvider() = default;

  private:
    static bool isWantedEntry(void* self, uint32_t output) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, AccessibilityClient::kName, "isWanted", {}}, [&]() noexcept { return static_cast<AccessibilityProvider*>(self)->isWanted(output); });
    }

    static HaylenResult updateEntry(void* self, const HaylenPlatformAccessibilityUpdate* update, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AccessibilityClient::kName, "update", {{update == nullptr ? nullptr : &update->header, HAYLEN_PLATFORM_ACCESSIBILITY_UPDATE_TYPE, "haylen.platform.Accessibility.Update"}}}, [&] {
            haylen::core::ContractChain::requireKnown(update->header.next, static_cast<AccessibilityProvider*>(self)->getKnownChains(), AccessibilityClient::kName, "update");
            static_cast<AccessibilityProvider*>(self)->update(AccessibilityClient::Update::fromC(*update));
        });
        // clang-format on
    }

    static void announceEntry(void* self, HaylenString text, uint32_t live) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, AccessibilityClient::kName, "announce", {}}, [&]() noexcept { static_cast<AccessibilityProvider*>(self)->announce(haylen::core::ContractValues::fromC(text), static_cast<AccessibilityClient::Live>(live)); });
    }

    static HaylenResult setOutputMirrorEntry(void* self, const HaylenPlatformAccessibilityOutputMirror* mirror, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AccessibilityClient::kName, "setOutputMirror", {{mirror == nullptr ? nullptr : &mirror->header, HAYLEN_PLATFORM_ACCESSIBILITY_OUTPUT_MIRROR_TYPE, "haylen.platform.Accessibility.OutputMirror"}}}, [&] {
            haylen::core::ContractChain::requireKnown(mirror->header.next, static_cast<AccessibilityProvider*>(self)->getKnownChains(), AccessibilityClient::kName, "setOutputMirror");
            static_cast<AccessibilityProvider*>(self)->setOutputMirror(AccessibilityClient::OutputMirror::fromC(*mirror));
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenPlatformAccessibilityTable& getTable() noexcept {
        static constexpr HaylenPlatformAccessibilityTable table{.isWanted = &AccessibilityProvider::isWantedEntry, .update = &AccessibilityProvider::updateEntry, .announce = &AccessibilityProvider::announceEntry, .setOutputMirror = &AccessibilityProvider::setOutputMirrorEntry};
        return table;
    }
};

} // namespace haylen::platform
