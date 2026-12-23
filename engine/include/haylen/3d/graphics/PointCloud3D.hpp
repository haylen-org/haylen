#pragma once

#include <memory>
#include <optional>

#include "haylen/3d/graphics/DrawOptions3D.hpp"
#include "haylen/3d/graphics/MeshInstance3D.hpp"
#include "haylen/3d/graphics/PointCloudData3D.hpp"
#include "haylen/3d/graphics/Points3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Frustum3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Ray3D.hpp"

namespace haylen::graphics3d {

class PointCloudKit3D;

// A cloud of any number of points, such as the scan of a building or a landscape, which draws only the points that its views can tell apart: a few of them spread over the whole cloud from afar and more of them near the camera, each as wide as the gap to its neighbors, so the surface of a scan closes. Every cloud shares one count of points, `RenderSettings3D::maxPoints`, which goes to where the gaps on the screen are the widest, and the points of a file load as the views come to need them. `Graphics3DPlugin::createPointCloud` makes the clouds, and they show once `RenderWorld3D::addPart` adds them to a world. A small set of points whose edges fade, turn or change in each frame is a `Points3D`.
class PointCloud3D final : public RenderWorld3D::Part {
  public:
    // The widest gap between the points in pixels of the view, which the cloud goes below as long as it has points and the count allows. The size gives every point one width, in meters, or in points of the screen where the options of the drawing say so, instead of the width of its gap. The color multiplies the colors of the points, and a point whose alpha times its own is below one half draws nothing. The lights shade a cloud whose data has normals, unless `lit` is off, and one without them shows its colors as they are.
    struct Options {
        std::shared_ptr<const PointCloudData3D> data{};
        float pixelSpacing = 2.0F;
        std::optional<float> size{};
        Points3D::Shape shape = Points3D::Shape::Circle;
        math::Color color = math::Color::white();
        DrawOptions3D draw{.screenSize = false, .lit = true, .castsShadows = true};
        math::Mat4 transform = math::Mat4::identity();
    };

    // Throws `std::invalid_argument` as `setOptions` does.
    PointCloud3D(std::shared_ptr<PointCloudKit3D> sharedKit, Options value);
    ~PointCloud3D() override;

    [[nodiscard]] const Options& getOptions() const noexcept;

    // The setters throw `std::invalid_argument` for a gap or a size that is not above 0, for what `DrawOptions3D::check` refuses and for numbers that are not finite, and leave the cloud as it was.
    void setOptions(Options value);
    void setTransform(const math::Mat4& value);
    void setColor(math::Color value);

    void see(const RenderWorld3D::View& view) override;
    void prepare(RenderWorld3D& world) override;
    [[nodiscard]] bool owns(MeshInstance3D instance) const noexcept override;

    // The hit has the place of the point in the data as its triangle, in the order of the octree, which is the order of the points of a file with one.
    [[nodiscard]] std::optional<RenderWorld3D::Hit> raycast(const RenderWorld3D& world, const math::Ray3D& ray, const RenderWorld3D::RaycastOptions& options) const override;
    [[nodiscard]] std::optional<MeshInstance3D> findInside(const RenderWorld3D& world, const math::Frustum3D& frustum, const RenderWorld3D::FrustumOptions& options) const override;
    void shiftOrigin(const math::DVec3& offset) override;
    void leave(RenderWorld3D& world) noexcept override;

  private:
    struct State;

    static void check(const Options& value);

    std::unique_ptr<State> state;
};

} // namespace haylen::graphics3d
