#pragma once

#include <memory>
#include <optional>

#include "haylen/3d/graphics/Billboard3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Frustum3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics3d {

class BillboardKit3D;

// A picture in the world: a texture or a frame of a sprite sheet on a flat quad with a pivot, a turn, flips and a color, which stays as its transform turns it or faces the camera, as its `Billboard3D` says. `Graphics3DPlugin::createSprite` makes one, and it shows once `RenderWorld3D::addPart` adds it to a world. The sprites of one texture and look share their material and their quad, so a crowd of them draws as instances of one mesh, and showing another frame of a sheet writes only a few numbers.
class Sprite3D final : public RenderWorld3D::Part {
  public:
    // The part of the texture that the sprite shows, in its pixels, all of it for a source without a size. A frame that an atlas trimmed keeps where it sits in its original picture and the size of that picture, so its pivot stays in place from frame to frame, where a size of 0 is that of the source. A frame with a pivot of its own, in the pixels of its original picture, such as one of a slice of an animation, takes the place of the pivot of the sprite and mirrors with the picture, so a flipped character stays on its feet.
    struct Frame {
        math::Rect2D source{};
        math::Vec2 offset{};
        math::Vec2 originalSize{};
        std::optional<math::Vec2> pivot{};

        friend bool operator==(const Frame&, const Frame&) = default;
    };

    // The pivot is the point of the picture that lies at the origin of the transform, from the top left at 0 to the bottom right at 1, and the rotation turns the picture around it in radians, counter-clockwise as the viewer sees it. A size in pixels stretches the picture, and 0 keeps its own along that side.
    struct Options {
        graphics::Texture texture{};
        Frame frame{};
        math::Vec2 size{};
        math::Vec2 pivot{0.5F, 0.5F};
        float rotation = 0.0F;
        bool flipHorizontal = false;
        bool flipVertical = false;
        math::Color color = math::Color::white();
        Material3D::AlphaMode alphaMode = Material3D::AlphaMode::Blend;
        float alphaCutoff = 0.5F;
        Billboard3D billboard{};
        math::Mat4 transform = math::Mat4::identity();
    };

    Sprite3D(std::shared_ptr<BillboardKit3D> sharedKit, Options value);
    ~Sprite3D() override;

    [[nodiscard]] const Options& getOptions() const noexcept;

    // The setters throw `std::invalid_argument` for a texture that is missing or no flat texture, a source outside it, sizes below 0, numbers that are not finite, a cutoff outside 0 to 1 and what `Billboard3D::check` refuses, and leave the sprite as it was.
    void setOptions(Options value);
    void setFrame(const Frame& value);
    void setTransform(const math::Mat4& value);
    void setColor(math::Color value);

    // The width and the height of the picture in meters before its transform, or in points of the screen for a billboard of a screen size.
    [[nodiscard]] math::Vec2 getSize() const noexcept;

    [[nodiscard]] bool owns(MeshInstance3D instance) const noexcept override;
    [[nodiscard]] std::optional<RenderWorld3D::Hit> raycast(const RenderWorld3D& world, const math::Ray3D& ray, const RenderWorld3D::RaycastOptions& options) const override;
    [[nodiscard]] std::optional<MeshInstance3D> findInside(const RenderWorld3D& world, const math::Frustum3D& frustum, const RenderWorld3D::FrustumOptions& options) const override;
    void prepare(RenderWorld3D& world) override;
    void shiftOrigin(const math::DVec3& offset) override;
    void leave(RenderWorld3D& world) noexcept override;

  private:
    struct State;

    static void check(const Options& value);

    std::unique_ptr<State> state;
};

} // namespace haylen::graphics3d
