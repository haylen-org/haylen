#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <vector>

#include "haylen/3d/spatial/Cell3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Noise3D.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/RayHit3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::spatial3d {
class MeshBvh3D;
}

namespace haylen::procedural3d {

// A solid of any form on a grid of samples, such as a planet, a cave or ground that players dig: each sample holds its distance to the surface in meters, below zero inside the solid. Shapes join the solid, cut it or keep only what they share with it, with an optional smooth blend, and `SurfaceExtraction3D` turns the surface into triangles. The samples keep distances only up to the `band`, so an edit with a small shape touches the samples around the shape alone and a game digs in every frame. The same edits give the same samples to the bit on every platform.
class DistanceField3D final {
  public:
    // The samples along each axis, the meters between two of them and the place of the first one. The band is the farthest distance in meters that a sample keeps, four spacings while it is zero.
    struct Options {
        int width = 33;
        int height = 33;
        int depth = 33;
        float spacing = 0.25F;
        math::Vec3 origin{};
        float band = 0.0F;
    };

    // The forms of a shape, each around its center in its own rotation: a sphere of `radius`, a box of `size` whose edges `rounding` meters round inside it, a capsule of `radius` and a `height` along `y` with its caps, a cylinder of `radius` and `height`, a torus of `radius` around `y` with a `tube`, the half space under a plane whose normal is `y`, and the places where the noise of its relief rises above `level`, from -1 to 1, wherever they lie.
    enum class ShapeKind : std::uint8_t {
        Sphere,
        Box,
        Capsule,
        Cylinder,
        Torus,
        Plane,
        Noise,
    };

    // Noise that moves the surface of a shape out and in by up to `amplitude` meters, with `frequency` waves in each meter, sampled at the places of the world so shapes side by side share their relief.
    struct Relief {
        std::uint64_t seed = 0;
        float frequency = 0.1F;
        float amplitude = 1.0F;
        math::Noise3D::FractalOptions fractal{};
    };

    struct Shape {
        ShapeKind kind = ShapeKind::Sphere;
        math::Vec3 center{};
        math::Quat rotation = math::Quat::identity();
        math::Vec3 size{1.0F, 1.0F, 1.0F};
        float rounding = 0.0F;
        float radius = 0.5F;
        float height = 1.0F;
        float tube = 0.1F;
        float level = 0.0F;
        std::optional<Relief> relief{};
    };

    // Whether a shape joins the solid, cuts it, keeps only what both share or only paints it.
    enum class Operation : std::uint8_t {
        Add,
        Subtract,
        Intersect,
        Paint,
    };

    // One edit of the solid. The blend rounds the seam between the solid and the shape over as many meters, up to the band, and the linear color paints the solid where the shape forms its surface.
    struct Edit {
        Operation operation = Operation::Add;
        Shape shape{};
        float blend = 0.0F;
        std::optional<math::Color> color{};
    };

    // The fewest samples along an axis, and the most of a field, which bound the memory that its options ask for.
    static constexpr int kMinSide = 2;
    static constexpr std::size_t kMaxSamples = std::size_t{1} << 25;

    // Makes a field without a solid. Throws `std::invalid_argument` for fewer than `kMinSide` samples along an axis, more than `kMaxSamples` together, a spacing that is not above zero, a band below two spacings or a number that is not finite.
    explicit DistanceField3D(const Options& value);

    [[nodiscard]] const Options& getOptions() const noexcept {
        return options;
    }

    // The box from the first sample to the last.
    [[nodiscard]] math::Box3D getBounds() const noexcept;

    // Applies the edit and returns the box around the cells whose surface it may have changed, or nothing when it changed none, so a game builds again only the regions that the box touches. Throws `std::invalid_argument` for a shape whose sizes are not above zero, a rounding below zero or past half of the smallest size of its box, a capsule shorter than its two caps, a noise without a relief, a paint without a color, a rotation of length zero, a blend outside 0 to the band or a number that is not finite.
    std::optional<math::Box3D> apply(const Edit& edit);

