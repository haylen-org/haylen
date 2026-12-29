// The command "haylen engine contract" generates this file from `engine/contract/terrain3d.json`, and the digest of the rest of the file is `986a538d6a8a7c89d7d42d4b2500d4225d8bea8eb8466de232d2300736c9b658`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/3d/terrain/Terrains3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::terrain3d {

// The base of an implementation of `haylen.terrain3d.Terrains3D`, whose object fills the table of the contract with the functions of the class.
class Terrains3DProvider {
  public:
    virtual ~Terrains3DProvider() = default;

    Terrains3DProvider(const Terrains3DProvider&) = delete;
    Terrains3DProvider& operator=(const Terrains3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Terrains3DClient getClient() noexcept {
        return Terrains3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Terrains3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Terrains3DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] Terrains3DClient getInner() const noexcept {
        return Terrains3DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle create(HaylenOwner owner, const Terrains3DClient::Options& options) = 0;
    [[nodiscard]] virtual Terrains3DClient::Description describe(HaylenHandle terrain) = 0;
    virtual void setPosition(HaylenHandle terrain, haylen::math::Vec3 position) = 0;
    virtual void setOfComponent(HaylenHandle terrain, std::uint64_t tree, std::uint64_t node) = 0;
    [[nodiscard]] virtual HaylenHandle getOfComponent(std::uint64_t tree, std::uint64_t node, HaylenOwner owner) = 0;
    virtual void setMaterialOfComponent(HaylenHandle material, std::uint64_t tree, std::uint64_t node) = 0;
    virtual void readRegion(HaylenHandle terrain, const Terrains3DClient::Region& region, const Terrains3DClient::Samples& samples) = 0;
    virtual void writeRegion(HaylenHandle terrain, const Terrains3DClient::Region& region, const Terrains3DClient::Samples& samples, const Terrains3DClient::Samples& before) = 0;
    [[nodiscard]] virtual Terrains3DClient::Region findBrushed(HaylenHandle terrain, const Terrains3DClient::Brush& brush) = 0;
    virtual void applyBrush(HaylenHandle terrain, const Terrains3DClient::Brush& brush) = 0;
    [[nodiscard]] virtual float getHeight(HaylenHandle terrain, float x, float z) = 0;
    [[nodiscard]] virtual haylen::math::Vec3 getNormal(HaylenHandle terrain, float x, float z) = 0;
    [[nodiscard]] virtual Terrains3DClient::Hit raycast(HaylenHandle terrain, haylen::math::Vec3 origin, haylen::math::Vec3 direction, float maxDistance) = 0;
    [[nodiscard]] virtual HaylenInstance getInstance(HaylenHandle terrain) = 0;
    [[nodiscard]] virtual HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) = 0;
    virtual void release(HaylenHandle terrain) = 0;

  protected:
    Terrains3DProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult createEntry(void* self, HaylenOwner owner, const HaylenTerrain3DTerrains3DOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Terrains3DClient::kName, "create", {{options == nullptr ? nullptr : &options->header, HAYLEN_TERRAIN3D_TERRAINS3D_OPTIONS_TYPE, "haylen.terrain3d.Terrains3D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Terrains3DProvider*>(self)->getKnownChains(), Terrains3DClient::kName, "create");
            *result = static_cast<Terrains3DProvider*>(self)->create(owner, Terrains3DClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult describeEntry(void* self, HaylenHandle terrain, HaylenTerrain3DTerrains3DDescription* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Terrains3DClient::kName, "describe", {}}, [&] { *result = Terrains3DClient::Description::toC(static_cast<Terrains3DProvider*>(self)->describe(terrain)); });
    }

    static HaylenResult setPositionEntry(void* self, HaylenHandle terrain, HaylenVec3 position, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Terrains3DClient::kName, "setPosition", {}}, [&] { static_cast<Terrains3DProvider*>(self)->setPosition(terrain, haylen::core::ContractValues::fromC(position)); });
    }

    static HaylenResult setOfComponentEntry(void* self, HaylenHandle terrain, uint64_t tree, uint64_t node, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Terrains3DClient::kName, "setOfComponent", {}}, [&] { static_cast<Terrains3DProvider*>(self)->setOfComponent(terrain, tree, node); });
    }

    static HaylenResult getOfComponentEntry(void* self, uint64_t tree, uint64_t node, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Terrains3DClient::kName, "getOfComponent", {}}, [&] { *result = static_cast<Terrains3DProvider*>(self)->getOfComponent(tree, node, owner); });
    }

    static HaylenResult setMaterialOfComponentEntry(void* self, HaylenHandle material, uint64_t tree, uint64_t node, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Terrains3DClient::kName, "setMaterialOfComponent", {}}, [&] { static_cast<Terrains3DProvider*>(self)->setMaterialOfComponent(material, tree, node); });
    }

    static HaylenResult readRegionEntry(void* self, HaylenHandle terrain, const HaylenTerrain3DTerrains3DRegion* region, const HaylenTerrain3DTerrains3DSamples* samples, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Terrains3DClient::kName, "readRegion", {{region == nullptr ? nullptr : &region->header, HAYLEN_TERRAIN3D_TERRAINS3D_REGION_TYPE, "haylen.terrain3d.Terrains3D.Region"}, {samples == nullptr ? nullptr : &samples->header, HAYLEN_TERRAIN3D_TERRAINS3D_SAMPLES_TYPE, "haylen.terrain3d.Terrains3D.Samples"}}}, [&] {
            haylen::core::ContractChain::requireKnown(region->header.next, static_cast<Terrains3DProvider*>(self)->getKnownChains(), Terrains3DClient::kName, "readRegion");
            haylen::core::ContractChain::requireKnown(samples->header.next, static_cast<Terrains3DProvider*>(self)->getKnownChains(), Terrains3DClient::kName, "readRegion");
            static_cast<Terrains3DProvider*>(self)->readRegion(terrain, Terrains3DClient::Region::fromC(*region), Terrains3DClient::Samples::fromC(*samples));
        });
        // clang-format on
    }

    static HaylenResult writeRegionEntry(void* self, HaylenHandle terrain, const HaylenTerrain3DTerrains3DRegion* region, const HaylenTerrain3DTerrains3DSamples* samples, const HaylenTerrain3DTerrains3DSamples* before, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Terrains3DClient::kName, "writeRegion", {{region == nullptr ? nullptr : &region->header, HAYLEN_TERRAIN3D_TERRAINS3D_REGION_TYPE, "haylen.terrain3d.Terrains3D.Region"}, {samples == nullptr ? nullptr : &samples->header, HAYLEN_TERRAIN3D_TERRAINS3D_SAMPLES_TYPE, "haylen.terrain3d.Terrains3D.Samples"}, {before == nullptr ? nullptr : &before->header, HAYLEN_TERRAIN3D_TERRAINS3D_SAMPLES_TYPE, "haylen.terrain3d.Terrains3D.Samples"}}}, [&] {
            haylen::core::ContractChain::requireKnown(region->header.next, static_cast<Terrains3DProvider*>(self)->getKnownChains(), Terrains3DClient::kName, "writeRegion");
            haylen::core::ContractChain::requireKnown(samples->header.next, static_cast<Terrains3DProvider*>(self)->getKnownChains(), Terrains3DClient::kName, "writeRegion");
            haylen::core::ContractChain::requireKnown(before->header.next, static_cast<Terrains3DProvider*>(self)->getKnownChains(), Terrains3DClient::kName, "writeRegion");
            static_cast<Terrains3DProvider*>(self)->writeRegion(terrain, Terrains3DClient::Region::fromC(*region), Terrains3DClient::Samples::fromC(*samples), Terrains3DClient::Samples::fromC(*before));
        });
        // clang-format on
    }

    static HaylenResult findBrushedEntry(void* self, HaylenHandle terrain, const HaylenTerrain3DTerrains3DBrush* brush, HaylenTerrain3DTerrains3DRegion* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Terrains3DClient::kName, "findBrushed", {{brush == nullptr ? nullptr : &brush->header, HAYLEN_TERRAIN3D_TERRAINS3D_BRUSH_TYPE, "haylen.terrain3d.Terrains3D.Brush"}}}, [&] {
            haylen::core::ContractChain::requireKnown(brush->header.next, static_cast<Terrains3DProvider*>(self)->getKnownChains(), Terrains3DClient::kName, "findBrushed");
            *result = Terrains3DClient::Region::toC(static_cast<Terrains3DProvider*>(self)->findBrushed(terrain, Terrains3DClient::Brush::fromC(*brush)));
        });
        // clang-format on
    }

    static HaylenResult applyBrushEntry(void* self, HaylenHandle terrain, const HaylenTerrain3DTerrains3DBrush* brush, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Terrains3DClient::kName, "applyBrush", {{brush == nullptr ? nullptr : &brush->header, HAYLEN_TERRAIN3D_TERRAINS3D_BRUSH_TYPE, "haylen.terrain3d.Terrains3D.Brush"}}}, [&] {
            haylen::core::ContractChain::requireKnown(brush->header.next, static_cast<Terrains3DProvider*>(self)->getKnownChains(), Terrains3DClient::kName, "applyBrush");
            static_cast<Terrains3DProvider*>(self)->applyBrush(terrain, Terrains3DClient::Brush::fromC(*brush));
        });
        // clang-format on
    }

    static HaylenResult getHeightEntry(void* self, HaylenHandle terrain, float x, float z, float* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Terrains3DClient::kName, "getHeight", {}}, [&] { *result = static_cast<Terrains3DProvider*>(self)->getHeight(terrain, x, z); });
    }

    static HaylenResult getNormalEntry(void* self, HaylenHandle terrain, float x, float z, HaylenVec3* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Terrains3DClient::kName, "getNormal", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<Terrains3DProvider*>(self)->getNormal(terrain, x, z)); });
    }

    static HaylenResult raycastEntry(void* self, HaylenHandle terrain, HaylenVec3 origin, HaylenVec3 direction, float maxDistance, HaylenTerrain3DTerrains3DHit* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Terrains3DClient::kName, "raycast", {}}, [&] { *result = Terrains3DClient::Hit::toC(static_cast<Terrains3DProvider*>(self)->raycast(terrain, haylen::core::ContractValues::fromC(origin), haylen::core::ContractValues::fromC(direction), maxDistance)); });
    }

    static HaylenResult getInstanceEntry(void* self, HaylenHandle terrain, HaylenInstance* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Terrains3DClient::kName, "getInstance", {}}, [&] { *result = static_cast<Terrains3DProvider*>(self)->getInstance(terrain); });
    }

    static HaylenResult fromInstanceEntry(void* self, HaylenInstance instance, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Terrains3DClient::kName, "fromInstance", {}}, [&] { *result = static_cast<Terrains3DProvider*>(self)->fromInstance(instance, owner); });
    }

    static HaylenResult releaseEntry(void* self, HaylenHandle terrain, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Terrains3DClient::kName, "release", {}}, [&] { static_cast<Terrains3DProvider*>(self)->release(terrain); });
    }

    [[nodiscard]] static const HaylenTerrain3DTerrains3DTable& getTable() noexcept {
        static constexpr HaylenTerrain3DTerrains3DTable table{.create = &Terrains3DProvider::createEntry, .describe = &Terrains3DProvider::describeEntry, .setPosition = &Terrains3DProvider::setPositionEntry, .setOfComponent = &Terrains3DProvider::setOfComponentEntry, .getOfComponent = &Terrains3DProvider::getOfComponentEntry, .setMaterialOfComponent = &Terrains3DProvider::setMaterialOfComponentEntry, .readRegion = &Terrains3DProvider::readRegionEntry, .writeRegion = &Terrains3DProvider::writeRegionEntry, .findBrushed = &Terrains3DProvider::findBrushedEntry, .applyBrush = &Terrains3DProvider::applyBrushEntry, .getHeight = &Terrains3DProvider::getHeightEntry, .getNormal = &Terrains3DProvider::getNormalEntry, .raycast = &Terrains3DProvider::raycastEntry, .getInstance = &Terrains3DProvider::getInstanceEntry, .fromInstance = &Terrains3DProvider::fromInstanceEntry, .release = &Terrains3DProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::terrain3d
