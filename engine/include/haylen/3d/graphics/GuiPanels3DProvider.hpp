// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `d98c66c4b4448b0500402f09fe4b3734637143fc225cc3c5d6093a51bcf69ece`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/3d/graphics/GuiPanels3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// The base of an implementation of `haylen.graphics3d.GuiPanels3D`, whose object fills the table of the contract with the functions of the class.
class GuiPanels3DProvider {
  public:
    virtual ~GuiPanels3DProvider() = default;

    GuiPanels3DProvider(const GuiPanels3DProvider&) = delete;
    GuiPanels3DProvider& operator=(const GuiPanels3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] GuiPanels3DClient getClient() noexcept {
        return GuiPanels3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static GuiPanels3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<GuiPanels3DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] GuiPanels3DClient getInner() const noexcept {
        return GuiPanels3DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle getSurface(std::uint64_t tree, std::uint64_t node, HaylenOwner owner) = 0;
    [[nodiscard]] virtual GuiPanels3DClient::Hit findPoint(std::uint64_t tree, std::uint64_t node, haylen::math::Vec3 origin, haylen::math::Vec3 direction) = 0;
    [[nodiscard]] virtual haylen::math::Vec3 getWorldPoint(std::uint64_t tree, std::uint64_t node, haylen::math::Vec2 point) = 0;

  protected:
    GuiPanels3DProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult getSurfaceEntry(void* self, uint64_t tree, uint64_t node, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GuiPanels3DClient::kName, "getSurface", {}}, [&] { *result = static_cast<GuiPanels3DProvider*>(self)->getSurface(tree, node, owner); });
    }

    static HaylenResult findPointEntry(void* self, uint64_t tree, uint64_t node, HaylenVec3 origin, HaylenVec3 direction, HaylenGraphics3DGuiPanels3DHit* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GuiPanels3DClient::kName, "findPoint", {}}, [&] { *result = GuiPanels3DClient::Hit::toC(static_cast<GuiPanels3DProvider*>(self)->findPoint(tree, node, haylen::core::ContractValues::fromC(origin), haylen::core::ContractValues::fromC(direction))); });
    }

    static HaylenResult getWorldPointEntry(void* self, uint64_t tree, uint64_t node, HaylenVec2 point, HaylenVec3* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GuiPanels3DClient::kName, "getWorldPoint", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<GuiPanels3DProvider*>(self)->getWorldPoint(tree, node, haylen::core::ContractValues::fromC(point))); });
    }

    [[nodiscard]] static const HaylenGraphics3DGuiPanels3DTable& getTable() noexcept {
        static constexpr HaylenGraphics3DGuiPanels3DTable table{.getSurface = &GuiPanels3DProvider::getSurfaceEntry, .findPoint = &GuiPanels3DProvider::findPointEntry, .getWorldPoint = &GuiPanels3DProvider::getWorldPointEntry};
        return table;
    }
};

} // namespace haylen::graphics3d
