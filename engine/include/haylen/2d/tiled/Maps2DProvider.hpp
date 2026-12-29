// The command "haylen engine contract" generates this file from `engine/contract/tiled.json`, and the digest of the rest of the file is `52c5a85c31bec16938db7e31db69072fee3073f2a0cc70029bf9772bf4f2fc2b`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/2d/tiled/Maps2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::tiled {

// The base of an implementation of `haylen.tiled.Maps2D`, whose object fills the table of the contract with the functions of the class.
class Maps2DProvider {
  public:
    virtual ~Maps2DProvider() = default;

    Maps2DProvider(const Maps2DProvider&) = delete;
    Maps2DProvider& operator=(const Maps2DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Maps2DClient getClient() noexcept {
        return Maps2DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Maps2DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Maps2DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] Maps2DClient getInner() const noexcept {
        return Maps2DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle load(std::string_view path, HaylenOwner owner) = 0;
    virtual void release(HaylenHandle map) = 0;
    [[nodiscard]] virtual HaylenInstance getInstance(HaylenHandle map) = 0;
    [[nodiscard]] virtual Maps2DClient::Info getInfo(HaylenHandle map) = 0;
    [[nodiscard]] virtual std::uint32_t getTile(HaylenHandle map, std::string_view layer, std::int32_t column, std::int32_t row) = 0;
    virtual void setTile(HaylenHandle map, std::string_view layer, std::int32_t column, std::int32_t row, std::uint32_t gid) = 0;
    virtual void getObjects(HaylenHandle map, std::string_view layer, HaylenSink objects) = 0;
    [[nodiscard]] virtual const haylen::core::Variant& getProperty(HaylenHandle map, std::string_view name) = 0;
    [[nodiscard]] virtual haylen::math::Vec2 cellToWorld(HaylenHandle map, std::int32_t column, std::int32_t row) = 0;
    [[nodiscard]] virtual Maps2DClient::Cell worldToCell(HaylenHandle map, haylen::math::Vec2 position) = 0;

  protected:
    Maps2DProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult loadEntry(void* self, HaylenString path, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Maps2DClient::kName, "load", {}}, [&] { *result = static_cast<Maps2DProvider*>(self)->load(haylen::core::ContractValues::fromC(path), owner); });
    }

    static HaylenResult releaseEntry(void* self, HaylenHandle map, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Maps2DClient::kName, "release", {}}, [&] { static_cast<Maps2DProvider*>(self)->release(map); });
    }

    static HaylenResult getInstanceEntry(void* self, HaylenHandle map, HaylenInstance* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Maps2DClient::kName, "getInstance", {}}, [&] { *result = static_cast<Maps2DProvider*>(self)->getInstance(map); });
    }

    static HaylenResult getInfoEntry(void* self, HaylenHandle map, HaylenTiledMaps2DInfo* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Maps2DClient::kName, "getInfo", {}}, [&] { *result = Maps2DClient::Info::toC(static_cast<Maps2DProvider*>(self)->getInfo(map)); });
    }

    static HaylenResult getTileEntry(void* self, HaylenHandle map, HaylenString layer, int32_t column, int32_t row, uint32_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Maps2DClient::kName, "getTile", {}}, [&] { *result = static_cast<Maps2DProvider*>(self)->getTile(map, haylen::core::ContractValues::fromC(layer), column, row); });
    }

    static HaylenResult setTileEntry(void* self, HaylenHandle map, HaylenString layer, int32_t column, int32_t row, uint32_t gid, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Maps2DClient::kName, "setTile", {}}, [&] { static_cast<Maps2DProvider*>(self)->setTile(map, haylen::core::ContractValues::fromC(layer), column, row, gid); });
    }

    static HaylenResult getObjectsEntry(void* self, HaylenHandle map, HaylenString layer, HaylenSink objects, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Maps2DClient::kName, "getObjects", {}}, [&] { static_cast<Maps2DProvider*>(self)->getObjects(map, haylen::core::ContractValues::fromC(layer), objects); });
    }

    static HaylenResult getPropertyEntry(void* self, HaylenHandle map, HaylenString name, HaylenVariant* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Maps2DClient::kName, "getProperty", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<Maps2DProvider*>(self)->getProperty(map, haylen::core::ContractValues::fromC(name))); });
    }

    static HaylenResult cellToWorldEntry(void* self, HaylenHandle map, int32_t column, int32_t row, HaylenVec2* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Maps2DClient::kName, "cellToWorld", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<Maps2DProvider*>(self)->cellToWorld(map, column, row)); });
    }

    static HaylenResult worldToCellEntry(void* self, HaylenHandle map, HaylenVec2 position, HaylenTiledMaps2DCell* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Maps2DClient::kName, "worldToCell", {}}, [&] { *result = Maps2DClient::Cell::toC(static_cast<Maps2DProvider*>(self)->worldToCell(map, haylen::core::ContractValues::fromC(position))); });
    }

    [[nodiscard]] static const HaylenTiledMaps2DTable& getTable() noexcept {
        static constexpr HaylenTiledMaps2DTable table{.load = &Maps2DProvider::loadEntry, .release = &Maps2DProvider::releaseEntry, .getInstance = &Maps2DProvider::getInstanceEntry, .getInfo = &Maps2DProvider::getInfoEntry, .getTile = &Maps2DProvider::getTileEntry, .setTile = &Maps2DProvider::setTileEntry, .getObjects = &Maps2DProvider::getObjectsEntry, .getProperty = &Maps2DProvider::getPropertyEntry, .cellToWorld = &Maps2DProvider::cellToWorldEntry, .worldToCell = &Maps2DProvider::worldToCellEntry};
        return table;
    }
};

} // namespace haylen::tiled
