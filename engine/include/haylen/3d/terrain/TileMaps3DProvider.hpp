// The command "haylen engine contract" generates this file from `engine/contract/terrain3d.json`, and the digest of the rest of the file is `d5067a7fd0edbea338d6bba6c813aeca48939002c4444e7d4f724959c14c6ce7`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/3d/terrain/TileMaps3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::terrain3d {

// The base of an implementation of `haylen.terrain3d.TileMaps3D`, whose object fills the table of the contract with the functions of the class.
class TileMaps3DProvider {
  public:
    virtual ~TileMaps3DProvider() = default;

    TileMaps3DProvider(const TileMaps3DProvider&) = delete;
    TileMaps3DProvider& operator=(const TileMaps3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] TileMaps3DClient getClient() noexcept {
        return TileMaps3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static TileMaps3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<TileMaps3DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] TileMaps3DClient getInner() const noexcept {
        return TileMaps3DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle create(HaylenOwner owner, const TileMaps3DClient::Options& options) = 0;
    virtual void setOfComponent(HaylenHandle map, std::uint64_t tree, std::uint64_t node) = 0;
    [[nodiscard]] virtual HaylenHandle getOfComponent(std::uint64_t tree, std::uint64_t node, HaylenOwner owner) = 0;
    [[nodiscard]] virtual TileMaps3DClient::Description describe(HaylenHandle map) = 0;
    [[nodiscard]] virtual HaylenHandle getTileset(HaylenHandle map, HaylenOwner owner) = 0;
    [[nodiscard]] virtual TileMaps3DClient::Hit raycast(HaylenHandle map, haylen::math::Vec3 origin, haylen::math::Vec3 direction, float maxDistance) = 0;
    virtual void readCells(HaylenHandle map, const TileMaps3DClient::Region& region, const TileMaps3DClient::Cells& cells) = 0;
    virtual void writeCells(HaylenHandle map, const TileMaps3DClient::Region& region, const TileMaps3DClient::Cells& cells) = 0;
    [[nodiscard]] virtual HaylenInstance getInstance(HaylenHandle map) = 0;
    [[nodiscard]] virtual HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) = 0;
    virtual void release(HaylenHandle map) = 0;

  protected:
    TileMaps3DProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult createEntry(void* self, HaylenOwner owner, const HaylenTerrain3DTileMaps3DOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TileMaps3DClient::kName, "create", {{options == nullptr ? nullptr : &options->header, HAYLEN_TERRAIN3D_TILE_MAPS3D_OPTIONS_TYPE, "haylen.terrain3d.TileMaps3D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<TileMaps3DProvider*>(self)->getKnownChains(), TileMaps3DClient::kName, "create");
            *result = static_cast<TileMaps3DProvider*>(self)->create(owner, TileMaps3DClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult setOfComponentEntry(void* self, HaylenHandle map, uint64_t tree, uint64_t node, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TileMaps3DClient::kName, "setOfComponent", {}}, [&] { static_cast<TileMaps3DProvider*>(self)->setOfComponent(map, tree, node); });
    }

    static HaylenResult getOfComponentEntry(void* self, uint64_t tree, uint64_t node, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TileMaps3DClient::kName, "getOfComponent", {}}, [&] { *result = static_cast<TileMaps3DProvider*>(self)->getOfComponent(tree, node, owner); });
    }

