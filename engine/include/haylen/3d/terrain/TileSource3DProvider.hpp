// The command "haylen engine contract" generates this file from `engine/contract/terrain3d.json`, and the digest of the rest of the file is `bc7fed00a0f478f703d8c01659e65ef2125d868eddabf91599bb40aa4cb8f62f`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/3d/terrain/Terrains3DClient.hpp"
#include "haylen/3d/terrain/TileSource3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::terrain3d {

// The base of an implementation of `haylen.terrain3d.TileSource3D`, whose object fills the table of the contract with the functions of the class.
class TileSource3DProvider {
  public:
    virtual ~TileSource3DProvider() = default;

    TileSource3DProvider(const TileSource3DProvider&) = delete;
    TileSource3DProvider& operator=(const TileSource3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] TileSource3DClient getClient() noexcept {
        return TileSource3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static TileSource3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<TileSource3DProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void fill(std::int32_t column, std::int32_t row, const Terrains3DClient::Options& tile, const Terrains3DClient::Samples& samples) = 0;

  protected:
    TileSource3DProvider() = default;

  private:
    static HaylenResult fillEntry(void* self, int32_t column, int32_t row, const HaylenTerrain3DTerrains3DOptions* tile, const HaylenTerrain3DTerrains3DSamples* samples, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Worker, TileSource3DClient::kName, "fill", {{tile == nullptr ? nullptr : &tile->header, HAYLEN_TERRAIN3D_TERRAINS3D_OPTIONS_TYPE, "haylen.terrain3d.Terrains3D.Options"}, {samples == nullptr ? nullptr : &samples->header, HAYLEN_TERRAIN3D_TERRAINS3D_SAMPLES_TYPE, "haylen.terrain3d.Terrains3D.Samples"}}}, [&] {
            haylen::core::ContractChain::requireKnown(tile->header.next, static_cast<TileSource3DProvider*>(self)->getKnownChains(), TileSource3DClient::kName, "fill");
            haylen::core::ContractChain::requireKnown(samples->header.next, static_cast<TileSource3DProvider*>(self)->getKnownChains(), TileSource3DClient::kName, "fill");
            static_cast<TileSource3DProvider*>(self)->fill(column, row, Terrains3DClient::Options::fromC(*tile), Terrains3DClient::Samples::fromC(*samples));
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenTerrain3DTileSource3DTable& getTable() noexcept {
        static constexpr HaylenTerrain3DTileSource3DTable table{.fill = &TileSource3DProvider::fillEntry};
        return table;
    }
};

} // namespace haylen::terrain3d
