// The command "haylen engine contract" generates this file from `engine/contract/terrain3d.json`, and the digest of the rest of the file is `44238715e2f61733331be2897455d9b7273994c2f4a1d9a1f0353b32b662620a`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/3d/terrain/TileSource3DClient.hpp"
#include "haylen/3d/terrain/TileSources3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::terrain3d {

// The base of an implementation of `haylen.terrain3d.TileSources3D`, whose object fills the table of the contract with the functions of the class.
class TileSources3DProvider {
  public:
    virtual ~TileSources3DProvider() = default;

    TileSources3DProvider(const TileSources3DProvider&) = delete;
    TileSources3DProvider& operator=(const TileSources3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] TileSources3DClient getClient() noexcept {
        return TileSources3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static TileSources3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<TileSources3DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] TileSources3DClient getInner() const noexcept {
        return TileSources3DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(std::string_view name, TileSource3DClient source, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle source) = 0;

  protected:
    TileSources3DProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenString name, HaylenObject source, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TileSources3DClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<TileSource3DClient>(source, TileSources3DClient::kName, "add", "source");
            haylen::core::ContractArguments::requireOwner(owner, TileSources3DClient::kName, "add", "owner");
            *result = static_cast<TileSources3DProvider*>(self)->add(haylen::core::ContractValues::fromC(name), TileSource3DClient(source), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle source, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TileSources3DClient::kName, "remove", {}}, [&] { static_cast<TileSources3DProvider*>(self)->remove(source); });
    }

    [[nodiscard]] static const HaylenTerrain3DTileSources3DTable& getTable() noexcept {
        static constexpr HaylenTerrain3DTileSources3DTable table{.add = &TileSources3DProvider::addEntry, .remove = &TileSources3DProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::terrain3d
