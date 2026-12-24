#include "haylen/3d/procedural/DistanceField3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/3d/spatial/MeshBvh3D.hpp"
#include "haylen/math/Geometry3D.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Triangle3D.hpp"

namespace haylen::procedural3d {

class DistanceField3D::Probe final {
  public:
    explicit Probe(const Shape& value) : shape(value), inverse(value.rotation.getNormalized().getInverse()) {
        if (shape.relief) {
            noise.emplace(shape.relief->seed);
        }
    }

    [[nodiscard]] float measure(math::Vec3 point) const {
        const float distance = measureForm(inverse.rotate(point - shape.center));
        if (!noise) {
            return distance;
        }

        return distance - noise->fractal(point * shape.relief->frequency, shape.relief->fractal) * shape.relief->amplitude;
    }

    // The radius of a ball around the center that holds the shape, or nothing for a shape without an end.
    [[nodiscard]] static std::optional<float> getReach(const Shape& shape) noexcept {
        const float relief = shape.relief ? shape.relief->amplitude : 0.0F;
        switch (shape.kind) {
        case ShapeKind::Sphere:
            return shape.radius + relief;
        case ShapeKind::Box:
            return shape.size.getLength() * 0.5F + relief;
        case ShapeKind::Capsule:
            return shape.height * 0.5F + relief;
        case ShapeKind::Cylinder:
            return length(shape.radius, shape.height * 0.5F) + relief;
        case ShapeKind::Torus:
            return shape.radius + shape.tube + relief;
        case ShapeKind::Plane:
        case ShapeKind::Noise:
            break;
        }

        return std::nullopt;
    }

  private:
    [[nodiscard]] float measureForm(math::Vec3 point) const noexcept {
        switch (shape.kind) {
        case ShapeKind::Sphere:
            return point.getLength() - shape.radius;
        case ShapeKind::Box:
            return measureBox(point);
        case ShapeKind::Capsule:
            return measureCapsule(point);
        case ShapeKind::Cylinder:
            return measureCorner(length(point.x, point.z) - shape.radius, std::fabs(point.y) - shape.height * 0.5F);
        case ShapeKind::Torus:
            return length(length(point.x, point.z) - shape.radius, point.y) - shape.tube;
        case ShapeKind::Plane:
            return point.y;
        case ShapeKind::Noise:
            break;
        }

        return shape.level * shape.relief->amplitude;
    }

    [[nodiscard]] float measureBox(math::Vec3 point) const noexcept {
        const math::Vec3 half = shape.size * 0.5F - math::Vec3{shape.rounding, shape.rounding, shape.rounding};
        const math::Vec3 past{std::fabs(point.x) - half.x, std::fabs(point.y) - half.y, std::fabs(point.z) - half.z};
        const float inside = std::min(std::max({past.x, past.y, past.z}), 0.0F);
        return math::Vec3::max(past, {}).getLength() + inside - shape.rounding;
    }

    [[nodiscard]] float measureCapsule(math::Vec3 point) const noexcept {
        const float half = shape.height * 0.5F - shape.radius;
        return math::Vec3{point.x, point.y - std::clamp(point.y, -half, half), point.z}.getLength() - shape.radius;
    }

    // The distance to the corner where a side meets a cap, from the distance to each.
    [[nodiscard]] static float measureCorner(float side, float cap) noexcept {
        return std::min(std::max(side, cap), 0.0F) + length(std::max(side, 0.0F), std::max(cap, 0.0F));
    }

    [[nodiscard]] static float length(float x, float y) noexcept {
        return std::sqrt(x * x + y * y);
    }

    const Shape& shape;
    math::Quat inverse;
    std::optional<math::Noise3D> noise{};
};

// Where the rows of samples along x pass the triangles of a closed mesh. A row enters a closed part where a triangle shows it the front and leaves it where one shows it the back, so a sample lies inside while the row entered more parts than it left, however many of them overlap.
class DistanceField3D::Crossings final {
  public:
    Crossings(const spatial3d::MeshBvh3D& value, float spacing) : mesh(value), bounds(value.getBounds()), margin(spacing * 0.5F) {}

