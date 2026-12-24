#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "3d/procedural/GeneratorAnswers3D.hpp"
#include "3d/procedural/GeneratorInputs3D.hpp"
#include "3d/procedural/MeshInputs3D.hpp"
#include "core/PendingCallbacks.hpp"
#include "haylen/3d/procedural/DistanceField3D.hpp"
#include "haylen/3d/procedural/Erosion3D.hpp"
#include "haylen/3d/procedural/Generators3DClient.hpp"
#include "haylen/3d/procedural/Generators3DProvider.hpp"
#include "haylen/3d/procedural/TileGrid3D.hpp"
#include "haylen/3d/procedural/VoxelVolume3D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/LifetimeSource.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::procedural3d {

// The provider of `haylen.procedural3d.Generators3D`, which makes ground, tiles, blocks, buildings, cities, trees and solids for plugins on the workers and answers each call on the frame thread.
class Generators3DService final : public Generators3DProvider {
  public:
    void start(core::Engine& owner) noexcept;

    // Lets go of every callback that waits, whose work answers nobody.
    void stop();

    void erode(const Generators3DClient::Heights& ground, const Generators3DClient::ErosionOptions& options, HaylenOwner owner, HaylenCallback eroded) override;
    void collapseTiles(const Generators3DClient::TileRules& rules, const Generators3DClient::CollapseOptions& options, HaylenOwner owner, HaylenCallback collapsed) override;
    void fillBlocks(const Generators3DClient::Heights& ground, const Generators3DClient::BlockOptions& options, HaylenOwner owner, HaylenCallback filled) override;
    void meshBuilding(const Generators3DClient::BuildingOptions& options, HaylenOwner owner, HaylenCallback built) override;
    void planCity(const Generators3DClient::CityOptions& options, HaylenOwner owner, HaylenCallback planned) override;
    void growPlant(const Generators3DClient::PlantOptions& options, HaylenOwner owner, HaylenCallback grown) override;
    void growTree(const Generators3DClient::CrownOptions& options, HaylenOwner owner, HaylenCallback grown) override;
    void meshTree(const Generators3DClient::Tree& tree, const Generators3DClient::TreeMeshOptions& options, HaylenOwner owner, HaylenCallback built) override;
    void meshBlocks(const Generators3DClient::Blocks& blocks, const Generators3DClient::BlockMeshOptions& options, HaylenOwner owner, HaylenCallback built) override;
    void editField(const Generators3DClient::Field& field, std::span<const HaylenProcedural3DGenerators3DFieldEdit> edits, HaylenOwner owner, HaylenCallback edited) override;
    void meshSurface(const Generators3DClient::Field& field, const Generators3DClient::SurfaceOptions& options, HaylenOwner owner, HaylenCallback built) override;

  private:
    // The heights of a ground after its erosion, with what each one lost and gained.
    struct Worn {
        std::vector<float> heights{};
        Erosion3D::Marks marks{};
    };

    // Runs the work on the task pool under the owner of the call, and hands its result to `answer(waiting, result)` on the frame thread while the callback still waits.
    template <typename Work, typename Answer> void run(HaylenHandle waiting, HaylenOwner owner, Work work, Answer answer);

    // Runs the work that `prepare()` makes of the options of a call, which returns a geometry or the wood of a tree, and answers with its lists.
    template <typename Prepare> void build(HaylenCallback built, HaylenOwner owner, const Prepare& prepare);
    template <typename Prepare> void grow(HaylenCallback grown, HaylenOwner owner, const Prepare& prepare);

    void answerGrid(HaylenHandle waiting, const core::JobSystem::Result<std::optional<TileGrid3D>>& result);

    // Applies the edits to a field and joins the boxes that they changed.
    [[nodiscard]] static GeneratorAnswers3D::Samples edit(const MeshInputs3D::Field& input, std::span<const DistanceField3D::Edit> edits);

    // Fills a volume with the ground and the veins of the box and returns the blocks of the box alone.
    [[nodiscard]] static std::vector<std::int32_t> fill(const GeneratorInputs3D::Ground& ground, const GeneratorInputs3D::BlockBox& box);

    // Copies the part of a chunk that the box holds into the blocks of the box.
    static void copyChunk(const VoxelVolume3D& volume, const spatial3d::Cell& chunk, const spatial3d::Cell& first, const spatial3d::Cell& size, std::span<std::int32_t> blocks);

    core::Engine* engine = nullptr;
    core::PendingCallbacks callbacks;
    core::LifetimeSource alive;
};

} // namespace haylen::procedural3d
