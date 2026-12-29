// The command "haylen engine contract" generates this file from `engine/contract/debug.json`, and the digest of the rest of the file is `2df1bfc838d37dd63bb6c8673158993616ce8e67b41ad547ec3189f0b43a0067`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/debug/DebugDrawClient.hpp"
#include "haylen/debug/DrawerClient.hpp"
#include "haylen/debug/DrawingsClient.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::debug {

// The base of an implementation of `haylen.debug.Drawings`, whose object fills the table of the contract with the functions of the class.
class DrawingsProvider {
  public:
    virtual ~DrawingsProvider() = default;

    DrawingsProvider(const DrawingsProvider&) = delete;
    DrawingsProvider& operator=(const DrawingsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] DrawingsClient getClient() noexcept {
        return DrawingsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static DrawingsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<DrawingsProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] DrawingsClient getInner() const noexcept {
        return DrawingsClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(std::string_view name, DrawerClient drawer, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle drawer) = 0;
    virtual void enable(std::string_view name) noexcept = 0;
    virtual void disable(std::string_view name) noexcept = 0;
    [[nodiscard]] virtual bool isEnabled(std::string_view name) noexcept = 0;
    virtual void toggle() noexcept = 0;
    virtual void draw(DebugDrawClient target) = 0;
    virtual void drawLabel(haylen::math::Vec2 position, std::string_view text, float size, haylen::math::Color color) noexcept = 0;

  protected:
    DrawingsProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenString name, HaylenObject drawer, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DrawingsClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<DrawerClient>(drawer, DrawingsClient::kName, "add", "drawer");
            haylen::core::ContractArguments::requireOwner(owner, DrawingsClient::kName, "add", "owner");
            *result = static_cast<DrawingsProvider*>(self)->add(haylen::core::ContractValues::fromC(name), DrawerClient(drawer), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle drawer, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DrawingsClient::kName, "remove", {}}, [&] { static_cast<DrawingsProvider*>(self)->remove(drawer); });
    }

    static void enableEntry(void* self, HaylenString name) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, DrawingsClient::kName, "enable", {}}, [&]() noexcept { static_cast<DrawingsProvider*>(self)->enable(haylen::core::ContractValues::fromC(name)); });
    }

    static void disableEntry(void* self, HaylenString name) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, DrawingsClient::kName, "disable", {}}, [&]() noexcept { static_cast<DrawingsProvider*>(self)->disable(haylen::core::ContractValues::fromC(name)); });
    }

    static bool isEnabledEntry(void* self, HaylenString name) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, DrawingsClient::kName, "isEnabled", {}}, [&]() noexcept { return static_cast<DrawingsProvider*>(self)->isEnabled(haylen::core::ContractValues::fromC(name)); });
    }

    static void toggleEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, DrawingsClient::kName, "toggle", {}}, [&]() noexcept { static_cast<DrawingsProvider*>(self)->toggle(); });
    }

    static HaylenResult drawEntry(void* self, HaylenObject target, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DrawingsClient::kName, "draw", {}}, [&] {
            haylen::core::ContractArguments::require(target, DrawingsClient::kName, "draw", "target");
            static_cast<DrawingsProvider*>(self)->draw(DebugDrawClient(target));
        });
        // clang-format on
    }

    static void drawLabelEntry(void* self, HaylenVec2 position, HaylenString text, float size, HaylenColor color) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, DrawingsClient::kName, "drawLabel", {}}, [&]() noexcept { static_cast<DrawingsProvider*>(self)->drawLabel(haylen::core::ContractValues::fromC(position), haylen::core::ContractValues::fromC(text), size, haylen::core::ContractValues::fromC(color)); });
    }

    [[nodiscard]] static const HaylenDebugDrawingsTable& getTable() noexcept {
        static constexpr HaylenDebugDrawingsTable table{.add = &DrawingsProvider::addEntry, .remove = &DrawingsProvider::removeEntry, .enable = &DrawingsProvider::enableEntry, .disable = &DrawingsProvider::disableEntry, .isEnabled = &DrawingsProvider::isEnabledEntry, .toggle = &DrawingsProvider::toggleEntry, .draw = &DrawingsProvider::drawEntry, .drawLabel = &DrawingsProvider::drawLabelEntry};
        return table;
    }
};

} // namespace haylen::debug
