#pragma once

#include <memory>

#include "2d/graphics/ComponentDrawings2D.hpp"
#include "haylen/2d/graphics/Drawables2DProvider.hpp"
#include "haylen/contract/HaylenContract.h"

namespace haylen::graphics2d {

class DrawLists2DService;

// The provider of `haylen.graphics2d.Drawables2D`, which gives the components of plugins in the group `drawable2d` the draw lists that their nodes show.
class Drawables2DService final : public Drawables2DProvider {
  public:
    explicit Drawables2DService(DrawLists2DService& source) : lists(source) {}

    // The drawings that the pools of the trees read, which outlive the service with them.
    [[nodiscard]] const std::shared_ptr<ComponentDrawings2D>& getDrawings() const noexcept {
        return drawings;
    }

    [[nodiscard]] Drawables2DClient::Drawing getDefaultDrawing() noexcept override;
    void setDrawing(HaylenInstance component, const Drawables2DClient::Drawing& drawing) override;

  private:
    DrawLists2DService& lists;
    std::shared_ptr<ComponentDrawings2D> drawings = std::make_shared<ComponentDrawings2D>();
};

} // namespace haylen::graphics2d
