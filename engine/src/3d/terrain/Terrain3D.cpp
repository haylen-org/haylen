#include "haylen/3d/terrain/Terrain3D.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <format>
#include <limits>
#include <numeric>
#include <stdexcept>

#include "haylen/math/Mat4.hpp"

namespace haylen::terrain3d {

void Terrain3D::check(const Options& candidate) {
    const int cells = candidate.resolution - 1;
    if (candidate.resolution < kMinResolution || candidate.resolution > kMaxResolution || !std::has_single_bit(static_cast<unsigned>(cells))) {
        throw std::invalid_argument(std::format("The resolution of a terrain must be a power of two plus one from {} to {}, such as 257, and {} is not.", kMinResolution, kMaxResolution, candidate.resolution));
    }
    if (candidate.chunkCells < kMinChunkCells || candidate.chunkCells > kMaxChunkCells || !std::has_single_bit(static_cast<unsigned>(candidate.chunkCells)) || candidate.chunkCells > cells) {
        throw std::invalid_argument(std::format("The \"chunkCells\" of a terrain must be a power of two from {} to {} and at most the {} cells of its side.", kMinChunkCells, kMaxChunkCells, cells));
    }
    if (!(candidate.size > 0.0F) || !std::isfinite(candidate.size) || !(candidate.height > 0.0F) || candidate.height > kMaxHeight) {
        throw std::invalid_argument("The \"size\" and \"height\" of a terrain must be finite numbers of meters above zero, with a height of at most a million meters.");
    }
    if (!candidate.position.isFinite()) {
        throw std::invalid_argument("The \"position\" of a terrain must be a finite point.");
    }
    if (candidate.layers < 1 || candidate.layers > kMaxLayers || candidate.densityMaps < 0 || candidate.densityMaps > kMaxDensityMaps) {
        throw std::invalid_argument(std::format("A terrain has from 1 to {} paint \"layers\" and from 0 to {} \"densityMaps\".", kMaxLayers, kMaxDensityMaps));
    }
}

void Terrain3D::describe(core::TypeBuilder<Terrain3D>& type) {
    type.name("Terrain3D");
    type.property<&Terrain3D::getSpacing>("spacing").property<&Terrain3D::getRevision>("revision").property<&Terrain3D::getHoleCount>("holeCount");
}

Terrain3D::Terrain3D(const Options& value) : options(value) {
    check(options);
    const int cells = options.resolution - 1;
    spacing = options.size / static_cast<float>(cells);
    const auto samples = static_cast<std::size_t>(options.resolution) * static_cast<std::size_t>(options.resolution);
    heights.assign(samples, 0.0F);
    holes.assign(samples, 0);
    weights.assign(samples * static_cast<std::size_t>(options.layers), 0);
    density.assign(samples * static_cast<std::size_t>(options.densityMaps), 0);
    for (std::size_t sample = 0; sample < samples; ++sample) {
        weights[sample * static_cast<std::size_t>(options.layers)] = kFullWeight;
    }

    const int levels = std::countr_zero(static_cast<unsigned>(cells / options.chunkCells)) + 1;
    ranges.resize(static_cast<std::size_t>(levels));
    for (int level = 0; level < levels; ++level) {
        const auto side = static_cast<std::size_t>(getChunksPerSide(level));
        ranges[static_cast<std::size_t>(level)].assign(side * side, Range{});
    }

    painted.assign(ranges.front().size(), 0);
    changed(0, 0, cells, cells);
    markPainted(0, 0, cells, cells);
}

void Terrain3D::setPosition(math::Vec3 value) {
    Options moved = options;
    moved.position = value;
    check(moved);
    options = moved;
}

math::Box3D Terrain3D::getBounds() const noexcept {
    const Range& root = ranges.back().front();
    return {options.position + math::Vec3{0.0F, root.minimum, 0.0F}, options.position + math::Vec3{options.size, root.maximum, options.size}};
}

void Terrain3D::setHeights(std::span<const float> meters) {
    if (meters.size() != heights.size()) {
        throw std::invalid_argument(std::format("A terrain of resolution {} takes {} heights, but it was given {}.", options.resolution, heights.size(), meters.size()));
    }

    std::ranges::for_each(meters, &Terrain3D::checkHeight);
    std::ranges::copy(meters, heights.begin());
    changed(0, 0, options.resolution - 1, options.resolution - 1);
}

void Terrain3D::setHeights(std::span<const std::uint16_t> samples) {
    if (samples.size() != heights.size()) {
        throw std::invalid_argument(std::format("A terrain of resolution {} takes {} heights, but it was given {}.", options.resolution, heights.size(), samples.size()));
    }

    const float scale = options.height / static_cast<float>(std::numeric_limits<std::uint16_t>::max());
    for (std::size_t sample = 0; sample < samples.size(); ++sample) {
        heights[sample] = static_cast<float>(samples[sample]) * scale;
    }

    changed(0, 0, options.resolution - 1, options.resolution - 1);
}

void Terrain3D::assign(const Terrain3D& other) {
    const std::uint32_t passed = revision + 1;
    const math::Vec3 position = options.position;
    *this = other;
    options.position = position;
    revision += passed;
    for (std::vector<Range>& level : ranges) {
        for (Range& range : level) {
            range.revision += passed;
        }
    }
    for (std::uint32_t& change : painted) {
        change += passed;
    }
}

void Terrain3D::setHeights(std::span<const std::uint8_t> bytes, HeightFormat format) {
    const std::size_t width = format == HeightFormat::Uint16 ? sizeof(std::uint16_t) : sizeof(float);
    checkBytes(bytes.size(), heights.size() * width, "heights");
    if (format == HeightFormat::Uint16) {
        std::vector<std::uint16_t> samples(heights.size());
        std::memcpy(samples.data(), bytes.data(), bytes.size());
        setHeights(samples);
        return;
    }

    std::vector<float> meters(heights.size());
    std::memcpy(meters.data(), bytes.data(), bytes.size());
    setHeights(meters);
}

void Terrain3D::checkBytes(std::size_t given, std::size_t expected, std::string_view what) const {
    if (given != expected) {
        throw std::invalid_argument(std::format("The {} of a terrain of resolution {} with {} paint layers and {} density maps take {} bytes, but it was given {}.", what, options.resolution, options.layers, options.densityMaps, expected, given));
    }
}

void Terrain3D::setHoles(std::span<const std::uint8_t> values) {
    checkBytes(values.size(), holes.size(), "holes");
    std::ranges::transform(values, holes.begin(), [](std::uint8_t value) { return static_cast<std::uint8_t>(value != 0 ? 1 : 0); });
    changed(0, 0, options.resolution - 1, options.resolution - 1);
}

void Terrain3D::setWeights(std::span<const std::uint8_t> values) {
    checkBytes(values.size(), weights.size(), "weights");
    const auto layers = static_cast<std::size_t>(options.layers);
    for (std::size_t first = 0; first < values.size(); first += layers) {
        const std::span<const std::uint8_t> given = values.subspan(first, layers);
        shareWeights(given, std::span(weights).subspan(first, layers));
    }

    ++revision;
    markPainted(0, 0, options.resolution - 1, options.resolution - 1);
}

void Terrain3D::shareWeights(std::span<const std::uint8_t> given, std::span<std::uint8_t> kept) noexcept {
    const int sum = std::accumulate(given.begin(), given.end(), 0);
    if (sum == 0) {
        std::ranges::fill(kept, std::uint8_t{0});
        kept.front() = kFullWeight;
        return;
    }

    // The strongest layer takes what the rounding of the shares leaves, so the weights always add up to the whole.
    std::ranges::transform(given, kept.begin(), [sum](std::uint8_t value) { return static_cast<std::uint8_t>(static_cast<int>(value) * kFullWeight / sum); });
    const int shared = std::accumulate(kept.begin(), kept.end(), 0);
    std::uint8_t& strongest = *std::ranges::max_element(kept);
    strongest = static_cast<std::uint8_t>(static_cast<int>(strongest) + kFullWeight - shared);
}

void Terrain3D::setDensityValues(std::span<const std::uint8_t> values) {
    checkBytes(values.size(), density.size(), "density maps");
    std::ranges::copy(values, density.begin());
    ++revision;
}

std::size_t Terrain3D::getIndex(int column, int row) const {
    if (column < 0 || row < 0 || column >= options.resolution || row >= options.resolution) {
        throw std::out_of_range(std::format("A terrain of resolution {} has samples from 0 to {} on each side, so it has no sample at column {} and row {}.", options.resolution, options.resolution - 1, column, row));
    }

    return static_cast<std::size_t>(row) * static_cast<std::size_t>(options.resolution) + static_cast<std::size_t>(column);
}

void Terrain3D::checkLayer(int layer, int count, std::string_view what) const {
    if (layer < 0 || layer >= count) {
        throw std::out_of_range(std::format("The terrain has {} {}s, and the {} asked for is not one of them.", count, what, what));
    }
}

float Terrain3D::getSample(int column, int row) const {
    return heights[getIndex(column, row)];
}

void Terrain3D::setSample(int column, int row, float meters) {
    const std::size_t index = getIndex(column, row);
    checkHeight(meters);
    heights[index] = meters;
    changed(column, row, column, row);
}

void Terrain3D::setHole(int column, int row, bool hole) {
    holes[getIndex(column, row)] = hole ? 1 : 0;
    changed(column, row, column, row);
}

bool Terrain3D::isHole(int column, int row) const {
    return holes[getIndex(column, row)] != 0;
}

std::size_t Terrain3D::getHoleCount() const noexcept {
    return holes.size() - static_cast<std::size_t>(std::ranges::count(holes, std::uint8_t{0}));
}

math::Vec3 Terrain3D::getCorner(int column, int row) const noexcept {
    const float height = heights[static_cast<std::size_t>(row) * static_cast<std::size_t>(options.resolution) + static_cast<std::size_t>(column)];
    return options.position + math::Vec3{static_cast<float>(column) * spacing, height, static_cast<float>(row) * spacing};
}

// The diagonal of a cell runs from its corner of the smallest x and z to the opposite one, so the triangle of the corner of the larger z holds the points whose share along z passes their share along x.
std::optional<Terrain3D::Face> Terrain3D::findFace(int column, int row, bool alongZ) const noexcept {
    const int sideColumn = alongZ ? column : column + 1;
    const int sideRow = alongZ ? row + 1 : row;
    if (isHoleAt(column, row) || isHoleAt(column + 1, row + 1) || isHoleAt(sideColumn, sideRow)) {
        return std::nullopt;
    }

    const double corner = static_cast<double>(getHeightAt(column, row));
    const double side = static_cast<double>(getHeightAt(sideColumn, sideRow));
    const double opposite = static_cast<double>(getHeightAt(column + 1, row + 1));
    return alongZ ? Face{.corner = corner, .slopeX = opposite - side, .slopeZ = side - corner} : Face{.corner = corner, .slopeX = side - corner, .slopeZ = opposite - side};
}

math::Vec3 Terrain3D::getNormal(const Face& face) const noexcept {
    return math::Vec3{-static_cast<float>(face.slopeX) / spacing, 1.0F, -static_cast<float>(face.slopeZ) / spacing}.getNormalized();
}

std::optional<Terrain3D::Surface> Terrain3D::findSurface(float x, float z) const noexcept {
    const float last = static_cast<float>(options.resolution - 1);
    const float u = (x - options.position.x) / spacing;
    const float v = (z - options.position.z) / spacing;
    if (!(u >= 0.0F && u <= last && v >= 0.0F && v <= last)) {
        return std::nullopt;
    }

    const int column = std::min(static_cast<int>(u), options.resolution - 2);
    const int row = std::min(static_cast<int>(v), options.resolution - 2);
    const float across = u - static_cast<float>(column);
    const float along = v - static_cast<float>(row);
    const std::optional<Face> face = findFace(column, row, along >= across);
    if (!face) {
        return std::nullopt;
    }

    const float height = static_cast<float>(face->corner) + across * static_cast<float>(face->slopeX) + along * static_cast<float>(face->slopeZ);
    return Surface{.height = options.position.y + height, .normal = getNormal(*face)};
}

std::optional<float> Terrain3D::getHeight(float x, float z) const noexcept {
    const std::optional<Surface> surface = findSurface(x, z);
    if (!surface) {
        return std::nullopt;
    }

    return surface->height;
}

std::optional<math::Vec3> Terrain3D::getNormal(float x, float z) const noexcept {
    const std::optional<Surface> surface = findSurface(x, z);
    if (!surface) {
        return std::nullopt;
    }

    return surface->normal;
}

// Finds where a stretch of the ray inside one triangle passes through it. The gap between the ray and the ground carries over from the triangle before, so a ray through an edge or a sample that triangles share never slips between them.
std::optional<double> Terrain3D::crossFace(const CellRay& ray, const Stretch& stretch, std::optional<double>& gap) const noexcept {
    const std::optional<Face> face = findFace(stretch.column, stretch.row, stretch.alongZ);
    if (!face) {
        gap.reset();
        return std::nullopt;
    }

    const std::array<double, 2> ends = {stretch.from, stretch.to};
    std::array<double, 2> gaps{};
    for (std::size_t end = 0; end < ends.size(); ++end) {
        const math::DVec3 point = ray.origin + ray.direction * ends[end];
        gaps[end] = point.y - face->corner - (point.x - stretch.column) * face->slopeX - (point.z - stretch.row) * face->slopeZ;
    }

    const double before = gap.value_or(gaps[0]);
    gap = gaps[1];
    if (gaps[0] == 0.0 || (before < 0.0) != (gaps[0] < 0.0)) {
        return stretch.from;
    }
    if (gaps[1] != 0.0 && (gaps[0] < 0.0) == (gaps[1] < 0.0)) {
        return std::nullopt;
    }

    return stretch.from + (stretch.to - stretch.from) * gaps[0] / (gaps[0] - gaps[1]);
}

// The distance along the ray where it leaves a cell along one axis, which is endless on the last cell of its way.
double Terrain3D::findCellEnd(double origin, double direction, int cell) const noexcept {
    const int way = direction > 0.0 ? options.resolution - 2 : 0;
    if (direction == 0.0 || cell == way) {
        return std::numeric_limits<double>::infinity();
    }

    return (static_cast<double>(direction > 0.0 ? cell + 1 : cell) - origin) / direction;
}

// Clips the ray to the box of the terrain and walks the triangles under it in order, so the first one that it passes through holds the nearest hit. It measures x and z in cells and y in meters, in doubles.
std::optional<math::RayHit3D> Terrain3D::raycast(const math::Ray3D& ray) const noexcept {
    if (!ray.origin.isFinite() || !ray.direction.isFinite() || ray.direction == math::Vec3{} || std::isnan(ray.length)) {
        return std::nullopt;
    }

    // The box is wider than the ground by a sliver of a cell, so a ray finds no gap between two tiles whose places rounded apart and still crosses a flat ground.
    constexpr double kSliver = 1e-3;
    const auto cell = static_cast<double>(spacing);
    const math::DVec3 offset = math::DVec3::fromVec3(ray.origin) - math::DVec3::fromVec3(options.position);
    const math::DVec3 direction = math::DVec3::fromVec3(ray.direction);
    const CellRay local{.origin = {offset.x / cell, offset.y, offset.z / cell}, .direction = {direction.x / cell, direction.y, direction.z / cell}};
    const Range& root = ranges.back().front();
    const double side = static_cast<double>(options.resolution - 1) + kSliver;
    const double margin = kSliver * cell;
    const std::array<double, 3> origins = {local.origin.x, local.origin.y, local.origin.z};
    const std::array<double, 3> directions = {local.direction.x, local.direction.y, local.direction.z};
    const std::array<double, 3> minimums = {-kSliver, static_cast<double>(root.minimum) - margin, -kSliver};
    const std::array<double, 3> maximums = {side, static_cast<double>(root.maximum) + margin, side};
    double enter = 0.0;
    double exit = static_cast<double>(ray.length);
    for (std::size_t axis = 0; axis < origins.size(); ++axis) {
        if (directions[axis] == 0.0) {
            if (origins[axis] < minimums[axis] || origins[axis] > maximums[axis]) {
                return std::nullopt;
            }
            continue;
        }

        const double toMinimum = (minimums[axis] - origins[axis]) / directions[axis];
        const double toMaximum = (maximums[axis] - origins[axis]) / directions[axis];
        enter = std::max(enter, std::min(toMinimum, toMaximum));
        exit = std::min(exit, std::max(toMinimum, toMaximum));
    }
    if (enter > exit) {
        return std::nullopt;
    }

    const auto lastCell = static_cast<double>(options.resolution - 2);
    int column = static_cast<int>(std::clamp(std::floor(local.origin.x + local.direction.x * enter), 0.0, lastCell));
    int row = static_cast<int>(std::clamp(std::floor(local.origin.z + local.direction.z * enter), 0.0, lastCell));
    std::optional<double> gap;
    for (double from = enter;;) {
        const double columnEnd = findCellEnd(local.origin.x, local.direction.x, column);
        const double rowEnd = findCellEnd(local.origin.z, local.direction.z, row);
        const double to = std::clamp(std::min(columnEnd, rowEnd), from, exit);

        // How far the ray lies past the diagonal of the cell toward z at both ends, whose change of sign parts the way through the cell between its triangles.
        const double lead = local.origin.z - row - local.origin.x + column;
        const double leadFrom = lead + (local.direction.z - local.direction.x) * from;
        const double leadTo = lead + (local.direction.z - local.direction.x) * to;
        const bool alongZ = leadFrom > 0.0 || (leadFrom == 0.0 && leadTo >= 0.0);
        const bool parted = alongZ ? leadTo < 0.0 : leadTo > 0.0;
        const double middle = parted ? from + (to - from) * leadFrom / (leadFrom - leadTo) : to;
        std::optional<double> hit = crossFace(local, {.column = column, .row = row, .alongZ = alongZ, .from = from, .to = middle}, gap);
        bool hitAlongZ = alongZ;
        if (!hit && parted) {
            hit = crossFace(local, {.column = column, .row = row, .alongZ = !alongZ, .from = middle, .to = to}, gap);
            hitAlongZ = !alongZ;
        }
        if (hit) {
            const auto distance = static_cast<float>(*hit);
            return math::RayHit3D{.point = ray.at(distance), .normal = getNormal(*findFace(column, row, hitAlongZ)), .distance = distance, .fraction = ray.fractionAt(distance)};
        }

        if (std::min(columnEnd, rowEnd) >= exit) {
            return std::nullopt;
        }
        if (columnEnd < rowEnd) {
            column += local.direction.x > 0.0 ? 1 : -1;
        } else {
            row += local.direction.z > 0.0 ? 1 : -1;
        }
        from = to;
    }
}

void Terrain3D::checkBrush(const Brush& brush) const {
    if (!std::isfinite(brush.center.x) || !std::isfinite(brush.center.y) || !(brush.radius > 0.0F) || !std::isfinite(brush.radius) || !std::isfinite(brush.strength) || !std::isfinite(brush.target)) {
        throw std::invalid_argument("A terrain brush takes a finite center, strength and target and a finite radius above zero.");
    }
    if (!(brush.falloff >= 0.0F && brush.falloff <= 1.0F)) {
        throw std::invalid_argument("The \"falloff\" of a terrain brush is a share of its radius from 0 to 1.");
    }

    switch (brush.kind) {
    case BrushKind::Raise:
    case BrushKind::Lower:
        if (brush.strength < 0.0F) {
            throw std::invalid_argument("The strength of a terrain brush that raises or lowers is a number of meters from 0 on.");
        }
        return;
    case BrushKind::Smooth:
    case BrushKind::Flatten:
        if (brush.strength < 0.0F || brush.strength > 1.0F) {
            throw std::invalid_argument("The strength of a terrain brush that smooths or flattens is a share from 0 to 1.");
        }
        return;
    case BrushKind::Paint:
        if (brush.strength < 0.0F || brush.strength > 1.0F) {
            throw std::invalid_argument("The strength of a terrain brush that paints is a share from 0 to 1.");
        }
        if (brush.layer < 0 || brush.layer >= options.layers) {
            throw std::invalid_argument(std::format("A brush paints one of the paint layers of the terrain, and this terrain has {}.", options.layers));
        }
        return;
    case BrushKind::Density:
        if (brush.strength < -1.0F || brush.strength > 1.0F) {
            throw std::invalid_argument("The strength of a terrain brush of density is a share from -1 to 1, which lowers the map below 0 and raises it above.");
        }
        if (brush.layer < 0 || brush.layer >= options.densityMaps) {
            throw std::invalid_argument(std::format("A brush of density changes one of the density maps of the terrain, and this terrain has {}.", options.densityMaps));
        }
        return;
    case BrushKind::Hole:
    case BrushKind::Fill:
        return;
    }
}

float Terrain3D::getFalloff(const Brush& brush, float distance) const noexcept {
    if (distance >= brush.radius) {
        return 0.0F;
    }

    const float inner = brush.radius * (1.0F - brush.falloff);
    if (distance <= inner) {
        return 1.0F;
    }

    const float t = (brush.radius - distance) / (brush.radius - inner);
    return t * t * (3.0F - 2.0F * t);
}

void Terrain3D::checkHeight(float meters) {
    if (!std::isfinite(meters) || std::fabs(meters) > kMaxHeight) {
        throw std::invalid_argument("Every height of a terrain must be a finite number of meters within a million meters of its position.");
    }
}

void Terrain3D::checkRegion(const Block& region) const {
    const bool within = region.column >= 0 && region.row >= 0 && region.columns > 0 && region.rows > 0 && region.columns <= options.resolution - region.column && region.rows <= options.resolution - region.row;
    if (!within) {
        throw std::invalid_argument(std::format("A region of a terrain holds one sample at least and lies within its {} samples on a side.", options.resolution));
    }
}

Terrain3D::Edit Terrain3D::readRegion(const Block& region) const {
    Edit edit;
    readRegion(region, edit);
    return edit;
}

void Terrain3D::readRegion(const Block& region, Edit& edit) const {
    checkRegion(region);
    const auto layers = static_cast<std::size_t>(options.layers);
    const auto maps = static_cast<std::size_t>(options.densityMaps);
    const auto columns = static_cast<std::size_t>(region.columns);
    const std::size_t count = columns * static_cast<std::size_t>(region.rows);
    edit.column = region.column;
    edit.row = region.row;
    edit.columns = region.columns;
    edit.rows = region.rows;
    edit.heights.resize(count);
    edit.holes.resize(count);
    edit.weights.resize(count * layers);
    edit.density.resize(count * maps);

    for (std::size_t row = 0; row < static_cast<std::size_t>(region.rows); ++row) {
        const std::size_t sample = (static_cast<std::size_t>(region.row) + row) * static_cast<std::size_t>(options.resolution) + static_cast<std::size_t>(region.column);
        const std::size_t item = row * columns;
        std::ranges::copy(std::span(heights).subspan(sample, columns), std::span(edit.heights).subspan(item).begin());
        std::ranges::copy(std::span(holes).subspan(sample, columns), std::span(edit.holes).subspan(item).begin());
        std::ranges::copy(std::span(weights).subspan(sample * layers, columns * layers), std::span(edit.weights).subspan(item * layers).begin());
        std::ranges::copy(std::span(density).subspan(sample * maps, columns * maps), std::span(edit.density).subspan(item * maps).begin());
    }
}

void Terrain3D::writeRegion(const Edit& region, Edit* before) {
    const Block block{.column = region.column, .row = region.row, .columns = region.columns, .rows = region.rows};
    checkRegion(block);
    const auto layers = static_cast<std::size_t>(options.layers);
    const auto maps = static_cast<std::size_t>(options.densityMaps);
    const auto columns = static_cast<std::size_t>(region.columns);
    const std::size_t count = columns * static_cast<std::size_t>(region.rows);
    // clang-format off
    const auto checkCount = [](std::size_t given, std::size_t expected, std::string_view what) {
        if (given != 0 && given != expected) {
            throw std::invalid_argument(std::format("The {} of this region of the terrain take {} values, but it was given {}.", what, expected, given));
        }
    };
    // clang-format on
    checkCount(region.heights.size(), count, "heights");
    checkCount(region.holes.size(), count, "holes");
    checkCount(region.weights.size(), count * layers, "weights");
    checkCount(region.density.size(), count * maps, "density values");
    std::ranges::for_each(region.heights, &Terrain3D::checkHeight);
    if (before != nullptr) {
        readRegion(block, *before);
    }

    bool reshapes = false;
    bool repaints = false;
    for (std::size_t item = 0; item < count; ++item) {
        const std::size_t sample = (static_cast<std::size_t>(region.row) + item / columns) * static_cast<std::size_t>(options.resolution) + static_cast<std::size_t>(region.column) + item % columns;
        if (!region.heights.empty()) {
            reshapes = reshapes || heights[sample] != region.heights[item];
            heights[sample] = region.heights[item];
        }

        if (!region.holes.empty()) {
            const std::uint8_t hole = region.holes[item] != 0 ? 1 : 0;
            reshapes = reshapes || holes[sample] != hole;
            holes[sample] = hole;
        }

        if (!region.weights.empty()) {
            const std::span<const std::uint8_t> given = std::span(region.weights).subspan(item * layers, layers);
            const std::span<std::uint8_t> kept = std::span(weights).subspan(sample * layers, layers);
            repaints = repaints || !std::ranges::equal(given, kept);
            shareWeights(given, kept);
        }

        if (!region.density.empty()) {
            std::ranges::copy(std::span(region.density).subspan(item * maps, maps), density.begin() + static_cast<std::ptrdiff_t>(sample * maps));
        }
    }

    const int lastColumn = region.column + region.columns - 1;
    const int lastRow = region.row + region.rows - 1;
    if (reshapes) {
        changed(region.column, region.row, lastColumn, lastRow);
    } else {
        ++revision;
    }

    if (repaints) {
        markPainted(region.column, region.row, lastColumn, lastRow);
    }
}

// Raises the weight of the layer by the amount of what it lacks and lowers the other layers by their shares, so the weights of the sample still add up to 255. The place where the shares round moves from stroke to stroke, so many weak strokes take from every layer alike.
void Terrain3D::paint(std::size_t sample, int layer, float amount, math::Random& random) {
    const auto layers = static_cast<std::size_t>(options.layers);
    const std::span<std::uint8_t> values(weights.data() + sample * layers, layers);
    const int before = values[static_cast<std::size_t>(layer)];
    const int lacking = kFullWeight - before;
    const int gained = roundShare(static_cast<float>(lacking) * amount, random);
    if (gained == 0) {
        return;
    }

    const int left = lacking - gained;
    const auto offset = static_cast<int>(random.nextU64() % static_cast<std::uint64_t>(lacking));
    int passed = 0;
    int shared = 0;
    for (std::size_t index = 0; index < layers; ++index) {
        if (index == static_cast<std::size_t>(layer)) {
            continue;
        }

        passed += values[index];
        const int reached = (passed * left + offset) / lacking;
        values[index] = static_cast<std::uint8_t>(reached - shared);
        shared = reached;
    }

    values[static_cast<std::size_t>(layer)] = static_cast<std::uint8_t>(before + gained);
}

// Rounds a value up as often as its fraction says and down otherwise, so weak strokes that each change a byte by less than one step add up to what they ask for. A whole number stays as it is.
int Terrain3D::roundShare(float value, math::Random& random) noexcept {
    constexpr double step = 1.0 / 4294967296.0;
    return static_cast<int>(std::floor(static_cast<double>(value) + static_cast<double>(random.nextU64() >> 32U) * step));
}

Terrain3D::Block Terrain3D::findBrushed(const Brush& brush) const {
    checkBrush(brush);
    const int last = options.resolution - 1;
    const float left = (brush.center.x - brush.radius - options.position.x) / spacing;
    const float right = (brush.center.x + brush.radius - options.position.x) / spacing;
    const float front = (brush.center.y - brush.radius - options.position.z) / spacing;
    const float back = (brush.center.y + brush.radius - options.position.z) / spacing;
    if (right < 0.0F || front > static_cast<float>(last) || back < 0.0F || left > static_cast<float>(last)) {
        return Block{};
    }

    // A brush may reach past every whole number, so its edges stop at the terrain before they become samples.
    const auto end = static_cast<float>(last);
    const auto firstColumn = static_cast<int>(std::clamp(std::ceil(left), 0.0F, end));
    const auto lastColumn = static_cast<int>(std::clamp(std::floor(right), 0.0F, end));
    const auto firstRow = static_cast<int>(std::clamp(std::ceil(front), 0.0F, end));
    const auto lastRow = static_cast<int>(std::clamp(std::floor(back), 0.0F, end));
    if (firstColumn > lastColumn || firstRow > lastRow) {
        return Block{};
    }

    return {.column = firstColumn, .row = firstRow, .columns = lastColumn - firstColumn + 1, .rows = lastRow - firstRow + 1};
}

void Terrain3D::applyBrush(const Brush& brush, Edit* before) {
    const Block brushed = findBrushed(brush);
    if (brushed.columns == 0) {
        if (before != nullptr) {
            *before = Edit{};
        }

        return;
    }

    // Only a smoothing brush reads the samples around the ones that it changes, so any other brush copies nothing for itself.
    Edit& held = before != nullptr ? *before : smoothed;
    if (before != nullptr || brush.kind == BrushKind::Smooth) {
        readRegion(brushed, held);
    }

    const int lastColumn = brushed.column + brushed.columns - 1;
    const int lastRow = brushed.row + brushed.rows - 1;
    const float flatHeight = brush.target - options.position.y;
    math::Random random(revision);
    for (int row = brushed.row; row <= lastRow; ++row) {
        for (int column = brushed.column; column <= lastColumn; ++column) {
            const math::Vec2 point{options.position.x + static_cast<float>(column) * spacing, options.position.z + static_cast<float>(row) * spacing};
            const float share = getFalloff(brush, std::sqrt((point - brush.center).getLengthSquared()));
            if (share <= 0.0F) {
                continue;
            }

            const std::size_t sample = static_cast<std::size_t>(row) * static_cast<std::size_t>(options.resolution) + static_cast<std::size_t>(column);
            float& height = heights[sample];
            switch (brush.kind) {
            case BrushKind::Raise:
                height = std::min(height + brush.strength * share, kMaxHeight);
                break;
            case BrushKind::Lower:
                height = std::max(height - brush.strength * share, -kMaxHeight);
                break;
            case BrushKind::Smooth:
                height += (getNeighborhood(held, column, row) - height) * brush.strength * share;
                break;
            case BrushKind::Flatten:
                height += (std::clamp(flatHeight, -kMaxHeight, kMaxHeight) - height) * brush.strength * share;
                break;
            case BrushKind::Paint:
                paint(sample, brush.layer, brush.strength * share, random);
                break;
            case BrushKind::Density: {
                std::uint8_t& value = density[sample * static_cast<std::size_t>(options.densityMaps) + static_cast<std::size_t>(brush.layer)];
                const float room = brush.strength > 0.0F ? static_cast<float>(kFullWeight - value) : static_cast<float>(value);
                value = static_cast<std::uint8_t>(std::clamp(static_cast<int>(value) + roundShare(room * brush.strength * share, random), 0, kFullWeight));
                break;
            }
            case BrushKind::Hole:
            case BrushKind::Fill:
                if (share >= 0.5F) {
                    holes[sample] = brush.kind == BrushKind::Hole ? 1 : 0;
                }
                break;
            }
        }
    }

    if (brush.kind == BrushKind::Paint || brush.kind == BrushKind::Density) {
        ++revision;
    } else {
        changed(brushed.column, brushed.row, lastColumn, lastRow);
    }
    if (brush.kind == BrushKind::Paint) {
        markPainted(brushed.column, brushed.row, lastColumn, lastRow);
    }
}

// The mean of the heights around a sample as they were before the brush, read from the edit inside its region and from the terrain around it.
float Terrain3D::getNeighborhood(const Edit& before, int column, int row) const noexcept {
    const int last = options.resolution - 1;
    float total = 0.0F;
    int count = 0;
    for (int r = std::max(row - 1, 0); r <= std::min(row + 1, last); ++r) {
        for (int c = std::max(column - 1, 0); c <= std::min(column + 1, last); ++c) {
            const bool inside = c >= before.column && c < before.column + before.columns && r >= before.row && r < before.row + before.rows;
            const std::size_t inEdit = static_cast<std::size_t>(r - before.row) * static_cast<std::size_t>(before.columns) + static_cast<std::size_t>(c - before.column);
            const std::size_t inTerrain = static_cast<std::size_t>(r) * static_cast<std::size_t>(options.resolution) + static_cast<std::size_t>(c);
            total += inside ? before.heights[inEdit] : heights[inTerrain];
            ++count;
        }
    }

    return total / static_cast<float>(count);
}

Terrain3D::Edit Terrain3D::undo(const Edit& edit) {
    if (edit.columns == 0 || edit.rows == 0) {
        return Edit{};
    }

    const auto count = static_cast<std::size_t>(std::max(edit.columns, 0)) * static_cast<std::size_t>(std::max(edit.rows, 0));
    const bool fits = edit.column >= 0 && edit.row >= 0 && edit.columns > 0 && edit.rows > 0 && edit.columns <= options.resolution - edit.column && edit.rows <= options.resolution - edit.row;
    if (!fits || edit.heights.size() != count || edit.holes.size() != count || edit.weights.size() != count * static_cast<std::size_t>(options.layers) || edit.density.size() != count * static_cast<std::size_t>(options.densityMaps)) {
        throw std::invalid_argument("The edit does not fit the samples, paint layers and density maps of this terrain. Undo an edit only on the terrain that made it.");
    }

    Edit redo;
    writeRegion(edit, &redo);
    return redo;
}

std::uint8_t Terrain3D::getWeight(int layer, int column, int row) const {
    checkLayer(layer, options.layers, "paint layer");
    return weights[getIndex(column, row) * static_cast<std::size_t>(options.layers) + static_cast<std::size_t>(layer)];
}

std::uint8_t Terrain3D::getDensity(int map, int column, int row) const {
    checkLayer(map, options.densityMaps, "density map");
    return density[getIndex(column, row) * static_cast<std::size_t>(options.densityMaps) + static_cast<std::size_t>(map)];
}

void Terrain3D::setDensity(int map, int column, int row, std::uint8_t value) {
    checkLayer(map, options.densityMaps, "density map");
    density[getIndex(column, row) * static_cast<std::size_t>(options.densityMaps) + static_cast<std::size_t>(map)] = value;
    ++revision;
}

float Terrain3D::sampleDensity(int map, float x, float z) const {
    checkLayer(map, options.densityMaps, "density map");
    const float last = static_cast<float>(options.resolution - 1);
    const float u = (x - options.position.x) / spacing;
    const float v = (z - options.position.z) / spacing;
    if (!(u >= 0.0F && u <= last && v >= 0.0F && v <= last)) {
        return 0.0F;
    }

    const int column = std::min(static_cast<int>(u), options.resolution - 2);
    const int row = std::min(static_cast<int>(v), options.resolution - 2);
    const float across = u - static_cast<float>(column);
    const float along = v - static_cast<float>(row);
    const float corner = getDensityAt(map, column, row);
    const float nearRow = corner + (getDensityAt(map, column + 1, row) - corner) * across;
    const float side = getDensityAt(map, column, row + 1);
    const float farRow = side + (getDensityAt(map, column + 1, row + 1) - side) * across;
    return (nearRow + (farRow - nearRow) * along) / static_cast<float>(kFullWeight);
}

const Terrain3D::Range& Terrain3D::getRange(int level, int column, int row) const {
    if (level < 0 || level >= getLevelCount()) {
        throw std::out_of_range(std::format("The terrain has chunk levels from 0 to {}, so it has no level {}.", getLevelCount() - 1, level));
    }

    const int side = getChunksPerSide(level);
    if (column < 0 || row < 0 || column >= side || row >= side) {
        throw std::out_of_range(std::format("Level {} of the terrain has {} chunks on each side, so it has no chunk at column {} and row {}.", level, side, column, row));
    }

    return ranges[static_cast<std::size_t>(level)][static_cast<std::size_t>(row) * static_cast<std::size_t>(side) + static_cast<std::size_t>(column)];
}

bool Terrain3D::hasHole(int column, int row, int lastColumn, int lastRow) const noexcept {
    for (int r = std::max(row, 0); r <= std::min(lastRow, options.resolution - 1); ++r) {
        for (int c = std::max(column, 0); c <= std::min(lastColumn, options.resolution - 1); ++c) {
            if (isHoleAt(c, r)) {
                return true;
            }
        }
    }

    return false;
}

void Terrain3D::markPainted(int column, int row, int lastColumn, int lastRow) noexcept {
    const int side = getChunksPerSide(0);
    const int lastChunkColumn = std::min(lastColumn / options.chunkCells, side - 1);
    const int lastChunkRow = std::min(lastRow / options.chunkCells, side - 1);
    for (int chunkRow = std::min(row / options.chunkCells, side - 1); chunkRow <= lastChunkRow; ++chunkRow) {
        for (int chunkColumn = std::min(column / options.chunkCells, side - 1); chunkColumn <= lastChunkColumn; ++chunkColumn) {
            painted[static_cast<std::size_t>(chunkRow) * static_cast<std::size_t>(side) + static_cast<std::size_t>(chunkColumn)] = revision;
        }
    }
}

// Each sample belongs to one chunk here, and the last chunk of a side also holds the last sample.
std::optional<Terrain3D::Block> Terrain3D::findPainted(std::uint32_t since) const noexcept {
    if (since == revision) {
        return std::nullopt;
    }

    const int side = getChunksPerSide(0);
    int first = side;
    int last = -1;
    int firstRow = side;
    int lastRow = -1;
    for (int row = 0; row < side; ++row) {
        for (int column = 0; column < side; ++column) {
            if (painted[static_cast<std::size_t>(row) * static_cast<std::size_t>(side) + static_cast<std::size_t>(column)] > since) {
                first = std::min(first, column);
                last = std::max(last, column);
                firstRow = std::min(firstRow, row);
                lastRow = row;
            }
        }
    }

    if (last < 0) {
        return std::nullopt;
    }

    const int endColumn = last == side - 1 ? options.resolution : (last + 1) * options.chunkCells;
    const int endRow = lastRow == side - 1 ? options.resolution : (lastRow + 1) * options.chunkCells;
    return Block{.column = first * options.chunkCells, .row = firstRow * options.chunkCells, .columns = endColumn - first * options.chunkCells, .rows = endRow - firstRow * options.chunkCells};
}

// Brings the ranges of the chunks whose meshes read a sample of the region up to date, from the smallest chunks to the whole terrain. Chunks share the samples of their edges, and the normals there read one sample past them.
void Terrain3D::changed(int column, int row, int lastColumn, int lastRow) {
    ++revision;
    const int cells = options.chunkCells;
    const int side = getChunksPerSide(0);
    int firstChunkColumn = std::max(column - 2, 0) / cells;
    int firstChunkRow = std::max(row - 2, 0) / cells;
    int lastChunkColumn = std::min((lastColumn + 1) / cells, side - 1);
    int lastChunkRow = std::min((lastRow + 1) / cells, side - 1);
    for (int chunkRow = firstChunkRow; chunkRow <= lastChunkRow; ++chunkRow) {
        for (int chunkColumn = firstChunkColumn; chunkColumn <= lastChunkColumn; ++chunkColumn) {
            Range range{.minimum = std::numeric_limits<float>::max(), .maximum = std::numeric_limits<float>::lowest(), .holes = 0, .revision = revision};
            for (int r = chunkRow * cells; r <= (chunkRow + 1) * cells; ++r) {
                for (int c = chunkColumn * cells; c <= (chunkColumn + 1) * cells; ++c) {
                    const std::size_t sample = static_cast<std::size_t>(r) * static_cast<std::size_t>(options.resolution) + static_cast<std::size_t>(c);
                    range.minimum = std::min(range.minimum, heights[sample]);
                    range.maximum = std::max(range.maximum, heights[sample]);
                    range.holes += holes[sample];
                }
            }

            ranges[0][static_cast<std::size_t>(chunkRow) * static_cast<std::size_t>(side) + static_cast<std::size_t>(chunkColumn)] = range;
        }
    }

    for (std::size_t level = 1; level < ranges.size(); ++level) {
        firstChunkColumn /= 2;
        firstChunkRow /= 2;
        lastChunkColumn /= 2;
        lastChunkRow /= 2;
        const auto parentSide = static_cast<std::size_t>(getChunksPerSide(static_cast<int>(level)));
        const std::size_t childSide = parentSide * 2;
        for (int chunkRow = firstChunkRow; chunkRow <= lastChunkRow; ++chunkRow) {
            for (int chunkColumn = firstChunkColumn; chunkColumn <= lastChunkColumn; ++chunkColumn) {
                Range range{.minimum = std::numeric_limits<float>::max(), .maximum = std::numeric_limits<float>::lowest(), .holes = 0, .revision = 0};
                for (std::size_t child = 0; child < 4; ++child) {
                    const std::size_t childColumn = static_cast<std::size_t>(chunkColumn) * 2 + child % 2;
                    const std::size_t childRow = static_cast<std::size_t>(chunkRow) * 2 + child / 2;
                    const Range& part = ranges[level - 1][childRow * childSide + childColumn];
                    range.minimum = std::min(range.minimum, part.minimum);
                    range.maximum = std::max(range.maximum, part.maximum);
                    range.holes += part.holes;
                    range.revision = std::max(range.revision, part.revision);
                }

                ranges[level][static_cast<std::size_t>(chunkRow) * parentSide + static_cast<std::size_t>(chunkColumn)] = range;
            }
        }
    }
}

physics3d::CollisionShape3D::HeightField Terrain3D::toHeightField() const {
    physics3d::CollisionShape3D::HeightField field{.heights = heights, .sampleCount = options.resolution, .scale = {spacing, 1.0F, spacing}, .offset = options.position, .holes = {}};
    for (std::size_t sample = 0; sample < holes.size(); ++sample) {
        if (holes[sample] != 0) {
            field.holes.push_back(static_cast<std::uint32_t>(sample));
        }
    }

    return field;
}

void Terrain3D::addTo(navigation3d::SourceGeometry3D& geometry, std::string_view area) const {
    std::vector<math::Vec3> positions;
    positions.reserve(heights.size());
    for (int row = 0; row < options.resolution; ++row) {
        for (int column = 0; column < options.resolution; ++column) {
            positions.push_back(getCorner(column, row));
        }
    }

    std::vector<std::uint32_t> indices;
    const auto side = static_cast<std::uint32_t>(options.resolution);
    for (int row = 0; row + 1 < options.resolution; ++row) {
        for (int column = 0; column + 1 < options.resolution; ++column) {
            if (isHoleAt(column, row) || isHoleAt(column + 1, row + 1)) {
                continue;
            }

            const std::uint32_t corner = static_cast<std::uint32_t>(row) * side + static_cast<std::uint32_t>(column);
            if (!isHoleAt(column, row + 1)) {
                indices.insert(indices.end(), {corner, corner + side, corner + side + 1});
            }
            if (!isHoleAt(column + 1, row)) {
                indices.insert(indices.end(), {corner, corner + side + 1, corner + 1});
            }
        }
    }

    // A mesh without indices lists every triangle by its positions, so a terrain made of holes adds nothing.
    if (!indices.empty()) {
        geometry.addMesh(positions, indices, math::Mat4::identity(), area);
    }
}

} // namespace haylen::terrain3d
