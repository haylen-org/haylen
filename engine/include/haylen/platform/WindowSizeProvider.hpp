// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `ad63fe3cc31d214514dc28958ec6e1ef3045a2f85ed894a22d657141020afc5a`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/WindowSizeClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.WindowSize`, whose object fills the table of the contract with the functions of the class.
class WindowSizeProvider {
  public:
    virtual ~WindowSizeProvider() = default;

    WindowSizeProvider(const WindowSizeProvider&) = delete;
    WindowSizeProvider& operator=(const WindowSizeProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] WindowSizeClient getClient() noexcept {
        return WindowSizeClient(getObject());
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void requestSize(math::Vec2 points) noexcept = 0;

  protected:
    WindowSizeProvider() = default;

  private:
    static void requestSizeEntry(void* self, HaylenVec2 points) noexcept {
        core::ContractGuard::call({core::ContractChecks::Thread::Frame, WindowSizeClient::kName, "requestSize", {}}, [&]() noexcept { static_cast<WindowSizeProvider*>(self)->requestSize(core::ContractValues::fromC(points)); });
    }

    [[nodiscard]] static const HaylenPlatformWindowSizeTable& getTable() noexcept {
        static constexpr HaylenPlatformWindowSizeTable table{.requestSize = &WindowSizeProvider::requestSizeEntry};
        return table;
    }
};

} // namespace haylen::platform
