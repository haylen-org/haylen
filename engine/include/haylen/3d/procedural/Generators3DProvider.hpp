// The command "haylen engine contract" generates this file from `engine/contract/procedural3d.json`, and the digest of the rest of the file is `a82f1ecc09ae076de3a2cdbcc9e471cb4ca37c4e22d18293b40d3b9ad4436b72`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/3d/procedural/Generators3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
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

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] Generators3DClient getInner() const noexcept {
        return Generators3DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    // Releases the callbacks and the objects that the structs of a chain hand over, for a call that is refused before the provider runs, which a provider that reads such structs overrides.
    virtual void releaseChain(const HaylenStruct* /*next*/) noexcept {}

    virtual void erode(const Generators3DClient::Heights& ground, const Generators3DClient::ErosionOptions& options, HaylenOwner owner, HaylenCallback eroded) = 0;
    virtual void collapseTiles(const Generators3DClient::TileRules& rules, const Generators3DClient::CollapseOptions& options, HaylenOwner owner, HaylenCallback collapsed) = 0;
    virtual void fillBlocks(const Generators3DClient::Heights& ground, const Generators3DClient::BlockOptions& options, HaylenOwner owner, HaylenCallback filled) = 0;
    virtual void meshBuilding(const Generators3DClient::BuildingOptions& options, HaylenOwner owner, HaylenCallback built) = 0;
    virtual void planCity(const Generators3DClient::CityOptions& options, HaylenOwner owner, HaylenCallback planned) = 0;
    virtual void growPlant(const Generators3DClient::PlantOptions& options, HaylenOwner owner, HaylenCallback grown) = 0;
    virtual void growTree(const Generators3DClient::CrownOptions& options, HaylenOwner owner, HaylenCallback grown) = 0;
    virtual void meshTree(const Generators3DClient::Tree& tree, const Generators3DClient::TreeMeshOptions& options, HaylenOwner owner, HaylenCallback built) = 0;
    virtual void meshBlocks(const Generators3DClient::Blocks& blocks, const Generators3DClient::BlockMeshOptions& options, HaylenOwner owner, HaylenCallback built) = 0;
    virtual void editField(const Generators3DClient::Field& field, std::span<const HaylenProcedural3DGenerators3DFieldEdit> edits, HaylenOwner owner, HaylenCallback edited) = 0;
    virtual void meshSurface(const Generators3DClient::Field& field, const Generators3DClient::SurfaceOptions& options, HaylenOwner owner, HaylenCallback built) = 0;

  protected:
    Generators3DProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult erodeEntry(void* self, const HaylenProcedural3DGenerators3DHeights* ground, const HaylenProcedural3DGenerators3DErosionOptions* options, HaylenOwner owner, HaylenCallback eroded, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Generators3DClient::kName, "erode", {{ground == nullptr ? nullptr : &ground->header, HAYLEN_PROCEDURAL3D_GENERATORS3D_HEIGHTS_TYPE, "haylen.procedural3d.Generators3D.Heights"}, {options == nullptr ? nullptr : &options->header, HAYLEN_PROCEDURAL3D_GENERATORS3D_EROSION_OPTIONS_TYPE, "haylen.procedural3d.Generators3D.ErosionOptions"}}}, [&]() noexcept {
            if (ground != nullptr && ground->header.type == HAYLEN_PROCEDURAL3D_GENERATORS3D_HEIGHTS_TYPE) {
                static_cast<Generators3DProvider*>(self)->releaseChain(ground->header.next);
            }
            if (options != nullptr && options->header.type == HAYLEN_PROCEDURAL3D_GENERATORS3D_EROSION_OPTIONS_TYPE) {
                static_cast<Generators3DProvider*>(self)->releaseChain(options->header.next);
            }
            haylen::core::ContractArguments::release(eroded);
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(ground->header.next, static_cast<Generators3DProvider*>(self)->getKnownChains(), Generators3DClient::kName, "erode");
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Generators3DProvider*>(self)->getKnownChains(), Generators3DClient::kName, "erode");
            const auto groundValue = Generators3DClient::Heights::fromC(*ground);
            const auto optionsValue = Generators3DClient::ErosionOptions::fromC(*options);
            handed.pass();
            static_cast<Generators3DProvider*>(self)->erode(groundValue, optionsValue, owner, eroded);
        });
        // clang-format on
    }

    static HaylenResult collapseTilesEntry(void* self, const HaylenProcedural3DGenerators3DTileRules* rules, const HaylenProcedural3DGenerators3DCollapseOptions* options, HaylenOwner owner, HaylenCallback collapsed, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Generators3DClient::kName, "collapseTiles", {{rules == nullptr ? nullptr : &rules->header, HAYLEN_PROCEDURAL3D_GENERATORS3D_TILE_RULES_TYPE, "haylen.procedural3d.Generators3D.TileRules"}, {options == nullptr ? nullptr : &options->header, HAYLEN_PROCEDURAL3D_GENERATORS3D_COLLAPSE_OPTIONS_TYPE, "haylen.procedural3d.Generators3D.CollapseOptions"}}}, [&]() noexcept {
            if (rules != nullptr && rules->header.type == HAYLEN_PROCEDURAL3D_GENERATORS3D_TILE_RULES_TYPE) {
                static_cast<Generators3DProvider*>(self)->releaseChain(rules->header.next);
            }
            if (options != nullptr && options->header.type == HAYLEN_PROCEDURAL3D_GENERATORS3D_COLLAPSE_OPTIONS_TYPE) {
                static_cast<Generators3DProvider*>(self)->releaseChain(options->header.next);
            }
            haylen::core::ContractArguments::release(collapsed);
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(rules->header.next, static_cast<Generators3DProvider*>(self)->getKnownChains(), Generators3DClient::kName, "collapseTiles");
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Generators3DProvider*>(self)->getKnownChains(), Generators3DClient::kName, "collapseTiles");
            const auto rulesValue = Generators3DClient::TileRules::fromC(*rules);
            const auto optionsValue = Generators3DClient::CollapseOptions::fromC(*options);
            handed.pass();
            static_cast<Generators3DProvider*>(self)->collapseTiles(rulesValue, optionsValue, owner, collapsed);
        });
        // clang-format on
    }

    static HaylenResult fillBlocksEntry(void* self, const HaylenProcedural3DGenerators3DHeights* ground, const HaylenProcedural3DGenerators3DBlockOptions* options, HaylenOwner owner, HaylenCallback filled, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Generators3DClient::kName, "fillBlocks", {{ground == nullptr ? nullptr : &ground->header, HAYLEN_PROCEDURAL3D_GENERATORS3D_HEIGHTS_TYPE, "haylen.procedural3d.Generators3D.Heights"}, {options == nullptr ? nullptr : &options->header, HAYLEN_PROCEDURAL3D_GENERATORS3D_BLOCK_OPTIONS_TYPE, "haylen.procedural3d.Generators3D.BlockOptions"}}}, [&]() noexcept {
            if (ground != nullptr && ground->header.type == HAYLEN_PROCEDURAL3D_GENERATORS3D_HEIGHTS_TYPE) {
                static_cast<Generators3DProvider*>(self)->releaseChain(ground->header.next);
            }
            if (options != nullptr && options->header.type == HAYLEN_PROCEDURAL3D_GENERATORS3D_BLOCK_OPTIONS_TYPE) {
                static_cast<Generators3DProvider*>(self)->releaseChain(options->header.next);
            }
            haylen::core::ContractArguments::release(filled);
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(ground->header.next, static_cast<Generators3DProvider*>(self)->getKnownChains(), Generators3DClient::kName, "fillBlocks");
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Generators3DProvider*>(self)->getKnownChains(), Generators3DClient::kName, "fillBlocks");
            const auto groundValue = Generators3DClient::Heights::fromC(*ground);
            const auto optionsValue = Generators3DClient::BlockOptions::fromC(*options);
            handed.pass();
            static_cast<Generators3DProvider*>(self)->fillBlocks(groundValue, optionsValue, owner, filled);
        });
        // clang-format on
    }

    static HaylenResult meshBuildingEntry(void* self, const HaylenProcedural3DGenerators3DBuildingOptions* options, HaylenOwner owner, HaylenCallback built, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Generators3DClient::kName, "meshBuilding", {{options == nullptr ? nullptr : &options->header, HAYLEN_PROCEDURAL3D_GENERATORS3D_BUILDING_OPTIONS_TYPE, "haylen.procedural3d.Generators3D.BuildingOptions"}}}, [&]() noexcept {
            if (options != nullptr && options->header.type == HAYLEN_PROCEDURAL3D_GENERATORS3D_BUILDING_OPTIONS_TYPE) {
                static_cast<Generators3DProvider*>(self)->releaseChain(options->header.next);
            }
            haylen::core::ContractArguments::release(built);
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Generators3DProvider*>(self)->getKnownChains(), Generators3DClient::kName, "meshBuilding");
            const auto optionsValue = Generators3DClient::BuildingOptions::fromC(*options);
            handed.pass();
            static_cast<Generators3DProvider*>(self)->meshBuilding(optionsValue, owner, built);
        });
        // clang-format on
    }

    static HaylenResult planCityEntry(void* self, const HaylenProcedural3DGenerators3DCityOptions* options, HaylenOwner owner, HaylenCallback planned, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Generators3DClient::kName, "planCity", {{options == nullptr ? nullptr : &options->header, HAYLEN_PROCEDURAL3D_GENERATORS3D_CITY_OPTIONS_TYPE, "haylen.procedural3d.Generators3D.CityOptions"}}}, [&]() noexcept {
            if (options != nullptr && options->header.type == HAYLEN_PROCEDURAL3D_GENERATORS3D_CITY_OPTIONS_TYPE) {
                static_cast<Generators3DProvider*>(self)->releaseChain(options->header.next);
            }
            haylen::core::ContractArguments::release(planned);
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Generators3DProvider*>(self)->getKnownChains(), Generators3DClient::kName, "planCity");
            const auto optionsValue = Generators3DClient::CityOptions::fromC(*options);
            handed.pass();
            static_cast<Generators3DProvider*>(self)->planCity(optionsValue, owner, planned);
        });
        // clang-format on
    }

    static HaylenResult growPlantEntry(void* self, const HaylenProcedural3DGenerators3DPlantOptions* options, HaylenOwner owner, HaylenCallback grown, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Generators3DClient::kName, "growPlant", {{options == nullptr ? nullptr : &options->header, HAYLEN_PROCEDURAL3D_GENERATORS3D_PLANT_OPTIONS_TYPE, "haylen.procedural3d.Generators3D.PlantOptions"}}}, [&]() noexcept {
            if (options != nullptr && options->header.type == HAYLEN_PROCEDURAL3D_GENERATORS3D_PLANT_OPTIONS_TYPE) {
                static_cast<Generators3DProvider*>(self)->releaseChain(options->header.next);
            }
            haylen::core::ContractArguments::release(grown);
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Generators3DProvider*>(self)->getKnownChains(), Generators3DClient::kName, "growPlant");
            const auto optionsValue = Generators3DClient::PlantOptions::fromC(*options);
            handed.pass();
            static_cast<Generators3DProvider*>(self)->growPlant(optionsValue, owner, grown);
        });
        // clang-format on
    }

    static HaylenResult growTreeEntry(void* self, const HaylenProcedural3DGenerators3DCrownOptions* options, HaylenOwner owner, HaylenCallback grown, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Generators3DClient::kName, "growTree", {{options == nullptr ? nullptr : &options->header, HAYLEN_PROCEDURAL3D_GENERATORS3D_CROWN_OPTIONS_TYPE, "haylen.procedural3d.Generators3D.CrownOptions"}}}, [&]() noexcept {
            if (options != nullptr && options->header.type == HAYLEN_PROCEDURAL3D_GENERATORS3D_CROWN_OPTIONS_TYPE) {
                static_cast<Generators3DProvider*>(self)->releaseChain(options->header.next);
            }
            haylen::core::ContractArguments::release(grown);
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Generators3DProvider*>(self)->getKnownChains(), Generators3DClient::kName, "growTree");
            const auto optionsValue = Generators3DClient::CrownOptions::fromC(*options);
            handed.pass();
            static_cast<Generators3DProvider*>(self)->growTree(optionsValue, owner, grown);
        });
        // clang-format on
    }

    static HaylenResult meshTreeEntry(void* self, const HaylenProcedural3DGenerators3DTree* tree, const HaylenProcedural3DGenerators3DTreeMeshOptions* options, HaylenOwner owner, HaylenCallback built, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Generators3DClient::kName, "meshTree", {{tree == nullptr ? nullptr : &tree->header, HAYLEN_PROCEDURAL3D_GENERATORS3D_TREE_TYPE, "haylen.procedural3d.Generators3D.Tree"}, {options == nullptr ? nullptr : &options->header, HAYLEN_PROCEDURAL3D_GENERATORS3D_TREE_MESH_OPTIONS_TYPE, "haylen.procedural3d.Generators3D.TreeMeshOptions"}}}, [&]() noexcept {
            if (tree != nullptr && tree->header.type == HAYLEN_PROCEDURAL3D_GENERATORS3D_TREE_TYPE) {
                static_cast<Generators3DProvider*>(self)->releaseChain(tree->header.next);
            }
            if (options != nullptr && options->header.type == HAYLEN_PROCEDURAL3D_GENERATORS3D_TREE_MESH_OPTIONS_TYPE) {
                static_cast<Generators3DProvider*>(self)->releaseChain(options->header.next);
            }
            haylen::core::ContractArguments::release(built);
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(tree->header.next, static_cast<Generators3DProvider*>(self)->getKnownChains(), Generators3DClient::kName, "meshTree");
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Generators3DProvider*>(self)->getKnownChains(), Generators3DClient::kName, "meshTree");
            const auto treeValue = Generators3DClient::Tree::fromC(*tree);
            const auto optionsValue = Generators3DClient::TreeMeshOptions::fromC(*options);
            handed.pass();
            static_cast<Generators3DProvider*>(self)->meshTree(treeValue, optionsValue, owner, built);
        });
        // clang-format on
    }

    static HaylenResult meshBlocksEntry(void* self, const HaylenProcedural3DGenerators3DBlocks* blocks, const HaylenProcedural3DGenerators3DBlockMeshOptions* options, HaylenOwner owner, HaylenCallback built, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Generators3DClient::kName, "meshBlocks", {{blocks == nullptr ? nullptr : &blocks->header, HAYLEN_PROCEDURAL3D_GENERATORS3D_BLOCKS_TYPE, "haylen.procedural3d.Generators3D.Blocks"}, {options == nullptr ? nullptr : &options->header, HAYLEN_PROCEDURAL3D_GENERATORS3D_BLOCK_MESH_OPTIONS_TYPE, "haylen.procedural3d.Generators3D.BlockMeshOptions"}}}, [&]() noexcept {
            if (blocks != nullptr && blocks->header.type == HAYLEN_PROCEDURAL3D_GENERATORS3D_BLOCKS_TYPE) {
                static_cast<Generators3DProvider*>(self)->releaseChain(blocks->header.next);
            }
            if (options != nullptr && options->header.type == HAYLEN_PROCEDURAL3D_GENERATORS3D_BLOCK_MESH_OPTIONS_TYPE) {
                static_cast<Generators3DProvider*>(self)->releaseChain(options->header.next);
            }
            haylen::core::ContractArguments::release(built);
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(blocks->header.next, static_cast<Generators3DProvider*>(self)->getKnownChains(), Generators3DClient::kName, "meshBlocks");
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Generators3DProvider*>(self)->getKnownChains(), Generators3DClient::kName, "meshBlocks");
            const auto blocksValue = Generators3DClient::Blocks::fromC(*blocks);
            const auto optionsValue = Generators3DClient::BlockMeshOptions::fromC(*options);
            handed.pass();
            static_cast<Generators3DProvider*>(self)->meshBlocks(blocksValue, optionsValue, owner, built);
        });
        // clang-format on
    }

    static HaylenResult editFieldEntry(void* self, const HaylenProcedural3DGenerators3DField* field, const HaylenProcedural3DGenerators3DFieldEdit* edits, size_t editsCount, HaylenOwner owner, HaylenCallback edited, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Generators3DClient::kName, "editField", {{field == nullptr ? nullptr : &field->header, HAYLEN_PROCEDURAL3D_GENERATORS3D_FIELD_TYPE, "haylen.procedural3d.Generators3D.Field"}}}, [&]() noexcept {
            if (field != nullptr && field->header.type == HAYLEN_PROCEDURAL3D_GENERATORS3D_FIELD_TYPE) {
                static_cast<Generators3DProvider*>(self)->releaseChain(field->header.next);
            }
            haylen::core::ContractArguments::release(edited);
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(field->header.next, static_cast<Generators3DProvider*>(self)->getKnownChains(), Generators3DClient::kName, "editField");
            const auto fieldValue = Generators3DClient::Field::fromC(*field);
            handed.pass();
            static_cast<Generators3DProvider*>(self)->editField(fieldValue, editsCount == 0 ? std::span<const HaylenProcedural3DGenerators3DFieldEdit>() : std::span<const HaylenProcedural3DGenerators3DFieldEdit>(edits, editsCount), owner, edited);
        });
        // clang-format on
    }

    static HaylenResult meshSurfaceEntry(void* self, const HaylenProcedural3DGenerators3DField* field, const HaylenProcedural3DGenerators3DSurfaceOptions* options, HaylenOwner owner, HaylenCallback built, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Generators3DClient::kName, "meshSurface", {{field == nullptr ? nullptr : &field->header, HAYLEN_PROCEDURAL3D_GENERATORS3D_FIELD_TYPE, "haylen.procedural3d.Generators3D.Field"}, {options == nullptr ? nullptr : &options->header, HAYLEN_PROCEDURAL3D_GENERATORS3D_SURFACE_OPTIONS_TYPE, "haylen.procedural3d.Generators3D.SurfaceOptions"}}}, [&]() noexcept {
            if (field != nullptr && field->header.type == HAYLEN_PROCEDURAL3D_GENERATORS3D_FIELD_TYPE) {
                static_cast<Generators3DProvider*>(self)->releaseChain(field->header.next);
            }
            if (options != nullptr && options->header.type == HAYLEN_PROCEDURAL3D_GENERATORS3D_SURFACE_OPTIONS_TYPE) {
                static_cast<Generators3DProvider*>(self)->releaseChain(options->header.next);
            }
            haylen::core::ContractArguments::release(built);
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(field->header.next, static_cast<Generators3DProvider*>(self)->getKnownChains(), Generators3DClient::kName, "meshSurface");
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Generators3DProvider*>(self)->getKnownChains(), Generators3DClient::kName, "meshSurface");
            const auto fieldValue = Generators3DClient::Field::fromC(*field);
            const auto optionsValue = Generators3DClient::SurfaceOptions::fromC(*options);
            handed.pass();
            static_cast<Generators3DProvider*>(self)->meshSurface(fieldValue, optionsValue, owner, built);
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenProcedural3DGenerators3DTable& getTable() noexcept {
        static constexpr HaylenProcedural3DGenerators3DTable table{.erode = &Generators3DProvider::erodeEntry, .collapseTiles = &Generators3DProvider::collapseTilesEntry, .fillBlocks = &Generators3DProvider::fillBlocksEntry, .meshBuilding = &Generators3DProvider::meshBuildingEntry, .planCity = &Generators3DProvider::planCityEntry, .growPlant = &Generators3DProvider::growPlantEntry, .growTree = &Generators3DProvider::growTreeEntry, .meshTree = &Generators3DProvider::meshTreeEntry, .meshBlocks = &Generators3DProvider::meshBlocksEntry, .editField = &Generators3DProvider::editFieldEntry, .meshSurface = &Generators3DProvider::meshSurfaceEntry};
        return table;
    }
};

} // namespace haylen::procedural3d