    // Starts the row through the place, up to the end along x, before anything that it advances to.
    void startRow(math::Vec3 place, float end) {
        list.clear();
        next = 0;
        entered = 0;
        if (!bounds || end < bounds->min.x) {
            return;
        }

        // The box is wider than the row, so its test leaves out no triangle that the row touches.
        mesh.queryBox({{bounds->min.x, place.y - margin, place.z - margin}, {end, place.y + margin, place.z + margin}}, triangles);
        for (const std::uint32_t triangle : triangles) {
            add(mesh.getTriangle(triangle), place);
        }

        std::ranges::sort(list, {}, &Crossing::x);
    }

    // Goes along the row to the place and returns whether it lies inside.
    [[nodiscard]] bool advance(float x) {
        for (; next < list.size() && list[next].x <= x; ++next) {
            entered += list[next].parts;
        }

        return entered > 0;
    }

  private:
    // Where a row passes a triangle, with 1 part more behind it or 1 part less.
    struct Crossing {
        float x = 0.0F;
        int parts = 0;
    };

    void add(const math::Triangle3D& triangle, math::Vec3 place) {
        const int turns = countTurns(triangle.a, triangle.b, place) + countTurns(triangle.b, triangle.c, place) + countTurns(triangle.c, triangle.a, place);
        if (turns == 0) {
            return;
        }

        // The place on the plane of the triangle, which stays within its corners where the triangle is so thin that rounding decides it.
        const math::Vec3 normal = math::Vec3::cross(triangle.b - triangle.a, triangle.c - triangle.a);
        const auto [low, high] = std::minmax({triangle.a.x, triangle.b.x, triangle.c.x});
        const float x = normal.x != 0.0F ? triangle.a.x - (normal.y * (place.y - triangle.a.y) + normal.z * (place.z - triangle.a.z)) / normal.x : low;
        list.push_back({.x = std::clamp(x, low, high), .parts = -turns});
    }

    // How an edge turns around the row, seen along it: 1 or -1 when it passes the height of the row beside it, and 0 otherwise. Two triangles that share an edge read it from its lower corner alike, and each height belongs to one of the edges that meet at a corner, so a row through an edge or a corner passes the surface once.
    [[nodiscard]] static int countTurns(math::Vec3 from, math::Vec3 to, math::Vec3 place) noexcept {
        const bool rises = from.z <= place.z && to.z > place.z;
        const bool falls = to.z <= place.z && from.z > place.z;
        if (!rises && !falls) {
            return 0;
        }

        const math::Vec3& low = rises ? from : to;
        const math::Vec3& high = rises ? to : from;
        const bool isBeside = (high.y - low.y) * (place.z - low.z) > (place.y - low.y) * (high.z - low.z);
        return isBeside ? (rises ? 1 : -1) : 0;
    }

