// The command "haylen engine contract" generates this file from `engine/contract/procedural3d.json`, and the digest of the rest of the file is `d0bc9a9263be4434cab8ef050767d2855343f92cc2f4c5491cfcd88e890c8548`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/procedural/Generators3DProvider.hpp"
#include "haylen/core/ContractCallback.hpp"

namespace haylen::test {

// A fake of the service `haylen.procedural3d.Generators3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeProcedural3DGenerators3D final : public haylen::procedural3d::Generators3DProvider {
  public:
    struct Answers {
        std::function<void(const haylen::procedural3d::Generators3DClient::Heights& ground, const haylen::procedural3d::Generators3DClient::ErosionOptions& options, HaylenOwner owner, HaylenCallback eroded)> erode;
        std::function<void(const haylen::procedural3d::Generators3DClient::TileRules& rules, const haylen::procedural3d::Generators3DClient::CollapseOptions& options, HaylenOwner owner, HaylenCallback collapsed)> collapseTiles;
        std::function<void(const haylen::procedural3d::Generators3DClient::Heights& ground, const haylen::procedural3d::Generators3DClient::BlockOptions& options, HaylenOwner owner, HaylenCallback filled)> fillBlocks;
        std::function<void(const haylen::procedural3d::Generators3DClient::BuildingOptions& options, HaylenOwner owner, HaylenCallback built)> meshBuilding;
        std::function<void(const haylen::procedural3d::Generators3DClient::CityOptions& options, HaylenOwner owner, HaylenCallback planned)> planCity;
        std::function<void(const haylen::procedural3d::Generators3DClient::PlantOptions& options, HaylenOwner owner, HaylenCallback grown)> growPlant;
        std::function<void(const haylen::procedural3d::Generators3DClient::CrownOptions& options, HaylenOwner owner, HaylenCallback grown)> growTree;
        std::function<void(const haylen::procedural3d::Generators3DClient::Tree& tree, const haylen::procedural3d::Generators3DClient::TreeMeshOptions& options, HaylenOwner owner, HaylenCallback built)> meshTree;
        std::function<void(const haylen::procedural3d::Generators3DClient::Blocks& blocks, const haylen::procedural3d::Generators3DClient::BlockMeshOptions& options, HaylenOwner owner, HaylenCallback built)> meshBlocks;
        std::function<void(const haylen::procedural3d::Generators3DClient::Field& field, std::span<const HaylenProcedural3DGenerators3DFieldEdit> edits, HaylenOwner owner, HaylenCallback edited)> editField;
        std::function<void(const haylen::procedural3d::Generators3DClient::Field& field, const haylen::procedural3d::Generators3DClient::SurfaceOptions& options, HaylenOwner owner, HaylenCallback built)> meshSurface;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void erode(const haylen::procedural3d::Generators3DClient::Heights& ground, const haylen::procedural3d::Generators3DClient::ErosionOptions& options, HaylenOwner owner, HaylenCallback eroded) override {
        calls.emplace_back("erode");
        if (answers.erode) {
            answers.erode(ground, options, owner, eroded);
            return;
        }
        haylen::core::ContractCallback(eroded).release();
    }

    void collapseTiles(const haylen::procedural3d::Generators3DClient::TileRules& rules, const haylen::procedural3d::Generators3DClient::CollapseOptions& options, HaylenOwner owner, HaylenCallback collapsed) override {
        calls.emplace_back("collapseTiles");
        if (answers.collapseTiles) {
            answers.collapseTiles(rules, options, owner, collapsed);
            return;
        }
        haylen::core::ContractCallback(collapsed).release();
    }

    void fillBlocks(const haylen::procedural3d::Generators3DClient::Heights& ground, const haylen::procedural3d::Generators3DClient::BlockOptions& options, HaylenOwner owner, HaylenCallback filled) override {
        calls.emplace_back("fillBlocks");
        if (answers.fillBlocks) {
            answers.fillBlocks(ground, options, owner, filled);
            return;
        }
        haylen::core::ContractCallback(filled).release();
    }

    void meshBuilding(const haylen::procedural3d::Generators3DClient::BuildingOptions& options, HaylenOwner owner, HaylenCallback built) override {
        calls.emplace_back("meshBuilding");
        if (answers.meshBuilding) {
            answers.meshBuilding(options, owner, built);
            return;
        }
        haylen::core::ContractCallback(built).release();
    }

    void planCity(const haylen::procedural3d::Generators3DClient::CityOptions& options, HaylenOwner owner, HaylenCallback planned) override {
        calls.emplace_back("planCity");
        if (answers.planCity) {
            answers.planCity(options, owner, planned);
            return;
        }
        haylen::core::ContractCallback(planned).release();
    }

    void growPlant(const haylen::procedural3d::Generators3DClient::PlantOptions& options, HaylenOwner owner, HaylenCallback grown) override {
        calls.emplace_back("growPlant");
        if (answers.growPlant) {
            answers.growPlant(options, owner, grown);
            return;
        }
        haylen::core::ContractCallback(grown).release();
    }

    void growTree(const haylen::procedural3d::Generators3DClient::CrownOptions& options, HaylenOwner owner, HaylenCallback grown) override {
        calls.emplace_back("growTree");
        if (answers.growTree) {
            answers.growTree(options, owner, grown);
            return;
        }
        haylen::core::ContractCallback(grown).release();
    }

    void meshTree(const haylen::procedural3d::Generators3DClient::Tree& tree, const haylen::procedural3d::Generators3DClient::TreeMeshOptions& options, HaylenOwner owner, HaylenCallback built) override {
        calls.emplace_back("meshTree");
        if (answers.meshTree) {
            answers.meshTree(tree, options, owner, built);
            return;
        }
        haylen::core::ContractCallback(built).release();
    }

    void meshBlocks(const haylen::procedural3d::Generators3DClient::Blocks& blocks, const haylen::procedural3d::Generators3DClient::BlockMeshOptions& options, HaylenOwner owner, HaylenCallback built) override {
        calls.emplace_back("meshBlocks");
        if (answers.meshBlocks) {
            answers.meshBlocks(blocks, options, owner, built);
            return;
        }
        haylen::core::ContractCallback(built).release();
    }

    void editField(const haylen::procedural3d::Generators3DClient::Field& field, std::span<const HaylenProcedural3DGenerators3DFieldEdit> edits, HaylenOwner owner, HaylenCallback edited) override {
        calls.emplace_back("editField");
        if (answers.editField) {
            answers.editField(field, edits, owner, edited);
            return;
        }
        haylen::core::ContractCallback(edited).release();
    }

    void meshSurface(const haylen::procedural3d::Generators3DClient::Field& field, const haylen::procedural3d::Generators3DClient::SurfaceOptions& options, HaylenOwner owner, HaylenCallback built) override {
        calls.emplace_back("meshSurface");
        if (answers.meshSurface) {
            answers.meshSurface(field, options, owner, built);
            return;
        }
        haylen::core::ContractCallback(built).release();
    }
};

} // namespace haylen::test
