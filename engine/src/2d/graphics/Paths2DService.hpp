#pragma once

#include <array>
#include <cstddef>
#include <memory>

#include "haylen/2d/graphics/Path2D.hpp"
#include "haylen/2d/graphics/Paths2DProvider.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/OwnedEntries.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::graphics2d {

class PolygonShapes2DService;

// The provider of `haylen.graphics2d.Paths2D`, which keeps the paths of plugins by their handles, each with its triangles, for `DrawLists2DService` to record them into its lists. A path ends once it is released or its owner ends, while a draw that holds it keeps it.
class Paths2DService final : public Paths2DProvider {
  public:
    // Takes the service whose polygons and morphs the paths trace, which outlives this one.
    explicit Paths2DService(const PolygonShapes2DService& polygonShapes) noexcept : polygons(&polygonShapes) {}

    // Takes the engine, whose kernel turns the owners of the contract into lifetimes, once the plugin starts.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    // Lets go of every path once the plugin stops.
    void stop() {
        paths.clear();
    }

    // Returns the path of a handle, and throws `core::ContractError` with `HAYLEN_RESULT_STALE` for one that was released or whose owner ended.
    [[nodiscard]] const std::shared_ptr<Path2D>& getPath(HaylenHandle path) const;

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const Paths2DClient::Commands& options) override;
    void release(HaylenHandle path) override;
    void setCommands(HaylenHandle path, const Paths2DClient::Commands& commands) override;
    void trace(HaylenHandle path, HaylenHandle shape, math::Rect2D area) override;
    [[nodiscard]] math::Rect2D getBounds(HaylenHandle path) override;
    void readOutlines(HaylenHandle path, float tolerance, HaylenSink outlines) override;

  private:
    // The points that each command takes, in the order of `Path2D::Verb`.
    static constexpr std::array<std::size_t, 6> kPoints{1, 1, 2, 3, 0, 0};

    // Turns the commands of a call into the drafted path, and throws `core::ContractError` with `HAYLEN_RESULT_INVALID` for commands that make none.
    void draft(const Paths2DClient::Commands& commands);
    void draftCommand(Path2D::Verb verb, const HaylenVec2* points, const HaylenGraphics2DPaths2DArc* arc);

    const PolygonShapes2DService* polygons;
    core::Engine* engine = nullptr;
    core::OwnedEntries<std::shared_ptr<Path2D>> paths{[](const std::shared_ptr<Path2D>&) {}};

    // The path that a call makes before another one takes its commands, which keeps its storage between calls.
    Path2D drafted;
};

} // namespace haylen::graphics2d