    // Joins the space inside a closed mesh to the solid, such as a model of a scene that particles collide with, whose closed parts may overlap, and returns the box around the cells whose surface it may have changed, or nothing when it changed none. A mesh with holes gives a wrong inside behind each of them.
    std::optional<math::Box3D> addMesh(const spatial3d::MeshBvh3D& mesh);

    // Replaces every sample with the distance that the function returns for its place, below zero inside the solid. Throws `std::invalid_argument` for a distance that is not finite and leaves the field as it was then.
    void fill(const std::function<float(math::Vec3)>& distance);

    // The distances of the samples, the ones along `x` next to each other, then the rows along `y` and then the layers along `z`.
    [[nodiscard]] std::span<const float> getValues() const noexcept {
        return values;
    }

    // Takes every distance in the order of `getValues`. Throws `std::invalid_argument` for another count or a distance that is not finite.
    void setValues(std::span<const float> distances);

    // The linear colors of the samples in the order of `getValues`, or none for a solid that no edit painted.
    [[nodiscard]] std::span<const math::Color> getColors() const noexcept {
        return colors;
    }

    // Takes every color in that order, or takes the paint off the solid for an empty list. Throws `std::invalid_argument` for another count or a color that is not finite.
    void setColors(std::span<const math::Color> value);

    // The distance at a place, blended between the samples around it, or nothing outside the field.
    [[nodiscard]] std::optional<float> getDistance(math::Vec3 point) const noexcept;

    // The direction of length 1 in which the distance grows the fastest at a place, which points out of the solid, or zero where the samples around the place hold one distance, as those farther than the band do. A place outside the field takes the one of the nearest place in it, and one that is not finite has none.
    [[nodiscard]] math::Vec3 getNormal(math::Vec3 point) const noexcept;

    // Counts the changes of the samples, so whoever keeps a copy of them, such as the GPU, knows when to take them again.
    [[nodiscard]] std::uint64_t getRevision() const noexcept {
        return revision;
    }

    // The first place where the ray enters the solid, such as where a player digs, or nothing. A ray that starts inside the solid leaves it first, and a solid that reaches the edge of the field also takes the ray on the box of the field. The ray looks at two places in each spacing, so it may miss a part thinner than half a spacing.
    [[nodiscard]] std::optional<math::RayHit3D> raycast(const math::Ray3D& ray) const noexcept;

    // Whether an edit painted the solid, and the linear color of a sample, white until then.
    [[nodiscard]] bool hasColors() const noexcept {
        return !colors.empty();
    }

    // Copies the samples that the surface of the cells of a region reads, so a job builds them while the field goes on changing, and the copy keeps the places of the samples to the bit. Returns nothing for a region that holds the center of no cell.
    [[nodiscard]] std::optional<DistanceField3D> copyRegion(const math::Box3D& region) const;

    // The cells whose centers lie in the box, from the first to the one past the last on each axis, which a surface builds. A cell lies between a sample and the next one on each axis, and a box without a center of a cell gives nothing. A box may be infinite, and one with an edge that is not a number throws `std::invalid_argument`, as it does in every function that takes a region.
    struct Cells {
        spatial3d::Cell3D first{};
        spatial3d::Cell3D end{};
    };

    [[nodiscard]] std::optional<Cells> findCells(const math::Box3D& region) const;
    [[nodiscard]] Cells getCells() const noexcept;

    // The sample at a column, row and layer of the field, its place in meters and its linear color. The caller keeps the sample inside the field.
    [[nodiscard]] float getSample(int x, int y, int z) const noexcept {
        return values[getIndex(x, y, z)];
    }
    [[nodiscard]] math::Vec3 getPlace(int x, int y, int z) const noexcept {
        return options.origin + math::Vec3{static_cast<float>(x), static_cast<float>(y), static_cast<float>(z)} * options.spacing;
    }
    [[nodiscard]] math::Color getColor(int x, int y, int z) const noexcept {
        return colors.empty() ? math::Color::white() : colors[getIndex(x, y, z)];
    }

