#pragma once

#include <cstdint>
#include <memory>
#include <utility>

#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::graphics3d {

class ModelAtlas3D;

// A model of a `ModelAtlas3D`, whose node plays, turns and changes as that of any other copy of a model, and whose picture the 2D renderer draws. The model stays in its atlas after its handles went, until it is removed. Every function but `isRemoved` and `remove` throws `std::logic_error` once the model is removed or its atlas is destroyed.
class AtlasModel3D final {
  public:
    // How a sprite draws the picture: the area of the texture in pixels, the size in units of the design at which one meter spans `ModelAtlas3D::Options::unitsPerMeter`, and the place of the origin of the model in the picture, from 0 at the left and the top to 1. The area is transparent until the model drew once.
    struct Sprite {
        math::Rect2D source{};
        float width = 0.0F;
        float height = 0.0F;
        float pivotX = 0.5F;
        float pivotY = 0.5F;

        friend bool operator==(const Sprite&, const Sprite&) = default;
    };

    // The root of the copy of the model. A move of it moves the model inside its picture.
    [[nodiscard]] nodes3d::Node3D getNode() const;

    // The page that holds the picture, with its color multiplied by its alpha, and where the picture lies. Both may change when a model comes and when the size of the window does, so a frame reads them before it draws.
    [[nodiscard]] graphics::Texture getTexture() const;
    [[nodiscard]] Sprite getSprite() const;

    // Takes the model out of the atlas, and does nothing for a model that left already.
    void remove();
    [[nodiscard]] bool isRemoved() const noexcept;

    friend bool operator==(const AtlasModel3D&, const AtlasModel3D&) = default;

  private:
    friend class ModelAtlas3D;

    AtlasModel3D(std::shared_ptr<ModelAtlas3D> owner, std::uint64_t number) noexcept : atlas(std::move(owner)), key(number) {}

    std::shared_ptr<ModelAtlas3D> atlas;
    std::uint64_t key = 0;
};

} // namespace haylen::graphics3d