    const spatial3d::MeshBvh3D& mesh;
    std::optional<math::Box3D> bounds;
    float margin = 0.0F;
    std::vector<std::uint32_t> triangles;
    std::vector<Crossing> list;
    std::size_t next = 0;
    int entered = 0;
};

DistanceField3D::DistanceField3D(const Options& value) : options(value) {
    check(options);
    if (options.band == 0.0F) {
        options.band = options.spacing * 4.0F;
    }

    values.assign(static_cast<std::size_t>(options.width) * static_cast<std::size_t>(options.height) * static_cast<std::size_t>(options.depth), options.band);
}

void DistanceField3D::check(const Options& value) {
    if (value.width < kMinSide || value.height < kMinSide || value.depth < kMinSide) {
        throw std::invalid_argument(std::format("A distance field needs at least {} samples along each axis.", kMinSide));
    }

    const auto samples = static_cast<double>(value.width) * static_cast<double>(value.height) * static_cast<double>(value.depth);
    if (samples > static_cast<double>(kMaxSamples)) {
        throw std::invalid_argument(std::format("A distance field holds up to {} samples. Split a larger world into several fields, or make the spacing larger.", kMaxSamples));
    }

    if (!(value.spacing > 0.0F) || !std::isfinite(value.spacing) || !value.origin.isFinite()) {
        throw std::invalid_argument("The spacing of a distance field must be above 0 and finite, and its origin finite.");
    }

    if (value.band != 0.0F && (!(value.band >= value.spacing * 2.0F) || !std::isfinite(value.band))) {
        throw std::invalid_argument("The band of a distance field must be at least two spacings, or 0 for four of them.");
    }
}

void DistanceField3D::checkPositive(float value, const char* name) {
    if (!(value > 0.0F) || !std::isfinite(value)) {
        throw std::invalid_argument(std::format("The {} of a shape of a distance field must be above 0 and finite.", name));
    }
}

void DistanceField3D::check(const Edit& edit) const {
    const Shape& shape = edit.shape;
    if (!shape.center.isFinite() || !std::isfinite(shape.level)) {
        throw std::invalid_argument("The center and the level of a shape of a distance field must be finite.");
    }

    const float length = shape.rotation.getLength();
    if (!(length > 0.0F) || !std::isfinite(length)) {
        throw std::invalid_argument("The rotation of a shape of a distance field must be a quaternion with a finite length above 0.");
    }

    if (edit.operation == Operation::Paint && !edit.color) {
        throw std::invalid_argument("An edit that paints a distance field needs a color.");
    }

    if (edit.color && !isFinite(*edit.color)) {
        throw std::invalid_argument("The color of an edit of a distance field must be finite.");
    }

    switch (shape.kind) {
    case ShapeKind::Sphere:
        checkPositive(shape.radius, "radius");
        break;
    case ShapeKind::Box:
        checkPositive(shape.size.x, "size");
        checkPositive(shape.size.y, "size");
        checkPositive(shape.size.z, "size");
        if (!(shape.rounding >= 0.0F) || shape.rounding * 2.0F > std::min({shape.size.x, shape.size.y, shape.size.z})) {
            throw std::invalid_argument("The rounding of a box of a distance field runs from 0 to half of its smallest size.");
        }
        break;
    case ShapeKind::Capsule:
        checkPositive(shape.radius, "radius");
        checkPositive(shape.height, "height");
        if (shape.height < shape.radius * 2.0F) {
            throw std::invalid_argument("The height of a capsule of a distance field holds both of its caps, so it is at least two radii.");
        }
        break;
    case ShapeKind::Cylinder:
        checkPositive(shape.radius, "radius");
        checkPositive(shape.height, "height");
        break;
    case ShapeKind::Torus:
        checkPositive(shape.radius, "radius");
        checkPositive(shape.tube, "tube");
        break;
    case ShapeKind::Plane:
        break;
    case ShapeKind::Noise:
        if (!shape.relief) {
            throw std::invalid_argument("A shape of noise of a distance field needs a relief, which gives its noise.");
        }
        break;
    }

    if (shape.relief) {
        checkPositive(shape.relief->frequency, "relief frequency");
        checkPositive(shape.relief->amplitude, "relief amplitude");
        if (shape.relief->fractal.octaves < 1 || shape.relief->fractal.octaves > math::Noise3D::kMaxOctaves) {
            throw std::invalid_argument(std::format("The relief of a shape of a distance field sums from 1 to {} octaves.", math::Noise3D::kMaxOctaves));
        }

        const math::Box3D bounds = getBounds();
        const float reach = (bounds.getCenter().getLength() + bounds.getHalfExtents().getLength()) * shape.relief->frequency;
        if (!shape.relief->fractal.isBoundedWithin(reach)) {
            throw std::invalid_argument("The lacunarity, the gain and the ping-pong strength of the relief of a distance field must be finite, the gain at least 0, and so small that every octave of the noise stays finite.");
        }
    }

    if (!(edit.blend >= 0.0F) || edit.blend > options.band) {
        throw std::invalid_argument(std::format("The blend of an edit of a distance field runs from 0 to the band of the field, {} meters here. Make the field with a larger band.", options.band));
    }
}

math::Box3D DistanceField3D::getBounds() const noexcept {
    const Cells samples = getSamples();
    return {getPlace(samples.first.x, samples.first.y, samples.first.z), getPlace(samples.end.x - 1, samples.end.y - 1, samples.end.z - 1)};
}

DistanceField3D::Cells DistanceField3D::getSamples() const noexcept {
    return {first, {first.x + options.width, first.y + options.height, first.z + options.depth}};
}

DistanceField3D::Cells DistanceField3D::getCells() const noexcept {
    return {first, {first.x + options.width - 1, first.y + options.height - 1, first.z + options.depth - 1}};
}

std::optional<DistanceField3D::Cells> DistanceField3D::findCells(const math::Box3D& region) const {
    const std::array edges{region.min.x, region.min.y, region.min.z, region.max.x, region.max.y, region.max.z};
    if (std::ranges::any_of(edges, [](float edge) { return std::isnan(edge); })) {
        throw std::invalid_argument("The region of a distance field needs corners that are numbers.");
    }

    // clang-format off
    const auto count = [this](float edge, float start, int low, int high) {
        const float cells = std::ceil((edge - start) / options.spacing - 0.5F);
        return static_cast<int>(std::clamp(cells, static_cast<float>(low), static_cast<float>(high)));
    };
    // clang-format on

    const Cells all = getCells();
    const Cells cells{
        {count(region.min.x, options.origin.x, all.first.x, all.end.x), count(region.min.y, options.origin.y, all.first.y, all.end.y), count(region.min.z, options.origin.z, all.first.z, all.end.z)},
        {count(region.max.x, options.origin.x, all.first.x, all.end.x), count(region.max.y, options.origin.y, all.first.y, all.end.y), count(region.max.z, options.origin.z, all.first.z, all.end.z)},
    };
    if (cells.first.x >= cells.end.x || cells.first.y >= cells.end.y || cells.first.z >= cells.end.z) {
        return std::nullopt;
    }

    return cells;
}

std::optional<DistanceField3D::Cells> DistanceField3D::findSamples(const Edit& edit) const noexcept {
    const std::optional<float> reach = Probe::getReach(edit.shape);
    if (!reach || edit.operation == Operation::Intersect) {
        return getSamples();
    }

    const math::Box3D box = math::Box3D{edit.shape.center, edit.shape.center}.expanded(*reach + options.band);
    if (!box.intersects(getBounds())) {
        return std::nullopt;
    }

    // clang-format off
    const auto count = [this](float edge, float start, int low, int high) {
        const float samples = std::floor((edge - start) / options.spacing);
        return static_cast<int>(std::clamp(samples, static_cast<float>(low), static_cast<float>(high)));
    };
    // clang-format on

    const Cells all = getSamples();
    const math::Vec3 end = box.max + math::Vec3{options.spacing, options.spacing, options.spacing} * 2.0F;
    return Cells{
        {count(box.min.x, options.origin.x, all.first.x, all.end.x), count(box.min.y, options.origin.y, all.first.y, all.end.y), count(box.min.z, options.origin.z, all.first.z, all.end.z)},
        {count(end.x, options.origin.x, all.first.x, all.end.x), count(end.y, options.origin.y, all.first.y, all.end.y), count(end.z, options.origin.z, all.first.z, all.end.z)},
    };
}

float DistanceField3D::clampToBand(float distance) const noexcept {
    return std::clamp(distance, -options.band, options.band);
}

DistanceField3D::Blend DistanceField3D::blend(float distance, float other, float width) noexcept {
    const float difference = distance - other;
    if (std::fabs(difference) >= width) {
        return {std::min(distance, other), other <= distance ? 1.0F : 0.0F};
    }

    const float overlap = (width - std::fabs(difference)) / width;
    return {std::min(distance, other) - overlap * overlap * width * 0.25F, 0.5F + 0.5F * difference / width};
}

bool DistanceField3D::combine(const Edit& edit, float distance, std::size_t sample) noexcept {
    // A shape farther than the band leaves the solid alone, and so does a cut that keeps what lies deeper inside the shape than the band.
    const bool isAlone = edit.operation == Operation::Intersect ? distance <= -options.band : distance >= options.band;
    if (isAlone) {
        return false;
    }

    const float before = values[sample];
    const float bounded = clampToBand(distance);
    Blend result;
    switch (edit.operation) {
    case Operation::Add:
        result = blend(before, bounded, edit.blend);
        values[sample] = clampToBand(result.distance);
        break;
    case Operation::Subtract:
        result = blend(-before, bounded, edit.blend);
        values[sample] = clampToBand(-result.distance);
        break;
    case Operation::Intersect:
        result = blend(-before, -bounded, edit.blend);
        values[sample] = clampToBand(-result.distance);
        break;
    case Operation::Paint:
        result = blend(0.0F, bounded, edit.blend);
        break;
    }

    const bool isPainted = edit.color && result.share > 0.0F;
    if (isPainted) {
        colors[sample] = math::Color::lerp(colors[sample], *edit.color, result.share);
    }

    return isPainted || values[sample] != before;
}

std::optional<math::Box3D> DistanceField3D::apply(const Edit& edit) {
    check(edit);
    const Probe probe(edit.shape);
    const std::optional<Cells> samples = findSamples(edit);
    if (!samples) {
        return std::nullopt;
    }

    if (edit.color && colors.empty()) {
        colors.assign(values.size(), math::Color::white());
    }

    Changes changes;
    for (int z = samples->first.z; z < samples->end.z; ++z) {
        for (int y = samples->first.y; y < samples->end.y; ++y) {
            for (int x = samples->first.x; x < samples->end.x; ++x) {
                if (combine(edit, probe.measure(getPlace(x, y, z)), getIndex(x, y, z))) {
                    changes.add(x, y, z);
                }
            }
        }
    }

    return finish(changes);
}

void DistanceField3D::Changes::add(int x, int y, int z) noexcept {
    highest = lowest ? spatial3d::Cell3D{std::max(highest.x, x), std::max(highest.y, y), std::max(highest.z, z)} : spatial3d::Cell3D{x, y, z};
    lowest = lowest ? spatial3d::Cell3D{std::min(lowest->x, x), std::min(lowest->y, y), std::min(lowest->z, z)} : spatial3d::Cell3D{x, y, z};
}

std::optional<math::Box3D> DistanceField3D::finish(const Changes& changes) noexcept {
    if (!changes.lowest) {
        return std::nullopt;
    }

    ++revision;

    // The normals of a surface read the samples next to the corners of its cell, so the surface of the cells around the changed samples changes too.
    constexpr int kAround = 1 + kMargin;
    const math::Box3D changed{getPlace(changes.lowest->x - kAround, changes.lowest->y - kAround, changes.lowest->z - kAround), getPlace(changes.highest.x + kAround, changes.highest.y + kAround, changes.highest.z + kAround)};
    const math::Box3D bounds = getBounds();
    return math::Box3D{math::Vec3::max(changed.min, bounds.min), math::Vec3::min(changed.max, bounds.max)};
}

std::optional<math::Box3D> DistanceField3D::addMesh(const spatial3d::MeshBvh3D& mesh) {
    Crossings crossings(mesh, options.spacing);
    const Cells samples = getSamples();
    Changes changes;
    for (int z = samples.first.z; z < samples.end.z; ++z) {
        for (int y = samples.first.y; y < samples.end.y; ++y) {
            crossings.startRow(getPlace(samples.first.x, y, z), getPlace(samples.end.x - 1, y, z).x);
            for (int x = samples.first.x; x < samples.end.x; ++x) {
                const math::Vec3 place = getPlace(x, y, z);
                const bool isInside = crossings.advance(place.x);
                const std::optional<spatial3d::MeshBvh3D::ClosestPoint> closest = mesh.closestPoint(place, options.band);
                const float distance = closest ? closest->distance : options.band;
                float& value = values[getIndex(x, y, z)];
                if (const float joined = std::min(value, clampToBand(isInside ? -distance : distance)); joined != value) {
                    value = joined;
                    changes.add(x, y, z);
                }
            }
        }
    }

    return finish(changes);
}

void DistanceField3D::fill(const std::function<float(math::Vec3)>& distance) {
    std::vector<float> distances;
    distances.reserve(values.size());
    const Cells samples = getSamples();
    for (int z = samples.first.z; z < samples.end.z; ++z) {
        for (int y = samples.first.y; y < samples.end.y; ++y) {
            for (int x = samples.first.x; x < samples.end.x; ++x) {
                distances.push_back(distance(getPlace(x, y, z)));
            }
        }
    }

    setValues(distances);
}

void DistanceField3D::setValues(std::span<const float> distances) {
    if (distances.size() != values.size()) {
        throw std::invalid_argument(std::format("The distance field has {} samples, but the list holds {} distances.", values.size(), distances.size()));
    }

    if (!std::ranges::all_of(distances, [](float distance) { return std::isfinite(distance); })) {
        throw std::invalid_argument("The distances of a distance field must be finite.");
    }

    std::ranges::transform(distances, values.begin(), [this](float distance) { return clampToBand(distance); });
    ++revision;
}

void DistanceField3D::setColors(std::span<const math::Color> value) {
    if (!value.empty() && value.size() != values.size()) {
        throw std::invalid_argument(std::format("The distance field has {} samples, but the list holds {} colors.", values.size(), value.size()));
    }

    if (!std::ranges::all_of(value, &DistanceField3D::isFinite)) {
        throw std::invalid_argument("The colors of a distance field must be finite.");
    }

    colors.assign(value.begin(), value.end());
    ++revision;
}

bool DistanceField3D::isFinite(const math::Color& color) noexcept {
    return std::isfinite(color.r) && std::isfinite(color.g) && std::isfinite(color.b) && std::isfinite(color.a);
}

std::optional<float> DistanceField3D::getDistance(math::Vec3 point) const noexcept {
    if (!getBounds().contains(point)) {
        return std::nullopt;
    }

    return measure(point);
}

DistanceField3D::Corner DistanceField3D::findCorner(math::Vec3 point) const noexcept {
    const math::Box3D bounds = getBounds();
    const Cells cells = getCells();
    const math::Vec3 place = (math::Vec3::min(math::Vec3::max(point, bounds.min), bounds.max) - options.origin) / options.spacing;
    const int x = std::clamp(static_cast<int>(std::floor(place.x)), cells.first.x, cells.end.x - 1);
    const int y = std::clamp(static_cast<int>(std::floor(place.y)), cells.first.y, cells.end.y - 1);
    const int z = std::clamp(static_cast<int>(std::floor(place.z)), cells.first.z, cells.end.z - 1);
    return {{x, y, z}, place - math::Vec3{static_cast<float>(x), static_cast<float>(y), static_cast<float>(z)}};
}

float DistanceField3D::measure(math::Vec3 point) const noexcept {
    const auto [cell, share] = findCorner(point);
    const auto [x, y, z] = cell;

    // clang-format off
    const auto blendRow = [this, x, &share](int row, int layer) {
        return math::Math::lerp(getSample(x, row, layer), getSample(x + 1, row, layer), share.x);
    };
    // clang-format on
    const float back = math::Math::lerp(blendRow(y, z), blendRow(y + 1, z), share.y);
    const float front = math::Math::lerp(blendRow(y, z + 1), blendRow(y + 1, z + 1), share.y);
    return math::Math::lerp(back, front, share.z);
}

// The slope of the blend along each side of the cell, which the four edges of that side give.
math::Vec3 DistanceField3D::getNormal(math::Vec3 point) const noexcept {
    if (!point.isFinite()) {
        return {};
    }

    const Corner corner = findCorner(point);
    const spatial3d::Cell3D& cell = corner.cell;
    const math::Vec3& share = corner.share;

    // clang-format off
    const auto sample = [this, &cell](int x, int y, int z) {
        return getSample(cell.x + x, cell.y + y, cell.z + z);
    };
    const auto blendEdges = [](float edge00, float edge10, float edge01, float edge11, float across, float along) {
        return math::Math::lerp(math::Math::lerp(edge00, edge10, across), math::Math::lerp(edge01, edge11, across), along);
    };
    // clang-format on
    const math::Vec3 slope{
        blendEdges(sample(1, 0, 0) - sample(0, 0, 0), sample(1, 1, 0) - sample(0, 1, 0), sample(1, 0, 1) - sample(0, 0, 1), sample(1, 1, 1) - sample(0, 1, 1), share.y, share.z),
        blendEdges(sample(0, 1, 0) - sample(0, 0, 0), sample(1, 1, 0) - sample(1, 0, 0), sample(0, 1, 1) - sample(0, 0, 1), sample(1, 1, 1) - sample(1, 0, 1), share.x, share.z),
        blendEdges(sample(0, 0, 1) - sample(0, 0, 0), sample(1, 0, 1) - sample(1, 0, 0), sample(0, 1, 1) - sample(0, 1, 0), sample(1, 1, 1) - sample(1, 1, 0), share.x, share.y),
    };
    return slope.isZero() ? math::Vec3{} : slope.getNormalized();
}

std::optional<math::RayHit3D> DistanceField3D::raycast(const math::Ray3D& ray) const noexcept {
    if (!ray.origin.isFinite() || !ray.direction.isFinite() || std::isnan(ray.length)) {
        return std::nullopt;
    }

    const math::Box3D bounds = getBounds();
    float start = 0.0F;
    if (!bounds.contains(ray.origin)) {
        const std::optional<math::RayHit3D> entry = math::Geometry3D::raycast(ray, bounds);
        if (!entry || measure(entry->point) < 0.0F) {
            return entry;
        }
        start = entry->distance;
    }

    const float step = options.spacing * 0.5F;
    float distance = start;
    float before = measure(ray.at(start));
    for (int count = 1; distance < ray.length; ++count) {
        const float next = std::min(start + static_cast<float>(count) * step, ray.length);
        const std::optional<float> after = getDistance(ray.at(next));
        if (!after) {
            return std::nullopt;
        }

        if (before >= 0.0F && *after < 0.0F) {
            const float traveled = math::Math::lerp(distance, next, before / (before - *after));
            const math::Vec3 point = ray.at(traveled);
            const math::Vec3 side{step, 0.0F, 0.0F};
            const math::Vec3 up{0.0F, step, 0.0F};
            const math::Vec3 front{0.0F, 0.0F, step};
            const math::Vec3 gradient{measure(point + side) - measure(point - side), measure(point + up) - measure(point - up), measure(point + front) - measure(point - front)};
            return math::RayHit3D{point, gradient.isZero() ? -ray.direction : gradient.getNormalized(), traveled, ray.fractionAt(traveled)};
        }

        distance = next;
        before = *after;
    }

    return std::nullopt;
}

std::optional<DistanceField3D> DistanceField3D::copyRegion(const math::Box3D& region) const {
    const std::optional<Cells> cells = findCells(region);
    if (!cells) {
        return std::nullopt;
    }

    const Cells all = getSamples();
    const spatial3d::Cell3D start{std::max(cells->first.x - kMargin, all.first.x), std::max(cells->first.y - kMargin, all.first.y), std::max(cells->first.z - kMargin, all.first.z)};
    const spatial3d::Cell3D end{std::min(cells->end.x + 1 + kMargin, all.end.x), std::min(cells->end.y + 1 + kMargin, all.end.y), std::min(cells->end.z + 1 + kMargin, all.end.z)};

    Options part = options;
    part.width = end.x - start.x;
    part.height = end.y - start.y;
    part.depth = end.z - start.z;
    DistanceField3D copy(part);
    copy.first = start;
    if (hasColors()) {
        copy.colors.resize(copy.values.size());
    }

    for (int z = start.z; z < end.z; ++z) {
        for (int y = start.y; y < end.y; ++y) {
            const auto from = static_cast<std::ptrdiff_t>(getIndex(start.x, y, z));
            const auto to = static_cast<std::ptrdiff_t>(copy.getIndex(start.x, y, z));
            std::copy_n(values.begin() + from, part.width, copy.values.begin() + to);
            if (hasColors()) {
                std::copy_n(colors.begin() + from, part.width, copy.colors.begin() + to);
            }
        }
    }

    return copy;
}

math::Vec3 DistanceField3D::getGradient(int x, int y, int z) const noexcept {
    const Cells samples = getSamples();
    const int left = std::max(x - 1, samples.first.x);
    const int right = std::min(x + 1, samples.end.x - 1);
    const int below = std::max(y - 1, samples.first.y);
    const int above = std::min(y + 1, samples.end.y - 1);
    const int back = std::max(z - 1, samples.first.z);
    const int front = std::min(z + 1, samples.end.z - 1);
    return {
        (getSample(right, y, z) - getSample(left, y, z)) / static_cast<float>(right - left),
        (getSample(x, above, z) - getSample(x, below, z)) / static_cast<float>(above - below),
        (getSample(x, y, front) - getSample(x, y, back)) / static_cast<float>(front - back),
    };
}

} // namespace haylen::procedural3d
