#include "3d/navigation/VolumeBaker3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/math/Geometry3D.hpp"

namespace haylen::navigation3d {

std::shared_ptr<NavVolume3D::State> VolumeBaker3D::bake(const SourceGeometry3D& source, const NavVolume3D::Settings& settings, core::JobSystem* jobs) {
    settings.validate();
    auto state = std::make_shared<NavVolume3D::State>();
    state->settings = settings;
    const Space space = makeSpace(source, settings, *state);

    // The parts of the space two levels below the root, in the order of their bits, which is the order the root reaches them in.
    const int depth = std::min(kPartDepth, state->levels);
    const std::uint32_t partsPerSide = std::uint32_t{1} << static_cast<std::uint32_t>(depth);
    std::vector<Part> parts(std::size_t{partsPerSide} * partsPerSide * partsPerSide);
    for (std::size_t index = 0; index < parts.size(); ++index) {
        Voxel min{};
        for (int level = 0; level < depth; ++level) {
            const auto child = static_cast<std::uint32_t>((index >> static_cast<std::size_t>((depth - 1 - level) * 3)) & 7U);
            const std::uint32_t half = std::uint32_t{1} << static_cast<std::uint32_t>(state->levels - 1 - level);
            min[0] += (child & 1U) * half;
            min[1] += ((child >> 1U) & 1U) * half;
            min[2] += ((child >> 2U) & 1U) * half;
        }
        parts[index].min = min;
        parts[index].level = state->levels - depth;
    }

    // clang-format off
    const auto bakeParts = [&space, &parts](std::size_t begin, std::size_t end) {
        for (std::size_t index = begin; index < end; ++index) {
            Part& part = parts[index];
            const math::Box3D grown = getNodeBox(space, part.min, part.level).expanded(space.radius);
            for (std::size_t triangle = 0; triangle < space.triangles.size(); ++triangle) {
                if (space.triangleBounds[triangle].intersects(grown)) {
                    part.triangles.push_back(static_cast<std::uint32_t>(triangle));
                }
            }
            for (std::size_t prism = 0; prism < space.prisms.size(); ++prism) {
                part.prisms.push_back(static_cast<std::uint32_t>(prism));
            }

            part.root = bakeNode(space, part, part.min, part.level, {0, part.triangles.size()}, {0, part.prisms.size()});
            part.triangles = {};
            part.prisms = {};
        }
    };
    // clang-format on
    if (jobs != nullptr) {
        jobs->parallelFor(0, parts.size(), 1, bakeParts);
    } else {
        bakeParts(0, parts.size());
    }

    std::size_t next = 0;
    state->nodes.emplace_back();
    const Node root = joinParts(state->nodes, parts, next, depth);
    state->nodes[0] = root;

    collectCells(*state, 0, {0, 0, 0}, state->levels);
    connectCells(*state, jobs);
    return state;
}

VolumeBaker3D::Space VolumeBaker3D::makeSpace(const SourceGeometry3D& source, const NavVolume3D::Settings& settings, NavVolume3D::State& state) {
    if (!settings.bounds && source.isEmpty()) {
        throw std::invalid_argument("A navigation volume fills the bounds of its geometry, which holds no triangles, so give it the setting \"bounds\".");
    }

    const math::Box3D bounds = settings.bounds.value_or(source.getBounds());
    const math::Vec3 size = bounds.getSize();
    std::uint32_t longest = 1;
    for (const float length : {size.x, size.y, size.z}) {
        const float voxels = std::max(1.0F, std::ceil(length / settings.cellSize));
        if (voxels > static_cast<float>(NavVolume3D::Settings::kMaxSideCells)) {
            throw std::invalid_argument("The bounds of a navigation volume hold more than 16384 voxels of its \"cellSize\" on a side. Give it larger cells or smaller bounds.");
        }
        longest = std::max(longest, static_cast<std::uint32_t>(voxels));
    }

    Space space{.origin = bounds.min, .cellSize = settings.cellSize, .radius = settings.agentRadius, .extent = {}, .triangles = {}, .triangleBounds = {}, .prisms = {}};
    space.extent = {static_cast<std::uint32_t>(std::max(1.0F, std::ceil(size.x / settings.cellSize))), static_cast<std::uint32_t>(std::max(1.0F, std::ceil(size.y / settings.cellSize))), static_cast<std::uint32_t>(std::max(1.0F, std::ceil(size.z / settings.cellSize)))};
    while ((std::uint32_t{1} << static_cast<std::uint32_t>(state.levels)) < longest) {
        ++state.levels;
    }

    state.origin = bounds.min;
    state.extent = space.extent;
    const math::Vec3 filled{static_cast<float>(space.extent[0]), static_cast<float>(space.extent[1]), static_cast<float>(space.extent[2])};
    state.bounds = {bounds.min, bounds.min + filled * settings.cellSize};
    state.areas = {std::string(NavVolume3D::kOpen)};

    const std::vector<float>& vertices = source.getVertices();
    const std::vector<std::int32_t>& corners = source.getTriangles();
    // clang-format off
    const auto vertexAt = [&vertices](std::int32_t index) {
        const auto base = static_cast<std::size_t>(index) * 3;
        return math::Vec3{vertices[base], vertices[base + 1], vertices[base + 2]};
    };
    // clang-format on
    space.triangles.reserve(source.getTriangleCount());
    space.triangleBounds.reserve(source.getTriangleCount());
    for (std::size_t triangle = 0; triangle < source.getTriangleCount(); ++triangle) {
        const math::Triangle3D placed{vertexAt(corners[triangle * 3]), vertexAt(corners[triangle * 3 + 1]), vertexAt(corners[triangle * 3 + 2])};
        space.triangles.push_back(placed);
        space.triangleBounds.push_back(math::Box3D{math::Vec3::min(placed.a, math::Vec3::min(placed.b, placed.c)), math::Vec3::max(placed.a, math::Vec3::max(placed.b, placed.c))});
    }

    // The volumes of the geometry name their areas by the names of the geometry, which take the next free area of the volume as they first appear.
    for (const SourceGeometry3D::MarkedVolume& marked : source.getVolumes()) {
        Prism prism{.outline = {}, .bottom = marked.bottom, .top = marked.top, .area = SourceGeometry3D::kNoneArea};
        for (std::size_t point = 0; point + 2 < marked.outline.size(); point += 3) {
            prism.outline.push_back({marked.outline[point], marked.outline[point + 2]});
        }
        if (marked.area != SourceGeometry3D::kNoneArea) {
            const std::string& name = source.getAreas()[marked.area - 1U];
            const auto found = std::ranges::find(state.areas, name);
            if (found == state.areas.end() && state.areas.size() == SourceGeometry3D::kMaxAreas) {
                throw std::invalid_argument("A navigation volume holds at most 63 areas besides \"none\", so the area \"" + name + "\" does not fit.");
            }
            if (found == state.areas.end()) {
                state.areas.push_back(name);
            }
            prism.area = static_cast<std::uint8_t>(std::ranges::find(state.areas, name) - state.areas.begin() + 1);
        }
        space.prisms.push_back(std::move(prism));
    }

    return space;
}

math::Box3D VolumeBaker3D::getNodeBox(const Space& space, Voxel min, int level) noexcept {
    const std::uint32_t size = std::uint32_t{1} << static_cast<std::uint32_t>(level);
    const math::Vec3 low{static_cast<float>(min[0]), static_cast<float>(min[1]), static_cast<float>(min[2])};
    const math::Vec3 high{static_cast<float>(std::min(min[0] + size, space.extent[0])), static_cast<float>(std::min(min[1] + size, space.extent[1])), static_cast<float>(std::min(min[2] + size, space.extent[2]))};
    return {space.origin + low * space.cellSize, space.origin + high * space.cellSize};
}

VolumeBaker3D::Node VolumeBaker3D::bakeNode(const Space& space, Part& part, Voxel min, int level, std::pair<std::size_t, std::size_t> triangles, std::pair<std::size_t, std::size_t> prisms) {
    for (std::size_t axis = 0; axis < 3; ++axis) {
        if (min[axis] >= space.extent[axis]) {
            return {.kind = NodeKind::Closed, .area = 0, .index = 0};
        }
    }

    // The triangles and volumes that reach this node, on top of the stacks of the part, which the children read and which go once the node is baked.
    const math::Box3D box = getNodeBox(space, min, level);
    const math::Box3D grown = box.expanded(space.radius);
    const std::size_t triangleBegin = part.triangles.size();
    for (std::size_t entry = triangles.first; entry < triangles.second; ++entry) {
        const std::uint32_t triangle = part.triangles[entry];
        if (space.triangleBounds[triangle].intersects(grown) && math::Geometry3D::intersects(space.triangles[triangle], grown)) {
            part.triangles.push_back(triangle);
        }
    }
    const std::size_t prismBegin = part.prisms.size();
    for (std::size_t entry = prisms.first; entry < prisms.second; ++entry) {
        const std::uint32_t prism = part.prisms[entry];
        if (overlaps(space.prisms[prism], box)) {
            part.prisms.push_back(prism);
        }
    }
    const std::pair<std::size_t, std::size_t> touching{triangleBegin, part.triangles.size()};
    const std::pair<std::size_t, std::size_t> marking{prismBegin, part.prisms.size()};

    std::optional<Node> leaf;
    if (level == 0) {
        const std::uint8_t area = touching.first != touching.second ? SourceGeometry3D::kNoneArea : getVoxelArea(space, part, min, marking);
        leaf = Node{.kind = area == SourceGeometry3D::kNoneArea ? NodeKind::Closed : NodeKind::Open, .area = area, .index = 0};
    } else if (touching.first == touching.second && marking.first == marking.second) {
        leaf = Node{.kind = NodeKind::Open, .area = NavVolume3D::kOpenArea, .index = 0};
    } else if (touching.first == touching.second) {
        // The last volume that reaches the node wins, so a node inside it takes its area whole.
        const Prism& last = space.prisms[part.prisms[marking.second - 1]];
        const bool holds = last.bottom <= box.min.y && box.max.y <= last.top && contains(last, {box.min.x, box.min.z}) && contains(last, {box.max.x, box.min.z}) && contains(last, {box.min.x, box.max.z}) && contains(last, {box.max.x, box.max.z});
        if (holds) {
            leaf = Node{.kind = last.area == SourceGeometry3D::kNoneArea ? NodeKind::Closed : NodeKind::Open, .area = last.area, .index = 0};
        }
    }
    if (leaf) {
        part.triangles.resize(triangleBegin);
        part.prisms.resize(prismBegin);
        return *leaf;
    }

    const std::size_t first = part.nodes.size();
    part.nodes.resize(first + 8);
    const std::uint32_t half = std::uint32_t{1} << static_cast<std::uint32_t>(level - 1);
    for (std::uint32_t child = 0; child < 8; ++child) {
        const Voxel childMin{min[0] + (child & 1U) * half, min[1] + ((child >> 1U) & 1U) * half, min[2] + ((child >> 2U) & 1U) * half};
        const Node baked = bakeNode(space, part, childMin, level - 1, touching, marking);
        part.nodes[first + child] = baked;
    }
    part.triangles.resize(triangleBegin);
    part.prisms.resize(prismBegin);

    // Eight leaves of one kind and area are one leaf, and nothing lies below them, so they leave the end of the nodes.
    const std::optional<Node> merged = mergeLeaves(std::span(part.nodes).subspan(first, 8));
    if (merged) {
        part.nodes.resize(first);
        return *merged;
    }

    return {.kind = NodeKind::Branch, .area = 0, .index = static_cast<std::uint32_t>(first)};
}

VolumeBaker3D::Node VolumeBaker3D::joinParts(std::vector<Node>& nodes, std::span<const Part> parts, std::size_t& next, int depth) {
    if (depth == 0) {
        const Part& part = parts[next++];
        if (part.root.kind != NodeKind::Branch) {
            return part.root;
        }

        const auto offset = static_cast<std::uint32_t>(nodes.size());
        for (Node node : part.nodes) {
            if (node.kind == NodeKind::Branch) {
                node.index += offset;
            }
            nodes.push_back(node);
        }
        return {.kind = NodeKind::Branch, .area = 0, .index = part.root.index + offset};
    }

    const std::size_t first = nodes.size();
    nodes.resize(first + 8);
    for (std::size_t child = 0; child < 8; ++child) {
        const Node joined = joinParts(nodes, parts, next, depth - 1);
        nodes[first + child] = joined;
    }

    const std::optional<Node> merged = mergeLeaves(std::span(nodes).subspan(first, 8));
    if (merged) {
        nodes.resize(first);
        return *merged;
    }

    return {.kind = NodeKind::Branch, .area = 0, .index = static_cast<std::uint32_t>(first)};
}

std::optional<VolumeBaker3D::Node> VolumeBaker3D::mergeLeaves(std::span<const Node> children) noexcept {
    const Node first = children.front();
    if (first.kind == NodeKind::Branch || !std::ranges::all_of(children, [&first](const Node& node) { return node == first; })) {
        return std::nullopt;
    }

    return first;
}

std::uint8_t VolumeBaker3D::getVoxelArea(const Space& space, const Part& part, Voxel voxel, std::pair<std::size_t, std::size_t> prisms) noexcept {
    const math::Vec3 center = space.origin + math::Vec3{static_cast<float>(voxel[0]) + 0.5F, static_cast<float>(voxel[1]) + 0.5F, static_cast<float>(voxel[2]) + 0.5F} * space.cellSize;
    for (std::size_t entry = prisms.second; entry > prisms.first; --entry) {
        const Prism& prism = space.prisms[part.prisms[entry - 1]];
        if (center.y >= prism.bottom && center.y <= prism.top && contains(prism, {center.x, center.z})) {
            return prism.area;
        }
    }

    return NavVolume3D::kOpenArea;
}

// A point lies in a convex outline when it lies on the same side of every edge, whichever way the outline runs.
bool VolumeBaker3D::contains(const Prism& prism, math::Vec2 point) noexcept {
    bool left = false;
    bool right = false;
    for (std::size_t index = 0; index < prism.outline.size(); ++index) {
        const math::Vec2 start = prism.outline[index];
        const math::Vec2 end = prism.outline[(index + 1) % prism.outline.size()];
        const float side = math::Vec2::cross(end - start, point - start);
        left = left || side > 0.0F;
        right = right || side < 0.0F;
    }

    return !(left && right);
}

// A convex outline and a box on the ground are apart when the axes of the box or the normal of an edge of the outline separate their shadows.
bool VolumeBaker3D::overlaps(const Prism& prism, const math::Box3D& box) noexcept {
    if (prism.bottom > box.max.y || prism.top < box.min.y) {
        return false;
    }

    const std::array<math::Vec2, 4> corners{math::Vec2{box.min.x, box.min.z}, math::Vec2{box.max.x, box.min.z}, math::Vec2{box.max.x, box.max.z}, math::Vec2{box.min.x, box.max.z}};
    // clang-format off
    const auto separates = [&](math::Vec2 axis) {
        float outlineLow = math::Vec2::dot(prism.outline.front(), axis);
        float outlineHigh = outlineLow;
        for (const math::Vec2 point : prism.outline) {
            outlineLow = std::min(outlineLow, math::Vec2::dot(point, axis));
            outlineHigh = std::max(outlineHigh, math::Vec2::dot(point, axis));
        }
        float boxLow = math::Vec2::dot(corners[0], axis);
        float boxHigh = boxLow;
        for (const math::Vec2 corner : corners) {
            boxLow = std::min(boxLow, math::Vec2::dot(corner, axis));
            boxHigh = std::max(boxHigh, math::Vec2::dot(corner, axis));
        }
        return outlineHigh < boxLow || boxHigh < outlineLow;
    };
    // clang-format on

    if (separates({1.0F, 0.0F}) || separates({0.0F, 1.0F})) {
        return false;
    }
    for (std::size_t index = 0; index < prism.outline.size(); ++index) {
        const math::Vec2 edge = prism.outline[(index + 1) % prism.outline.size()] - prism.outline[index];
        if (separates({-edge.y, edge.x})) {
            return false;
        }
    }

    return true;
}

void VolumeBaker3D::collectCells(NavVolume3D::State& state, std::uint32_t index, Voxel min, int level) {
    Node& node = state.nodes[index];
    if (node.kind == NodeKind::Open) {
        node.index = static_cast<std::uint32_t>(state.cells.size());
        state.cells.push_back({.min = {static_cast<std::uint16_t>(min[0]), static_cast<std::uint16_t>(min[1]), static_cast<std::uint16_t>(min[2])}, .level = static_cast<std::uint8_t>(level), .area = node.area});
        return;
    }
    if (node.kind == NodeKind::Closed) {
        return;
    }

    const std::uint32_t first = node.index;
    const std::uint32_t half = std::uint32_t{1} << static_cast<std::uint32_t>(level - 1);
    for (std::uint32_t child = 0; child < 8; ++child) {
        const Voxel childMin{min[0] + (child & 1U) * half, min[1] + ((child >> 1U) & 1U) * half, min[2] + ((child >> 2U) & 1U) * half};
        collectCells(state, first + child, childMin, level - 1);
    }
}

void VolumeBaker3D::connectCells(NavVolume3D::State& state, core::JobSystem* jobs) {
    const std::size_t cellCount = state.cells.size();
    const std::uint32_t side = state.getSide();
    std::vector<std::vector<std::pair<std::uint32_t, std::uint32_t>>> faces((cellCount + kFaceChunk - 1) / kFaceChunk);

    // Each cell finds the cells across its faces toward larger coordinates, which find it in turn across theirs.
    // clang-format off
    const auto connect = [&state, &faces, cellCount, side](std::size_t begin, std::size_t end) {
        for (std::size_t chunk = begin; chunk < end; ++chunk) {
            for (std::size_t cell = chunk * kFaceChunk; cell < std::min(cellCount, (chunk + 1) * kFaceChunk); ++cell) {
                const NavVolume3D::State::CellData& data = state.cells[cell];
                const std::uint32_t size = std::uint32_t{1} << data.level;
                for (std::size_t axis = 0; axis < 3; ++axis) {
                    const std::uint32_t face = data.min[axis] + size;
                    if (face >= side) {
                        continue;
                    }

                    Voxel min{data.min[0], data.min[1], data.min[2]};
                    Voxel max{min[0] + size, min[1] + size, min[2] + size};
                    min[axis] = face;
                    max[axis] = face + 1U;
                    state.visitCells(min, max, [&faces, chunk, cell](std::uint32_t neighbor) { faces[chunk].emplace_back(static_cast<std::uint32_t>(cell), neighbor); });
                }
            }
        }
    };
    // clang-format on
    if (jobs != nullptr) {
        jobs->parallelFor(0, faces.size(), 1, connect);
    } else {
        connect(0, faces.size());
    }

    std::vector<std::uint32_t> counts(cellCount, 0);
    for (const auto& chunk : faces) {
        for (const auto& [cell, neighbor] : chunk) {
            ++counts[cell];
            ++counts[neighbor];
        }
    }

    state.firstNeighbor.assign(cellCount + 1, 0);
    for (std::size_t cell = 0; cell < cellCount; ++cell) {
        state.firstNeighbor[cell + 1] = state.firstNeighbor[cell] + counts[cell];
    }

    std::vector<std::uint32_t> cursor(state.firstNeighbor.begin(), state.firstNeighbor.end() - 1);
    state.neighbors.resize(state.firstNeighbor.back());
    for (const auto& chunk : faces) {
        for (const auto& [cell, neighbor] : chunk) {
            state.neighbors[cursor[cell]++] = neighbor;
            state.neighbors[cursor[neighbor]++] = cell;
        }
    }
}

} // namespace haylen::navigation3d
