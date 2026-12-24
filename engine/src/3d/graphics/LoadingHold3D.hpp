#pragma once

#include "haylen/3d/graphics/RenderWorld3D.hpp"

namespace haylen::graphics3d {

// The part that tells a render world that a plugin still makes what belongs in it, for as long as the world holds it. It draws nothing.
class LoadingHold3D final : public RenderWorld3D::Part {
  public:
    void prepare(RenderWorld3D&) override {}
    void leave(RenderWorld3D&) noexcept override {}
    [[nodiscard]] bool isLoading() const noexcept override {
        return true;
    }
};

} // namespace haylen::graphics3d
