// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `58972af2ebe49dbd3c44a5a4d3cbce9710002570a3bbd4c6c152782b3376b504`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/ui/NavigationEffectClient.hpp"

namespace haylen::ui {

// The base of an implementation of `haylen.ui.NavigationEffect`, whose object fills the table of the contract with the functions of the class.
class NavigationEffectProvider {
  public:
    virtual ~NavigationEffectProvider() = default;

    NavigationEffectProvider(const NavigationEffectProvider&) = delete;
    NavigationEffectProvider& operator=(const NavigationEffectProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] NavigationEffectClient getClient() noexcept {
        return NavigationEffectClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static NavigationEffectProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<NavigationEffectProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual NavigationEffectClient::Pose pose(const NavigationEffectClient::Frame& frame) = 0;

  protected:
    NavigationEffectProvider() = default;

  private:
    static HaylenResult poseEntry(void* self, const HaylenUiNavigationEffectFrame* frame, HaylenUiNavigationEffectPose* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavigationEffectClient::kName, "pose", {{frame == nullptr ? nullptr : &frame->header, HAYLEN_UI_NAVIGATION_EFFECT_FRAME_TYPE, "haylen.ui.NavigationEffect.Frame"}}}, [&] {
            haylen::core::ContractChain::requireKnown(frame->header.next, static_cast<NavigationEffectProvider*>(self)->getKnownChains(), NavigationEffectClient::kName, "pose");
            *result = NavigationEffectClient::Pose::toC(static_cast<NavigationEffectProvider*>(self)->pose(NavigationEffectClient::Frame::fromC(*frame)));
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenUiNavigationEffectTable& getTable() noexcept {
        static constexpr HaylenUiNavigationEffectTable table{.pose = &NavigationEffectProvider::poseEntry};
        return table;
    }
};

} // namespace haylen::ui
