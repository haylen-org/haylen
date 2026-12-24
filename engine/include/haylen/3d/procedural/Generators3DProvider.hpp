// The command "haylen engine contract" generates this file from `engine/contract/procedural3d.json`, and the digest of the rest of the file is `92b1bde635ce26f498307ffb25113785cdaf836b556e4984efbb54892174c05e`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/3d/procedural/Generators3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::procedural3d {

// The base of an implementation of `haylen.procedural3d.Generators3D`, whose object fills the table of the contract with the functions of the class.
class Generators3DProvider {
  public:
    virtual ~Generators3DProvider() = default;

    Generators3DProvider(const Generators3DProvider&) = delete;
    Generators3DProvider& operator=(const Generators3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Generators3DClient getClient() noexcept {
        return Generators3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Generators3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Generators3DProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void erode(const Generators3DClient::Heights& ground, const Generators3DClient::ErosionOptions& options, HaylenOwner owner, HaylenCallback eroded) = 0;
    virtual void collapseTiles(const Generators3DClient::TileRules& rules, const Generators3DClient::CollapseOptions& options, HaylenOwner owner, HaylenCallback collapsed) = 0;
    virtual void fillBlocks(const Generators3DClient::Heights& ground, const Generators3DClient::BlockOptions& options, HaylenOwner owner, HaylenCallback filled) = 0;

  protected:
    Generators3DProvider() = default;

  private:
    static HaylenResult erodeEntry(void* self, const HaylenProcedural3DGenerators3DHeights* ground, const HaylenProcedural3DGenerators3DErosionOptions* options, HaylenOwner owner, HaylenCallback eroded, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Generators3DClient::kName, "erode", {{ground == nullptr ? nullptr : &ground->header, HAYLEN_PROCEDURAL3D_GENERATORS3D_HEIGHTS_TYPE, "haylen.procedural3d.Generators3D.Heights"}, {options == nullptr ? nullptr : &options->header, HAYLEN_PROCEDURAL3D_GENERATORS3D_EROSION_OPTIONS_TYPE, "haylen.procedural3d.Generators3D.ErosionOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(ground->header.next, static_cast<Generators3DProvider*>(self)->getKnownChains(), Generators3DClient::kName, "erode");
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Generators3DProvider*>(self)->getKnownChains(), Generators3DClient::kName, "erode");
            static_cast<Generators3DProvider*>(self)->erode(Generators3DClient::Heights::fromC(*ground), Generators3DClient::ErosionOptions::fromC(*options), owner, eroded);
        });
        // clang-format on
    }

    static HaylenResult collapseTilesEntry(void* self, const HaylenProcedural3DGenerators3DTileRules* rules, const HaylenProcedural3DGenerators3DCollapseOptions* options, HaylenOwner owner, HaylenCallback collapsed, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Generators3DClient::kName, "collapseTiles", {{rules == nullptr ? nullptr : &rules->header, HAYLEN_PROCEDURAL3D_GENERATORS3D_TILE_RULES_TYPE, "haylen.procedural3d.Generators3D.TileRules"}, {options == nullptr ? nullptr : &options->header, HAYLEN_PROCEDURAL3D_GENERATORS3D_COLLAPSE_OPTIONS_TYPE, "haylen.procedural3d.Generators3D.CollapseOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(rules->header.next, static_cast<Generators3DProvider*>(self)->getKnownChains(), Generators3DClient::kName, "collapseTiles");
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Generators3DProvider*>(self)->getKnownChains(), Generators3DClient::kName, "collapseTiles");
            static_cast<Generators3DProvider*>(self)->collapseTiles(Generators3DClient::TileRules::fromC(*rules), Generators3DClient::CollapseOptions::fromC(*options), owner, collapsed);
        });
        // clang-format on
    }

    static HaylenResult fillBlocksEntry(void* self, const HaylenProcedural3DGenerators3DHeights* ground, const HaylenProcedural3DGenerators3DBlockOptions* options, HaylenOwner owner, HaylenCallback filled, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Generators3DClient::kName, "fillBlocks", {{ground == nullptr ? nullptr : &ground->header, HAYLEN_PROCEDURAL3D_GENERATORS3D_HEIGHTS_TYPE, "haylen.procedural3d.Generators3D.Heights"}, {options == nullptr ? nullptr : &options->header, HAYLEN_PROCEDURAL3D_GENERATORS3D_BLOCK_OPTIONS_TYPE, "haylen.procedural3d.Generators3D.BlockOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(ground->header.next, static_cast<Generators3DProvider*>(self)->getKnownChains(), Generators3DClient::kName, "fillBlocks");
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Generators3DProvider*>(self)->getKnownChains(), Generators3DClient::kName, "fillBlocks");
            static_cast<Generators3DProvider*>(self)->fillBlocks(Generators3DClient::Heights::fromC(*ground), Generators3DClient::BlockOptions::fromC(*options), owner, filled);
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenProcedural3DGenerators3DTable& getTable() noexcept {
        static constexpr HaylenProcedural3DGenerators3DTable table{.erode = &Generators3DProvider::erodeEntry, .collapseTiles = &Generators3DProvider::collapseTilesEntry, .fillBlocks = &Generators3DProvider::fillBlocksEntry};
        return table;
    }
};

} // namespace haylen::procedural3d
