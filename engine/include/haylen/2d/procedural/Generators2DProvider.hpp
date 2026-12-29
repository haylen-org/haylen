// The command "haylen engine contract" generates this file from `engine/contract/procedural2d.json`, and the digest of the rest of the file is `1eb5d05dfe04389160e752593da2388647b8bf9f0f17f099a6b1c2912c2d652a`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/2d/procedural/Generators2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::procedural2d {

// The base of an implementation of `haylen.procedural2d.Generators2D`, whose object fills the table of the contract with the functions of the class.
class Generators2DProvider {
  public:
    virtual ~Generators2DProvider() = default;

    Generators2DProvider(const Generators2DProvider&) = delete;
    Generators2DProvider& operator=(const Generators2DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Generators2DClient getClient() noexcept {
        return Generators2DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Generators2DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Generators2DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] Generators2DClient getInner() const noexcept {
        return Generators2DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual Generators2DClient::Grid generateCave(const Generators2DClient::CaveOptions& options) = 0;
    [[nodiscard]] virtual Generators2DClient::Grid generateWalk(const Generators2DClient::WalkOptions& options) = 0;
    [[nodiscard]] virtual Generators2DClient::Grid generateDungeon(HaylenSink rooms, const Generators2DClient::DungeonOptions& options) = 0;
    [[nodiscard]] virtual Generators2DClient::Grid generateMaze(const Generators2DClient::MazeOptions& options) = 0;
    [[nodiscard]] virtual Generators2DClient::Grid collapse(const Generators2DClient::Grid& sample, const Generators2DClient::CollapseOptions& options) = 0;
    [[nodiscard]] virtual Generators2DClient::Grid autotile(const Generators2DClient::Grid& terrain, const Generators2DClient::AutotileOptions& options) = 0;

  protected:
    Generators2DProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult generateCaveEntry(void* self, const HaylenProcedural2DGenerators2DCaveOptions* options, HaylenProcedural2DGenerators2DGrid* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Generators2DClient::kName, "generateCave", {{options == nullptr ? nullptr : &options->header, HAYLEN_PROCEDURAL2D_GENERATORS2D_CAVE_OPTIONS_TYPE, "haylen.procedural2d.Generators2D.CaveOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Generators2DProvider*>(self)->getKnownChains(), Generators2DClient::kName, "generateCave");
            *result = Generators2DClient::Grid::toC(static_cast<Generators2DProvider*>(self)->generateCave(Generators2DClient::CaveOptions::fromC(*options)));
        });
        // clang-format on
    }

    static HaylenResult generateWalkEntry(void* self, const HaylenProcedural2DGenerators2DWalkOptions* options, HaylenProcedural2DGenerators2DGrid* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Generators2DClient::kName, "generateWalk", {{options == nullptr ? nullptr : &options->header, HAYLEN_PROCEDURAL2D_GENERATORS2D_WALK_OPTIONS_TYPE, "haylen.procedural2d.Generators2D.WalkOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Generators2DProvider*>(self)->getKnownChains(), Generators2DClient::kName, "generateWalk");
            *result = Generators2DClient::Grid::toC(static_cast<Generators2DProvider*>(self)->generateWalk(Generators2DClient::WalkOptions::fromC(*options)));
        });
        // clang-format on
    }

    static HaylenResult generateDungeonEntry(void* self, HaylenSink rooms, const HaylenProcedural2DGenerators2DDungeonOptions* options, HaylenProcedural2DGenerators2DGrid* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Generators2DClient::kName, "generateDungeon", {{options == nullptr ? nullptr : &options->header, HAYLEN_PROCEDURAL2D_GENERATORS2D_DUNGEON_OPTIONS_TYPE, "haylen.procedural2d.Generators2D.DungeonOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Generators2DProvider*>(self)->getKnownChains(), Generators2DClient::kName, "generateDungeon");
            *result = Generators2DClient::Grid::toC(static_cast<Generators2DProvider*>(self)->generateDungeon(rooms, Generators2DClient::DungeonOptions::fromC(*options)));
        });
        // clang-format on
    }

    static HaylenResult generateMazeEntry(void* self, const HaylenProcedural2DGenerators2DMazeOptions* options, HaylenProcedural2DGenerators2DGrid* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Generators2DClient::kName, "generateMaze", {{options == nullptr ? nullptr : &options->header, HAYLEN_PROCEDURAL2D_GENERATORS2D_MAZE_OPTIONS_TYPE, "haylen.procedural2d.Generators2D.MazeOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Generators2DProvider*>(self)->getKnownChains(), Generators2DClient::kName, "generateMaze");
            *result = Generators2DClient::Grid::toC(static_cast<Generators2DProvider*>(self)->generateMaze(Generators2DClient::MazeOptions::fromC(*options)));
        });
        // clang-format on
    }

    static HaylenResult collapseEntry(void* self, const HaylenProcedural2DGenerators2DGrid* sample, const HaylenProcedural2DGenerators2DCollapseOptions* options, HaylenProcedural2DGenerators2DGrid* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Generators2DClient::kName, "collapse", {{sample == nullptr ? nullptr : &sample->header, HAYLEN_PROCEDURAL2D_GENERATORS2D_GRID_TYPE, "haylen.procedural2d.Generators2D.Grid"}, {options == nullptr ? nullptr : &options->header, HAYLEN_PROCEDURAL2D_GENERATORS2D_COLLAPSE_OPTIONS_TYPE, "haylen.procedural2d.Generators2D.CollapseOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(sample->header.next, static_cast<Generators2DProvider*>(self)->getKnownChains(), Generators2DClient::kName, "collapse");
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Generators2DProvider*>(self)->getKnownChains(), Generators2DClient::kName, "collapse");
            *result = Generators2DClient::Grid::toC(static_cast<Generators2DProvider*>(self)->collapse(Generators2DClient::Grid::fromC(*sample), Generators2DClient::CollapseOptions::fromC(*options)));
        });
        // clang-format on
    }

    static HaylenResult autotileEntry(void* self, const HaylenProcedural2DGenerators2DGrid* terrain, const HaylenProcedural2DGenerators2DAutotileOptions* options, HaylenProcedural2DGenerators2DGrid* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Generators2DClient::kName, "autotile", {{terrain == nullptr ? nullptr : &terrain->header, HAYLEN_PROCEDURAL2D_GENERATORS2D_GRID_TYPE, "haylen.procedural2d.Generators2D.Grid"}, {options == nullptr ? nullptr : &options->header, HAYLEN_PROCEDURAL2D_GENERATORS2D_AUTOTILE_OPTIONS_TYPE, "haylen.procedural2d.Generators2D.AutotileOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(terrain->header.next, static_cast<Generators2DProvider*>(self)->getKnownChains(), Generators2DClient::kName, "autotile");
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Generators2DProvider*>(self)->getKnownChains(), Generators2DClient::kName, "autotile");
            *result = Generators2DClient::Grid::toC(static_cast<Generators2DProvider*>(self)->autotile(Generators2DClient::Grid::fromC(*terrain), Generators2DClient::AutotileOptions::fromC(*options)));
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenProcedural2DGenerators2DTable& getTable() noexcept {
        static constexpr HaylenProcedural2DGenerators2DTable table{.generateCave = &Generators2DProvider::generateCaveEntry, .generateWalk = &Generators2DProvider::generateWalkEntry, .generateDungeon = &Generators2DProvider::generateDungeonEntry, .generateMaze = &Generators2DProvider::generateMazeEntry, .collapse = &Generators2DProvider::collapseEntry, .autotile = &Generators2DProvider::autotileEntry};
        return table;
    }
};

} // namespace haylen::procedural2d
