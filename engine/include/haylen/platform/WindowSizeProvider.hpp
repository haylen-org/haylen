// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `743a1f60ca8c1603b8a9318bbfa86d9ca231f5b1fc66ddf57f5e6912832556b9`.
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

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static WindowSizeProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<WindowSizeProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] WindowSizeClient getInner() const noexcept {
        return WindowSizeClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void requestSize(haylen::math::Vec2 points) noexcept = 0;

  protected:
    WindowSizeProvider() = default;

  private:
    HaylenObject inner{};

    static void requestSizeEntry(void* self, HaylenVec2 points) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, WindowSizeClient::kName, "requestSize", {}}, [&]() noexcept { static_cast<WindowSizeProvider*>(self)->requestSize(haylen::core::ContractValues::fromC(points)); });
    }

    [[nodiscard]] static const HaylenPlatformWindowSizeTable& getTable() noexcept {
        static constexpr HaylenPlatformWindowSizeTable table{.requestSize = &WindowSizeProvider::requestSizeEntry};
        return table;
    }
};

} // namespace haylen::platform