    // The direction in which the distance grows at a sample, which points out of the solid, as long as the change between the samples around it.
    [[nodiscard]] math::Vec3 getGradient(int x, int y, int z) const noexcept;

  private:
    // The distances of one shape, with its rotation and its noise ready for many samples.
    class Probe;

    // Where a row of samples enters and leaves the parts of a closed mesh.
    class Crossings;

    // The smaller of two distances with their seam rounded, and the share of the second one in it, from 0 to 1.
    struct Blend {
        float distance = 0.0F;
        float share = 0.0F;
    };

    // The lowest and the highest of the samples that an edit changed.
    struct Changes {
        std::optional<spatial3d::Cell3D> lowest{};
        spatial3d::Cell3D highest{};

        void add(int x, int y, int z) noexcept;
    };

    // The cell around a place, or around the nearest place of the field for one outside it, and how far the place lies along each side of the cell, from 0 to 1.
    struct Corner {
        spatial3d::Cell3D cell{};
        math::Vec3 share{};
    };

    // The samples around the corners of a cell that the normals of its surface read.
    static constexpr int kMargin = 1;

    static void check(const Options& value);
    void check(const Edit& edit) const;
    static void checkPositive(float value, const char* name);
    [[nodiscard]] static bool isFinite(const math::Color& color) noexcept;

    // The cells of a copy keep the numbers of the field it came from, so the first sample of a copy counts from `first`.
    [[nodiscard]] std::size_t getIndex(int x, int y, int z) const noexcept {
        return (static_cast<std::size_t>(z - first.z) * static_cast<std::size_t>(options.height) + static_cast<std::size_t>(y - first.y)) * static_cast<std::size_t>(options.width) + static_cast<std::size_t>(x - first.x);
    }

    // The samples from the first to the one past the last on each axis.
    [[nodiscard]] Cells getSamples() const noexcept;

    // The samples that an edit may change, or nothing when its shape lies outside the field.
    [[nodiscard]] std::optional<Cells> findSamples(const Edit& edit) const noexcept;
    [[nodiscard]] static Blend blend(float distance, float other, float width) noexcept;

    // Writes what an edit makes of a sample whose shape lies at the distance, and returns whether the sample changed.
    bool combine(const Edit& edit, float distance, std::size_t sample) noexcept;
    [[nodiscard]] float clampToBand(float distance) const noexcept;

    // Counts a change of the samples and returns the box around the cells whose surface it changed, or nothing without one.
    [[nodiscard]] std::optional<math::Box3D> finish(const Changes& changes) noexcept;
    [[nodiscard]] Corner findCorner(math::Vec3 point) const noexcept;

    // The distance blended between the samples around a place, or around the nearest place of the field for one outside it.
    [[nodiscard]] float measure(math::Vec3 point) const noexcept;

    Options options;
    spatial3d::Cell3D first{};
    std::vector<float> values;
    std::vector<math::Color> colors;
    std::uint64_t revision = 0;
};

} // namespace haylen::procedural3d

namespace haylen::core {

template <> struct EnumNames<haylen::procedural3d::DistanceField3D::ShapeKind> : EnumTable<haylen::procedural3d::DistanceField3D::ShapeKind> {
    static constexpr std::array<Entry, 7> kNames{{{"sphere", Value::Sphere}, {"box", Value::Box}, {"capsule", Value::Capsule}, {"cylinder", Value::Cylinder}, {"torus", Value::Torus}, {"plane", Value::Plane}, {"noise", Value::Noise}}};
};

template <> struct EnumNames<haylen::procedural3d::DistanceField3D::Operation> : EnumTable<haylen::procedural3d::DistanceField3D::Operation> {
    static constexpr std::array<Entry, 4> kNames{{{"add", Value::Add}, {"subtract", Value::Subtract}, {"intersect", Value::Intersect}, {"paint", Value::Paint}}};
};

} // namespace haylen::core
