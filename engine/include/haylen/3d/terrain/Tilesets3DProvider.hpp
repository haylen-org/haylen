// The command "haylen engine contract" generates this file from `engine/contract/terrain3d.json`, and the digest of the rest of the file is `bc6b92b3755b9bd408b6a86f36aae82f60f14641efe62034480d7aa5e4997a4b`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/3d/terrain/Tilesets3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::terrain3d {

// The base of an implementation of `haylen.terrain3d.Tilesets3D`, whose object fills the table of the contract with the functions of the class.
class Tilesets3DProvider {
  public:
    virtual ~Tilesets3DProvider() = default;

    Tilesets3DProvider(const Tilesets3DProvider&) = delete;
    Tilesets3DProvider& operator=(const Tilesets3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Tilesets3DClient getClient() noexcept {
        return Tilesets3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Tilesets3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Tilesets3DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] Tilesets3DClient getInner() const noexcept {
        return Tilesets3DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual Tilesets3DClient::Tile getDefaults() noexcept = 0;
    [[nodiscard]] virtual HaylenHandle create(HaylenOwner owner, const Tilesets3DClient::Options& options) = 0;
    [[nodiscard]] virtual Tilesets3DClient::Description describe(HaylenHandle tileset) = 0;
    [[nodiscard]] virtual std::int32_t addTile(HaylenHandle tileset, const Tilesets3DClient::Tile& tile) = 0;
    virtual void setTile(HaylenHandle tileset, std::int32_t number, const Tilesets3DClient::Tile& tile) = 0;
    virtual void addModel(HaylenHandle tileset, HaylenHandle model, const Tilesets3DClient::Tile& values) = 0;
    [[nodiscard]] virtual std::int32_t findTile(HaylenHandle tileset, std::string_view name) = 0;
    [[nodiscard]] virtual std::string_view getTileName(HaylenHandle tileset, std::int32_t number) = 0;
    [[nodiscard]] virtual HaylenInstance getInstance(HaylenHandle tileset) = 0;
    [[nodiscard]] virtual HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) = 0;
    virtual void release(HaylenHandle tileset) = 0;

  protected:
    Tilesets3DProvider() = default;

  private:
    HaylenObject inner{};

    static void getDefaultsEntry(void* self, HaylenTerrain3DTilesets3DTile* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, Tilesets3DClient::kName, "getDefaults", {}}, [&]() noexcept { *result = Tilesets3DClient::Tile::toC(static_cast<Tilesets3DProvider*>(self)->getDefaults()); });
    }

    static HaylenResult createEntry(void* self, HaylenOwner owner, const HaylenTerrain3DTilesets3DOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Tilesets3DClient::kName, "create", {{options == nullptr ? nullptr : &options->header, HAYLEN_TERRAIN3D_TILESETS3D_OPTIONS_TYPE, "haylen.terrain3d.Tilesets3D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Tilesets3DProvider*>(self)->getKnownChains(), Tilesets3DClient::kName, "create");
            *result = static_cast<Tilesets3DProvider*>(self)->create(owner, Tilesets3DClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult describeEntry(void* self, HaylenHandle tileset, HaylenTerrain3DTilesets3DDescription* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Tilesets3DClient::kName, "describe", {}}, [&] { *result = Tilesets3DClient::Description::toC(static_cast<Tilesets3DProvider*>(self)->describe(tileset)); });
    }

    static HaylenResult addTileEntry(void* self, HaylenHandle tileset, const HaylenTerrain3DTilesets3DTile* tile, int32_t* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Tilesets3DClient::kName, "addTile", {{tile == nullptr ? nullptr : &tile->header, HAYLEN_TERRAIN3D_TILESETS3D_TILE_TYPE, "haylen.terrain3d.Tilesets3D.Tile"}}}, [&] {
            haylen::core::ContractChain::requireKnown(tile->header.next, static_cast<Tilesets3DProvider*>(self)->getKnownChains(), Tilesets3DClient::kName, "addTile");
            *result = static_cast<Tilesets3DProvider*>(self)->addTile(tileset, Tilesets3DClient::Tile::fromC(*tile));
        });
        // clang-format on
    }

    static HaylenResult setTileEntry(void* self, HaylenHandle tileset, int32_t number, const HaylenTerrain3DTilesets3DTile* tile, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Tilesets3DClient::kName, "setTile", {{tile == nullptr ? nullptr : &tile->header, HAYLEN_TERRAIN3D_TILESETS3D_TILE_TYPE, "haylen.terrain3d.Tilesets3D.Tile"}}}, [&] {
            haylen::core::ContractChain::requireKnown(tile->header.next, static_cast<Tilesets3DProvider*>(self)->getKnownChains(), Tilesets3DClient::kName, "setTile");
            static_cast<Tilesets3DProvider*>(self)->setTile(tileset, number, Tilesets3DClient::Tile::fromC(*tile));
        });
        // clang-format on
    }

    static HaylenResult addModelEntry(void* self, HaylenHandle tileset, HaylenHandle model, const HaylenTerrain3DTilesets3DTile* values, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Tilesets3DClient::kName, "addModel", {{values == nullptr ? nullptr : &values->header, HAYLEN_TERRAIN3D_TILESETS3D_TILE_TYPE, "haylen.terrain3d.Tilesets3D.Tile"}}}, [&] {
            haylen::core::ContractChain::requireKnown(values->header.next, static_cast<Tilesets3DProvider*>(self)->getKnownChains(), Tilesets3DClient::kName, "addModel");
            static_cast<Tilesets3DProvider*>(self)->addModel(tileset, model, Tilesets3DClient::Tile::fromC(*values));
        });
        // clang-format on
    }

    static HaylenResult findTileEntry(void* self, HaylenHandle tileset, HaylenString name, int32_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Tilesets3DClient::kName, "findTile", {}}, [&] { *result = static_cast<Tilesets3DProvider*>(self)->findTile(tileset, haylen::core::ContractValues::fromC(name)); });
    }

    static HaylenResult getTileNameEntry(void* self, HaylenHandle tileset, int32_t number, HaylenString* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Tilesets3DClient::kName, "getTileName", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<Tilesets3DProvider*>(self)->getTileName(tileset, number)); });
    }

    static HaylenResult getInstanceEntry(void* self, HaylenHandle tileset, HaylenInstance* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Tilesets3DClient::kName, "getInstance", {}}, [&] { *result = static_cast<Tilesets3DProvider*>(self)->getInstance(tileset); });
    }

    static HaylenResult fromInstanceEntry(void* self, HaylenInstance instance, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Tilesets3DClient::kName, "fromInstance", {}}, [&] { *result = static_cast<Tilesets3DProvider*>(self)->fromInstance(instance, owner); });
    }

    static HaylenResult releaseEntry(void* self, HaylenHandle tileset, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Tilesets3DClient::kName, "release", {}}, [&] { static_cast<Tilesets3DProvider*>(self)->release(tileset); });
    }

    [[nodiscard]] static const HaylenTerrain3DTilesets3DTable& getTable() noexcept {
        static constexpr HaylenTerrain3DTilesets3DTable table{.getDefaults = &Tilesets3DProvider::getDefaultsEntry, .create = &Tilesets3DProvider::createEntry, .describe = &Tilesets3DProvider::describeEntry, .addTile = &Tilesets3DProvider::addTileEntry, .setTile = &Tilesets3DProvider::setTileEntry, .addModel = &Tilesets3DProvider::addModelEntry, .findTile = &Tilesets3DProvider::findTileEntry, .getTileName = &Tilesets3DProvider::getTileNameEntry, .getInstance = &Tilesets3DProvider::getInstanceEntry, .fromInstance = &Tilesets3DProvider::fromInstanceEntry, .release = &Tilesets3DProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::terrain3d
