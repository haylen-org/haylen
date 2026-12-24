#pragma once

#include <memory>

#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/TileMapRenderer2D.hpp"
#include "haylen/2d/graphics/TileMaps2DProvider.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/OwnedEntries.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::graphics2d {

// The provider of `haylen.graphics2d.TileMaps2D`, which draws the Tiled maps of plugins into the open canvas and keeps what each drawing baked by its handle until it is released or its owner ends.
class TileMaps2DService final : public TileMaps2DProvider {
  public:
    explicit TileMaps2DService(Renderer2D& target) noexcept : renderer(target) {}

    // Takes the engine, whose maps and fonts the drawings show, once the plugin starts.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    // Lets every drawing go once the plugin stops.
    void stop() {
        drawings.clear();
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const TileMaps2DClient::Options& options) override;
    void update(HaylenHandle drawing, float seconds) override;
    void draw(HaylenHandle drawing, const TileMaps2DClient::Draw& options) override;
    void release(HaylenHandle drawing) override;

  private:
    // Returns the drawing of a handle, and throws `core::ContractError` with `HAYLEN_RESULT_STALE` for one that was released or whose owner ended.
    [[nodiscard]] TileMapRenderer2D& get(HaylenHandle drawing) const;

    // Returns what the open canvas shows, whose middle the layers with a parallax follow, besides a screen canvas, which has no camera.
    [[nodiscard]] TileMapRenderer2D::View getView() const;

    Renderer2D& renderer;
    core::Engine* engine = nullptr;
    core::OwnedEntries<std::shared_ptr<TileMapRenderer2D>> drawings{[](const std::shared_ptr<TileMapRenderer2D>&) {}};
};

} // namespace haylen::graphics2d
