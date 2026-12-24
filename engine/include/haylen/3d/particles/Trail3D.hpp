#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/EasingCurve.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::particles3d {

class ParticleKit3D;
class RibbonMesh3D;

// A ribbon that follows a moving point, such as the streak of a sword, a comet or the marks of tires, and draws as a part of a render world. It adds a point whenever its position moves `minDistance` away from the last one and drops the points older than its lifetime, and its width and colors go over the life of each point, from the head to the tail. A trail that stops emitting keeps fading until its last point expires, and one that emits again starts a band of its own where it is then, beside what still fades. The trails that `Particles3DPlugin::makeTrail` makes draw, and one made without the plugin only moves.
class Trail3D final : public graphics3d::RenderWorld3D::Part {
  public:
    // Whether the ribbon turns toward the camera or keeps the plane that lies across `alignment`.
    enum class Facing : std::uint8_t {
        Camera,
        Aligned,
    };

    // Whether the texture stretches once along the length of the ribbon, from the tail to the head, or repeats every `tileLength` meters of its way. A tiled texture stays where the ribbon was drawn, as the marks of tires do, while the head moves on, and a stretched one changes with the length.
    enum class TextureMode : std::uint8_t {
        Stretch,
        Tile,
    };

    struct Options {
        float lifetime = 0.4F;
        float minDistance = 0.05F;
        std::size_t maxPoints = 64;

        // The width in meters at the head and at the end of the life, which the curve eases between.
        float widthStart = 0.2F;
        float widthEnd = 0.0F;
        math::EasingCurve widthCurve{};

        // The colors over the life of a point, spread evenly, or each at its time of `colorTimes` from 0 to 1, in growing order.
        std::vector<math::Color> colors{math::Color::white(), math::Color::transparent()};
        std::vector<float> colorTimes{};

        // A texture that repeats, `TextureMode::Tile`, needs the wrap `Repeat` or `Mirror` across its width.
        graphics::Texture texture{};
        TextureMode textureMode = TextureMode::Stretch;
        float tileLength = 1.0F;
        Facing facing = Facing::Camera;
        math::Vec3 alignment{0.0F, 1.0F, 0.0F};
        graphics3d::Material3D::Blend blend = graphics3d::Material3D::Blend::Normal;
        bool lit = false;
        float softDistance = 0.0F;
        int renderOrder = 0;
        std::uint32_t layers = 0xFFFFFFFFU;
    };

    // The most points of one trail.
    static constexpr std::size_t kMaxPoints = 16384;

    // Throws `std::invalid_argument` for options out of their ranges, which the sentence names.
    explicit Trail3D(Options settings, std::shared_ptr<ParticleKit3D> sharedKit = {});
    ~Trail3D() override;

    // Ages the points and moves the head to the position. Throws `std::invalid_argument` for a time that is negative or not finite.
    void update(float deltaSeconds);
    void clear() noexcept;

    [[nodiscard]] std::size_t getCount() const noexcept {
        return count;
    }

    // The points from the head at 0 to the tail. Throws `std::out_of_range` for an index past the count.
    [[nodiscard]] math::Vec3 getPoint(std::size_t index) const;
    [[nodiscard]] bool isAlive() const noexcept {
        return emits || count > 0;
    }
    [[nodiscard]] const Options& getOptions() const noexcept {
        return options;
    }

    // Takes other options and keeps the newest points, up to the new `maxPoints`. Throws as the constructor does and keeps the old ones then.
    void setOptions(Options value);

    [[nodiscard]] math::Vec3 getPosition() const noexcept {
        return position;
    }

    // Throws `std::invalid_argument` for a position that is not finite.
    void setPosition(math::Vec3 value);

    // Moves the trail without a band over the way, as a jump to another place: the points it left keep fading where they are, and a band of its own starts at the position. Throws `std::invalid_argument` for a position that is not finite.
    void teleport(math::Vec3 value);

    // Whether the head leaves new points, while the points it left keep fading. A trail that emits again never joins its new points to those of before.
    [[nodiscard]] bool isEmitting() const noexcept {
        return emits;
    }
    void setEmitting(bool value) noexcept;

    void prepare(graphics3d::RenderWorld3D& world) override;
    [[nodiscard]] bool owns(graphics3d::MeshInstance3D shown) const noexcept override;

    // Moves the points with the place they stand at, which the render world that holds them calls as its origin moves.
    void shiftOrigin(const math::DVec3& offset) override;
    void leave(graphics3d::RenderWorld3D& world) noexcept override;

  private:
    // A point with its age in seconds, its way from the first point that the trail ever left, in meters, and whether a band starts at it, which nothing joins to the older points.
    struct Point {
        math::Vec3 position{};
        float age = 0.0F;
        float way = 0.0F;
        bool starts = false;
    };

    static void check(const Options& settings);

    // The point at a place from the head at 0 to the tail.
    [[nodiscard]] const Point& at(std::size_t index) const noexcept;
    void lead();
    void extend(Point head) noexcept;
    void show(graphics3d::RenderWorld3D& world);
    void write();

    std::shared_ptr<ParticleKit3D> kit;
    Options options;
    math::Vec3 position{};
    bool emits = true;

    // Whether the next point starts a band of its own.
    bool lifted = false;

    // The points in a ring from the newest, which the head moves, to the oldest.
    std::vector<Point> points;
    std::size_t newest = 0;
    std::size_t count = 0;

    std::unique_ptr<RibbonMesh3D> ribbon;
    std::shared_ptr<const graphics3d::Material3D> material;
    graphics3d::MeshInstance3D instance{};

    // Whether the points moved since the world last showed them.
    bool stale = true;
};

} // namespace haylen::particles3d

namespace haylen::core {

template <> struct EnumNames<haylen::particles3d::Trail3D::Facing> : EnumTable<haylen::particles3d::Trail3D::Facing> {
    static constexpr std::array<Entry, 2> kNames{{{"camera", Value::Camera}, {"aligned", Value::Aligned}}};
};

template <> struct EnumNames<haylen::particles3d::Trail3D::TextureMode> : EnumTable<haylen::particles3d::Trail3D::TextureMode> {
    static constexpr std::array<Entry, 2> kNames{{{"stretch", Value::Stretch}, {"tile", Value::Tile}}};
};

} // namespace haylen::core
