#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include "haylen/3d/graphics/DrawOptions3D.hpp"
#include "haylen/3d/graphics/LineData3D.hpp"
#include "haylen/3d/graphics/MeshInstance3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Frustum3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Ray3D.hpp"

namespace haylen::graphics3d {

class StrokeKit3D;

// Lines in the world, as wide as their options say in points of the screen or in meters, which face the camera from every side and whose edges fade over one pixel at any width, distance and density: a path, an orbit, a wire, the grid of an editor or a trail that a script draws. `Graphics3DPlugin::createLines` makes them, and they show once `RenderWorld3D::addPart` adds them to a world. The lines that show the same `LineData3D` share its mesh, so a crowd of them draws as instances, and `setData` changes the points in place in a mesh of their own, at no cost of memory in each frame once it has grown.
class Lines3D final : public RenderWorld3D::Part {
  public:
    // How two segments of a line join: with a sharp corner, a round one or one that is cut off.
    enum class Join : std::uint8_t {
        Miter,
        Round,
        Bevel,
    };

    // How the ends of a line look: cut at the last point, round around it, or cut half a width past it.
    enum class Cap : std::uint8_t {
        Butt,
        Round,
        Square,
    };

    // The most lengths of a pattern of dashes, the dashes and the gaps together.
    static constexpr std::size_t kMaxDashes = 8;

    // The width and the dashes are in points of the screen, or in meters without `screenSize`. The color multiplies the colors of the points. A joint that would reach past its point by more than the miter limit times half the width is cut off. The dashes are lengths drawn and left out in turn along each line, which end flat and repeat, where a list of an odd count repeats twice to pair up, and start `dashOffset` into the pattern, which a tween moves for free.
    struct Options {
        std::shared_ptr<const LineData3D> data{};
        float width = 2.0F;
        Join join = Join::Round;
        Cap cap = Cap::Butt;
        float miterLimit = 4.0F;
        std::vector<float> dashes{};
        float dashOffset = 0.0F;
        math::Color color = math::Color::white();
        DrawOptions3D draw{};
        math::Mat4 transform = math::Mat4::identity();
    };

    // Throws `std::invalid_argument` as `setOptions` does.
    Lines3D(std::shared_ptr<StrokeKit3D> sharedKit, Options value);
    ~Lines3D() override;

    [[nodiscard]] const Options& getOptions() const noexcept;

    // The setters throw `std::invalid_argument` for what `LineData3D::validate` and `DrawOptions3D::check` refuse, a width below 0, a miter limit below 1, more dashes than `kMaxDashes`, dashes that are below 0 or add up to 0, and numbers that are not finite, and leave the lines as they were.
    void setOptions(Options value);
    void setTransform(const math::Mat4& value);
    void setColor(math::Color value);
    void setDashOffset(float value);

    // Copies the data into the lines, which then keep a mesh of their own, for points that move or grow while the app runs.
    void setData(const LineData3D& value);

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

template <> struct EnumNames<haylen::graphics3d::Lines3D::Join> : EnumTable<haylen::graphics3d::Lines3D::Join> {
    static constexpr std::array<Entry, 3> kNames{{{"miter", Value::Miter}, {"round", Value::Round}, {"bevel", Value::Bevel}}};
};

template <> struct EnumNames<haylen::graphics3d::Lines3D::Cap> : EnumTable<haylen::graphics3d::Lines3D::Cap> {
    static constexpr std::array<Entry, 3> kNames{{{"butt", Value::Butt}, {"round", Value::Round}, {"square", Value::Square}}};
};

} // namespace haylen::core