    static HaylenResult describeEntry(void* self, HaylenHandle map, HaylenTerrain3DTileMaps3DDescription* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TileMaps3DClient::kName, "describe", {}}, [&] { *result = TileMaps3DClient::Description::toC(static_cast<TileMaps3DProvider*>(self)->describe(map)); });
    }

    static HaylenResult getTilesetEntry(void* self, HaylenHandle map, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TileMaps3DClient::kName, "getTileset", {}}, [&] { *result = static_cast<TileMaps3DProvider*>(self)->getTileset(map, owner); });
    }

    static HaylenResult raycastEntry(void* self, HaylenHandle map, HaylenVec3 origin, HaylenVec3 direction, float maxDistance, HaylenTerrain3DTileMaps3DHit* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TileMaps3DClient::kName, "raycast", {}}, [&] { *result = TileMaps3DClient::Hit::toC(static_cast<TileMaps3DProvider*>(self)->raycast(map, haylen::core::ContractValues::fromC(origin), haylen::core::ContractValues::fromC(direction), maxDistance)); });
    }

    static HaylenResult readCellsEntry(void* self, HaylenHandle map, const HaylenTerrain3DTileMaps3DRegion* region, const HaylenTerrain3DTileMaps3DCells* cells, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TileMaps3DClient::kName, "readCells", {{region == nullptr ? nullptr : &region->header, HAYLEN_TERRAIN3D_TILE_MAPS3D_REGION_TYPE, "haylen.terrain3d.TileMaps3D.Region"}, {cells == nullptr ? nullptr : &cells->header, HAYLEN_TERRAIN3D_TILE_MAPS3D_CELLS_TYPE, "haylen.terrain3d.TileMaps3D.Cells"}}}, [&] {
            haylen::core::ContractChain::requireKnown(region->header.next, static_cast<TileMaps3DProvider*>(self)->getKnownChains(), TileMaps3DClient::kName, "readCells");
            haylen::core::ContractChain::requireKnown(cells->header.next, static_cast<TileMaps3DProvider*>(self)->getKnownChains(), TileMaps3DClient::kName, "readCells");
            static_cast<TileMaps3DProvider*>(self)->readCells(map, TileMaps3DClient::Region::fromC(*region), TileMaps3DClient::Cells::fromC(*cells));
        });
        // clang-format on
    }

    static HaylenResult writeCellsEntry(void* self, HaylenHandle map, const HaylenTerrain3DTileMaps3DRegion* region, const HaylenTerrain3DTileMaps3DCells* cells, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TileMaps3DClient::kName, "writeCells", {{region == nullptr ? nullptr : &region->header, HAYLEN_TERRAIN3D_TILE_MAPS3D_REGION_TYPE, "haylen.terrain3d.TileMaps3D.Region"}, {cells == nullptr ? nullptr : &cells->header, HAYLEN_TERRAIN3D_TILE_MAPS3D_CELLS_TYPE, "haylen.terrain3d.TileMaps3D.Cells"}}}, [&] {
            haylen::core::ContractChain::requireKnown(region->header.next, static_cast<TileMaps3DProvider*>(self)->getKnownChains(), TileMaps3DClient::kName, "writeCells");
            haylen::core::ContractChain::requireKnown(cells->header.next, static_cast<TileMaps3DProvider*>(self)->getKnownChains(), TileMaps3DClient::kName, "writeCells");
            static_cast<TileMaps3DProvider*>(self)->writeCells(map, TileMaps3DClient::Region::fromC(*region), TileMaps3DClient::Cells::fromC(*cells));
        });
        // clang-format on
    }

    static HaylenResult getInstanceEntry(void* self, HaylenHandle map, HaylenInstance* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TileMaps3DClient::kName, "getInstance", {}}, [&] { *result = static_cast<TileMaps3DProvider*>(self)->getInstance(map); });
    }

    static HaylenResult fromInstanceEntry(void* self, HaylenInstance instance, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TileMaps3DClient::kName, "fromInstance", {}}, [&] { *result = static_cast<TileMaps3DProvider*>(self)->fromInstance(instance, owner); });
    }

    static HaylenResult releaseEntry(void* self, HaylenHandle map, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TileMaps3DClient::kName, "release", {}}, [&] { static_cast<TileMaps3DProvider*>(self)->release(map); });
    }

    [[nodiscard]] static const HaylenTerrain3DTileMaps3DTable& getTable() noexcept {
        static constexpr HaylenTerrain3DTileMaps3DTable table{.create = &TileMaps3DProvider::createEntry, .setOfComponent = &TileMaps3DProvider::setOfComponentEntry, .getOfComponent = &TileMaps3DProvider::getOfComponentEntry, .describe = &TileMaps3DProvider::describeEntry, .getTileset = &TileMaps3DProvider::getTilesetEntry, .raycast = &TileMaps3DProvider::raycastEntry, .readCells = &TileMaps3DProvider::readCellsEntry, .writeCells = &TileMaps3DProvider::writeCellsEntry, .getInstance = &TileMaps3DProvider::getInstanceEntry, .fromInstance = &TileMaps3DProvider::fromInstanceEntry, .release = &TileMaps3DProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::terrain3d
