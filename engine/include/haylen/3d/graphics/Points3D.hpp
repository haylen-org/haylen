#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <optional>

#include "haylen/3d/graphics/DrawOptions3D.hpp"
#include "haylen/3d/graphics/MeshInstance3D.hpp"
#include "haylen/3d/graphics/PointData3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Frustum3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Ray3D.hpp"

namespace haylen::graphics3d {

class StrokeKit3D;

// Points in the world that face the camera, such as the cloud of a scan, a chart, stars or the handles of an editor, each as large as its size says in points of the screen or in meters, round, square or with a texture, whose edges fade over one pixel at any size, distance and density. `Graphics3DPlugin::createPoints` makes them, and they show once `RenderWorld3D::addPart` adds them to a world. The points that show the same `PointData3D` share its mesh, and `setData` changes them in place in a mesh of their own, at no cost of memory in each frame once it has grown.
class Points3D final : public RenderWorld3D::Part {
  public:
    enum class Shape : std::uint8_t {
        Circle,
        Square,
    };

    // The size is the whole width of a point in points of the screen, or in meters without `screenSize`, so a point shrinks with its distance. The texture covers the square around each point, cut by the shape, and the color multiplies it with the color of the point. The rotation turns every point in radians, counter-clockwise as the viewer sees it.
    struct Options {
        std::shared_ptr<const PointData3D> data{};
        float size = 4.0F;
        Shape shape = Shape::Circle;
        graphics::Texture texture{};
        float rotation = 0.0F;
        math::Color color = math::Color::white();
        DrawOptions3D draw{};
        math::Mat4 transform = math::Mat4::identity();
    };

    // Throws `std::invalid_argument` as `setOptions` does.
    Points3D(std::shared_ptr<StrokeKit3D> sharedKit, Options value);
    ~Points3D() override;

    [[nodiscard]] const Options& getOptions() const noexcept;

    // The setters throw `std::invalid_argument` for what `PointData3D::validate` and `DrawOptions3D::check` refuse, a size below 0, a texture that is no flat one and numbers that are not finite, and leave the points as they were.
    void setOptions(Options value);
    void setTransform(const math::Mat4& value);
    void setColor(math::Color value);

    // Copies the data into the points, which then keep a mesh of their own, for points that move or grow while the app runs.
    void setData(const PointData3D& value);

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

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::Points3D::Shape> : EnumTable<haylen::graphics3d::Points3D::Shape> {
    static constexpr std::array<Entry, 2> kNames{{{"circle", Value::Circle}, {"square", Value::Square}}};
};

} // namespace haylen::core
