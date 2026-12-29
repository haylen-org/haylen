// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `34c97a4a9289bae8dd6bfb9f55d320b8000343c0436491f6950cf3949abbe309`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/platform/DesktopClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.Desktop`, whose object fills the table of the contract with the functions of the class.
class DesktopProvider {
  public:
    virtual ~DesktopProvider() = default;

    DesktopProvider(const DesktopProvider&) = delete;
    DesktopProvider& operator=(const DesktopProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] DesktopClient getClient() noexcept {
        return DesktopClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static DesktopProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<DesktopProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] DesktopClient getInner() const noexcept {
        return DesktopClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void setWindowStyle(const DesktopClient::Style& style) = 0;
    virtual void setWindowBackground(haylen::math::Color color) noexcept = 0;
    virtual void setWindowFrame(haylen::math::Rect2D frame) = 0;
    virtual void setMousePassthrough(DesktopClient::Passthrough mode, std::span<const HaylenPlatformDesktopRegion> regions) = 0;
    virtual void startWindowDrag() = 0;
    [[nodiscard]] virtual DesktopClient::Limits getWindowLimits() noexcept = 0;
    virtual void watchWindow() noexcept = 0;
    virtual void updateWindow() noexcept = 0;

  protected:
    DesktopProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult setWindowStyleEntry(void* self, const HaylenPlatformDesktopStyle* style, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DesktopClient::kName, "setWindowStyle", {{style == nullptr ? nullptr : &style->header, HAYLEN_PLATFORM_DESKTOP_STYLE_TYPE, "haylen.platform.Desktop.Style"}}}, [&] {
            haylen::core::ContractChain::requireKnown(style->header.next, static_cast<DesktopProvider*>(self)->getKnownChains(), DesktopClient::kName, "setWindowStyle");
            static_cast<DesktopProvider*>(self)->setWindowStyle(DesktopClient::Style::fromC(*style));
        });
        // clang-format on
    }

    static void setWindowBackgroundEntry(void* self, HaylenColor color) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, DesktopClient::kName, "setWindowBackground", {}}, [&]() noexcept { static_cast<DesktopProvider*>(self)->setWindowBackground(haylen::core::ContractValues::fromC(color)); });
    }

    static HaylenResult setWindowFrameEntry(void* self, HaylenRect frame, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DesktopClient::kName, "setWindowFrame", {}}, [&] { static_cast<DesktopProvider*>(self)->setWindowFrame(haylen::core::ContractValues::fromC(frame)); });
    }

    static HaylenResult setMousePassthroughEntry(void* self, uint32_t mode, const HaylenPlatformDesktopRegion* regions, size_t regionsCount, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DesktopClient::kName, "setMousePassthrough", {}}, [&] { static_cast<DesktopProvider*>(self)->setMousePassthrough(static_cast<DesktopClient::Passthrough>(mode), regionsCount == 0 ? std::span<const HaylenPlatformDesktopRegion>() : std::span<const HaylenPlatformDesktopRegion>(regions, regionsCount)); });
    }

    static HaylenResult startWindowDragEntry(void* self, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DesktopClient::kName, "startWindowDrag", {}}, [&] { static_cast<DesktopProvider*>(self)->startWindowDrag(); });
    }

    static void getWindowLimitsEntry(void* self, HaylenPlatformDesktopLimits* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, DesktopClient::kName, "getWindowLimits", {}}, [&]() noexcept { *result = DesktopClient::Limits::toC(static_cast<DesktopProvider*>(self)->getWindowLimits()); });
    }

    static void watchWindowEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, DesktopClient::kName, "watchWindow", {}}, [&]() noexcept { static_cast<DesktopProvider*>(self)->watchWindow(); });
    }

    static void updateWindowEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, DesktopClient::kName, "updateWindow", {}}, [&]() noexcept { static_cast<DesktopProvider*>(self)->updateWindow(); });
    }

    [[nodiscard]] static const HaylenPlatformDesktopTable& getTable() noexcept {
        static constexpr HaylenPlatformDesktopTable table{.setWindowStyle = &DesktopProvider::setWindowStyleEntry, .setWindowBackground = &DesktopProvider::setWindowBackgroundEntry, .setWindowFrame = &DesktopProvider::setWindowFrameEntry, .setMousePassthrough = &DesktopProvider::setMousePassthroughEntry, .startWindowDrag = &DesktopProvider::startWindowDragEntry, .getWindowLimits = &DesktopProvider::getWindowLimitsEntry, .watchWindow = &DesktopProvider::watchWindowEntry, .updateWindow = &DesktopProvider::updateWindowEntry};
        return table;
    }
};

} // namespace haylen::platform
