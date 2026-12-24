#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "3d/procedural/GeneratorInputs3D.hpp"
#include "core/PendingCallbacks.hpp"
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

// The provider of `haylen.procedural3d.Generators3D`, which makes ground, tiles and blocks for plugins on the workers and answers each call on the frame thread.
class Generators3DService final : public Generators3DProvider {
  public:
    void start(core::Engine& owner) noexcept;

    // Lets go of every callback that waits, whose work answers nobody.
    void stop();

    void erode(const Generators3DClient::Heights& ground, const Generators3DClient::ErosionOptions& options, HaylenOwner owner, HaylenCallback eroded) override;
    void collapseTiles(const Generators3DClient::TileRules& rules, const Generators3DClient::CollapseOptions& options, HaylenOwner owner, HaylenCallback collapsed) override;
    void fillBlocks(const Generators3DClient::Heights& ground, const Generators3DClient::BlockOptions& options, HaylenOwner owner, HaylenCallback filled) override;

  private:
    // The heights of a ground after its erosion, with what each one lost and gained.
    struct Worn {
        std::vector<float> heights{};
        Erosion3D::Marks marks{};
    };

    // Runs the work on the task pool under the owner of the call, and hands its result to `answer(waiting, result)` on the frame thread while the callback still waits.
    template <typename Work, typename Answer> void run(HaylenHandle waiting, HaylenOwner owner, Work work, Answer answer);

    void answerGrid(HaylenHandle waiting, const core::JobSystem::Result<std::optional<TileGrid3D>>& result);

    // Fills a volume with the ground and the veins of the box and returns the blocks of the box alone.
    [[nodiscard]] static std::vector<std::int32_t> fill(const GeneratorInputs3D::Ground& ground, const GeneratorInputs3D::BlockBox& box);

    // Copies the part of a chunk that the box holds into the blocks of the box.
    static void copyChunk(const VoxelVolume3D& volume, const spatial3d::Cell& chunk, const spatial3d::Cell& first, const spatial3d::Cell& size, std::span<std::int32_t> blocks);

    core::Engine* engine = nullptr;
    core::PendingCallbacks callbacks;
    core::LifetimeSource alive;
};

} // namespace haylen::procedural3d
