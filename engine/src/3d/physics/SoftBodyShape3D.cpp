#include "haylen/3d/physics/SoftBodyShape3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <stdexcept>

#include "haylen/math/Math.hpp"

namespace haylen::physics3d {

const std::array<std::pair<std::string_view, SoftBodyShape3D::Bend>, 3> SoftBodyShape3D::kBendNames{{{"none", Bend::None}, {"distance", Bend::Distance}, {"dihedral", Bend::Dihedral}}};
const std::array<std::pair<std::string_view, SoftBodyShape3D::Tether>, 3> SoftBodyShape3D::kTetherNames{{{"none", Tether::None}, {"straight", Tether::Straight}, {"geodesic", Tether::Geodesic}}};
const std::array<std::pair<std::string_view, SoftBodyShape3D::Cloth::Pin>, 5> SoftBodyShape3D::kPinNames{{{"none", Cloth::Pin::None}, {"topEdge", Cloth::Pin::TopEdge}, {"topCorners", Cloth::Pin::TopCorners}, {"corners", Cloth::Pin::Corners}, {"leftEdge", Cloth::Pin::LeftEdge}}};

SoftBodyShape3D::SoftBodyShape3D(std::vector<math::Vec3> restVertices, std::vector<std::array<std::uint32_t, 3>> restFaces, std::vector<std::uint32_t> pinnedVertices, std::size_t jointCount) noexcept : vertices(std::move(restVertices)), faces(std::move(restFaces)), pinned(std::move(pinnedVertices)), joints(jointCount) {}

std::optional<SoftBodyShape3D::Bend> SoftBodyShape3D::bendFromName(std::string_view name) noexcept {
    const auto found = std::ranges::find(kBendNames, name, &std::pair<std::string_view, Bend>::first);
    return found != kBendNames.end() ? std::optional(found->second) : std::nullopt;
}

std::string_view SoftBodyShape3D::bendName(Bend value) noexcept {
    return std::ranges::find(kBendNames, value, &std::pair<std::string_view, Bend>::second)->first;
}

std::optional<SoftBodyShape3D::Tether> SoftBodyShape3D::tetherFromName(std::string_view name) noexcept {
    const auto found = std::ranges::find(kTetherNames, name, &std::pair<std::string_view, Tether>::first);
    return found != kTetherNames.end() ? std::optional(found->second) : std::nullopt;
}

std::string_view SoftBodyShape3D::tetherName(Tether value) noexcept {
    return std::ranges::find(kTetherNames, value, &std::pair<std::string_view, Tether>::second)->first;
}

std::optional<SoftBodyShape3D::Cloth::Pin> SoftBodyShape3D::pinFromName(std::string_view name) noexcept {
    const auto found = std::ranges::find(kPinNames, name, &std::pair<std::string_view, Cloth::Pin>::first);
    return found != kPinNames.end() ? std::optional(found->second) : std::nullopt;
}

std::string_view SoftBodyShape3D::pinName(Cloth::Pin value) noexcept {
    return std::ranges::find(kPinNames, value, &std::pair<std::string_view, Cloth::Pin>::second)->first;
}

math::Box SoftBodyShape3D::getBounds() const noexcept {
    math::Box bounds{vertices.front(), vertices.front()};
    for (const math::Vec3 vertex : vertices) {
        bounds = bounds.merged(vertex);
    }

    return bounds;
}

void SoftBodyShape3D::requireSide(std::string_view what, int value, int least) {
    if (value < least || value > kMaxSide) {
        throw std::invalid_argument(std::format("The {} of a 3D soft body take {} to {}.", what, least, kMaxSide));
    }
}

void SoftBodyShape3D::requireVertex(std::string_view what, std::uint32_t vertex, std::size_t count) {
    if (vertex >= count) {
        throw std::invalid_argument(std::format("The {} of a 3D soft body name a vertex past the last of its {} vertices.", what, count));
    }
}

template <std::size_t Count> void SoftBodyShape3D::requireDistinct(std::string_view what, const std::array<std::uint32_t, Count>& corners, std::size_t count) {
    for (std::size_t index = 0; index < Count; ++index) {
        requireVertex(what, corners[index], count);
        for (std::size_t other = index + 1; other < Count; ++other) {
            if (corners[index] == corners[other]) {
                throw std::invalid_argument(std::format("The {} of a 3D soft body join different vertices, and one of them names a vertex twice.", what));
            }
        }
    }
}

void SoftBodyShape3D::requireApart(std::string_view what, const std::vector<math::Vec3>& vertices, std::uint32_t first, std::uint32_t second) {
    if (vertices[first] == vertices[second]) {
        throw std::invalid_argument(std::format("The {} of a 3D soft body join vertices at different places, and one of them joins two vertices at the same place.", what));
    }
}

void SoftBodyShape3D::addQuad(Settings& settings, std::uint32_t first, std::uint32_t second, std::uint32_t third, std::uint32_t fourth) {
    settings.faces.push_back({first, second, third});
    settings.faces.push_back({first, third, fourth});
}

// The faces of the grid run counter-clockwise as seen from `+z`, and a pinned cloth hangs by geodesic tethers so it never stretches under its weight.
SoftBodyShape3D::Settings SoftBodyShape3D::Settings::cloth(const Cloth& cloth) {
    requireSide("columns and rows of a cloth", std::min(cloth.columns, cloth.rows), kMinSide);
    requireSide("columns and rows of a cloth", std::max(cloth.columns, cloth.rows), kMinSide);
    if (!std::isfinite(cloth.width) || !std::isfinite(cloth.height) || cloth.width <= 0.0F || cloth.height <= 0.0F) {
        throw std::invalid_argument("The width and height of a 3D cloth must be finite numbers above zero.");
    }

    const auto columns = static_cast<std::uint32_t>(cloth.columns);
    const auto rows = static_cast<std::uint32_t>(cloth.rows);
    const auto at = [columns](std::uint32_t row, std::uint32_t column) { return row * columns + column; };
    Settings settings;
    settings.vertices.reserve(static_cast<std::size_t>(columns) * rows);
    for (std::uint32_t row = 0; row < rows; ++row) {
        for (std::uint32_t column = 0; column < columns; ++column) {
            const float x = cloth.width * (static_cast<float>(column) / static_cast<float>(columns - 1) - 0.5F);
            const float y = cloth.height * (0.5F - static_cast<float>(row) / static_cast<float>(rows - 1));
            settings.vertices.push_back({x, y, 0.0F});
        }
    }

    // The quads split along alternating diagonals, so the grid has no grain that leans the cloth to one side.
    for (std::uint32_t row = 0; row + 1 < rows; ++row) {
        for (std::uint32_t column = 0; column + 1 < columns; ++column) {
            if ((row + column) % 2 == 0) {
                addQuad(settings, at(row, column), at(row + 1, column), at(row + 1, column + 1), at(row, column + 1));
            } else {
                addQuad(settings, at(row + 1, column), at(row + 1, column + 1), at(row, column + 1), at(row, column));
            }
        }
    }

    switch (cloth.pin) {
    case Cloth::Pin::None:
        break;
    case Cloth::Pin::TopEdge:
        for (std::uint32_t column = 0; column < columns; ++column) {
            settings.pinned.push_back(at(0, column));
        }
        break;
    case Cloth::Pin::TopCorners:
        settings.pinned = {at(0, 0), at(0, columns - 1)};
        break;
    case Cloth::Pin::Corners:
        settings.pinned = {at(0, 0), at(0, columns - 1), at(rows - 1, 0), at(rows - 1, columns - 1)};
        break;
    case Cloth::Pin::LeftEdge:
        for (std::uint32_t row = 0; row < rows; ++row) {
            settings.pinned.push_back(at(row, 0));
        }
        break;
    }

    settings.tether = settings.pinned.empty() ? Tether::None : Tether::Geodesic;
    return settings;
}

// A rope bends through an edge across each two links, which holds it as stiff as the bend compliance allows.
SoftBodyShape3D::Settings SoftBodyShape3D::Settings::rope(const Rope& rope) {
    requireSide("segments of a rope", rope.segments, 1);
    const bool finite = std::isfinite(rope.start.x) && std::isfinite(rope.start.y) && std::isfinite(rope.start.z) && std::isfinite(rope.end.x) && std::isfinite(rope.end.y) && std::isfinite(rope.end.z);
    if (!finite || math::Vec3::distance(rope.start, rope.end) <= 0.0F) {
        throw std::invalid_argument("A 3D rope runs between two different points with finite coordinates.");
    }

    const auto segments = static_cast<std::uint32_t>(rope.segments);
    Settings settings;
    settings.bend = Bend::None;
    settings.vertices.reserve(segments + 1);
    for (std::uint32_t index = 0; index <= segments; ++index) {
        const float share = static_cast<float>(index) / static_cast<float>(segments);
        settings.vertices.push_back(rope.start + (rope.end - rope.start) * share);
    }

    for (std::uint32_t index = 0; index < segments; ++index) {
        settings.edges.push_back({.first = index, .second = index + 1});
        if (index + 2 <= segments) {
            settings.edges.push_back({.first = index, .second = index + 2, .bend = true});
        }
    }

    if (rope.pinStart) {
        settings.pinned.push_back(0);
    }

    if (rope.pinEnd) {
        settings.pinned.push_back(segments);
    }

    settings.tether = settings.pinned.empty() ? Tether::None : Tether::Straight;
    return settings;
}

// Six tetrahedra fill each cell of the grid, the edges of the grid hold its inside, and the faces of its sides point out of it.
SoftBodyShape3D::Settings SoftBodyShape3D::Settings::box(const Box& box) {
    requireSide("vertices along each side of a box", box.resolution, kMinSide);
    const bool sized = std::isfinite(box.size.x) && std::isfinite(box.size.y) && std::isfinite(box.size.z) && box.size.x > 0.0F && box.size.y > 0.0F && box.size.z > 0.0F;
    if (!sized) {
        throw std::invalid_argument("The size of a 3D soft box must be finite and above zero along every axis.");
    }

    const auto side = static_cast<std::uint32_t>(box.resolution);
    const auto at = [side](std::uint32_t x, std::uint32_t y, std::uint32_t z) { return x + y * side + z * side * side; };
    const float last = static_cast<float>(side - 1);
    Settings settings;
    settings.bend = Bend::None;
    settings.vertices.reserve(static_cast<std::size_t>(side) * side * side);
    for (std::uint32_t z = 0; z < side; ++z) {
        for (std::uint32_t y = 0; y < side; ++y) {
            for (std::uint32_t x = 0; x < side; ++x) {
                const math::Vec3 share{static_cast<float>(x) / last - 0.5F, static_cast<float>(y) / last - 0.5F, static_cast<float>(z) / last - 0.5F};
                settings.vertices.push_back({share.x * box.size.x, share.y * box.size.y, share.z * box.size.z});
            }
        }
    }

    for (std::uint32_t z = 0; z < side; ++z) {
        for (std::uint32_t y = 0; y < side; ++y) {
            for (std::uint32_t x = 0; x < side; ++x) {
                if (x + 1 < side) {
                    settings.edges.push_back({.first = at(x, y, z), .second = at(x + 1, y, z)});
                }

                if (y + 1 < side) {
                    settings.edges.push_back({.first = at(x, y, z), .second = at(x, y + 1, z)});
                }

                if (z + 1 < side) {
                    settings.edges.push_back({.first = at(x, y, z), .second = at(x, y, z + 1)});
                }
            }
        }
    }

    constexpr std::array<std::array<std::array<std::uint32_t, 3>, 4>, 6> kCell{{
        {{{0, 0, 0}, {0, 1, 1}, {0, 0, 1}, {1, 1, 1}}},
        {{{0, 0, 0}, {0, 1, 0}, {0, 1, 1}, {1, 1, 1}}},
        {{{0, 0, 0}, {0, 0, 1}, {1, 0, 1}, {1, 1, 1}}},
        {{{0, 0, 0}, {1, 0, 1}, {1, 0, 0}, {1, 1, 1}}},
        {{{0, 0, 0}, {1, 1, 0}, {0, 1, 0}, {1, 1, 1}}},
        {{{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {1, 1, 1}}},
    }};
    for (std::uint32_t z = 0; z + 1 < side; ++z) {
        for (std::uint32_t y = 0; y + 1 < side; ++y) {
            for (std::uint32_t x = 0; x + 1 < side; ++x) {
                for (const auto& tetrahedron : kCell) {
                    std::array<std::uint32_t, 4> corners{};
                    for (std::size_t corner = 0; corner < corners.size(); ++corner) {
                        corners[corner] = at(x + tetrahedron[corner][0], y + tetrahedron[corner][1], z + tetrahedron[corner][2]);
                    }

                    settings.tetrahedra.push_back(corners);
                }
            }
        }
    }

    const std::uint32_t top = side - 1;
    for (std::uint32_t row = 0; row + 1 < side; ++row) {
        for (std::uint32_t column = 0; column + 1 < side; ++column) {
            const std::uint32_t a = column;
            const std::uint32_t b = row;
            addQuad(settings, at(a, b, 0), at(a, b + 1, 0), at(a + 1, b + 1, 0), at(a + 1, b, 0));
            addQuad(settings, at(a, b, top), at(a + 1, b, top), at(a + 1, b + 1, top), at(a, b + 1, top));
            addQuad(settings, at(a, 0, b), at(a + 1, 0, b), at(a + 1, 0, b + 1), at(a, 0, b + 1));
            addQuad(settings, at(a, top, b), at(a, top, b + 1), at(a + 1, top, b + 1), at(a + 1, top, b));
            addQuad(settings, at(0, a, b), at(0, a, b + 1), at(0, a + 1, b + 1), at(0, a + 1, b));
            addQuad(settings, at(top, a, b), at(top, a + 1, b), at(top, a + 1, b + 1), at(top, a, b + 1));
        }
    }

    return settings;
}

// The first vertex is the top pole, the last one the bottom pole, and the rings go from the top down, each turning counter-clockwise as seen from above.
SoftBodyShape3D::Settings SoftBodyShape3D::Settings::sphere(const Sphere& sphere) {
    requireSide("rings of a sphere", sphere.rings, 1);
    requireSide("segments of a sphere", sphere.segments, 3);
    if (!std::isfinite(sphere.radius) || sphere.radius <= 0.0F) {
        throw std::invalid_argument("The radius of a 3D soft sphere must be a finite number above zero.");
    }

    const auto rings = static_cast<std::uint32_t>(sphere.rings);
    const auto segments = static_cast<std::uint32_t>(sphere.segments);
    const std::uint32_t bottom = 1 + rings * segments;
    const auto at = [segments](std::uint32_t ring, std::uint32_t segment) { return 1 + ring * segments + segment % segments; };
    Settings settings;
    settings.stretchCompliance = kSphereCompliance;
    settings.shearCompliance = kSphereCompliance;
    settings.bend = Bend::None;
    settings.vertices.reserve(static_cast<std::size_t>(bottom) + 1);
    settings.vertices.push_back({0.0F, sphere.radius, 0.0F});
    for (std::uint32_t ring = 0; ring < rings; ++ring) {
        const float polar = math::Math::kPi * static_cast<float>(ring + 1) / static_cast<float>(rings + 1);
        for (std::uint32_t segment = 0; segment < segments; ++segment) {
            const float around = math::Math::kTau * static_cast<float>(segment) / static_cast<float>(segments);
            settings.vertices.push_back(math::Vec3{math::Math::sin(polar) * math::Math::cos(around), math::Math::cos(polar), math::Math::sin(polar) * math::Math::sin(around)} * sphere.radius);
        }
    }

    settings.vertices.push_back({0.0F, -sphere.radius, 0.0F});
    for (std::uint32_t segment = 0; segment < segments; ++segment) {
        settings.faces.push_back({0, at(0, segment + 1), at(0, segment)});
        for (std::uint32_t ring = 0; ring + 1 < rings; ++ring) {
            addQuad(settings, at(ring, segment), at(ring, segment + 1), at(ring + 1, segment + 1), at(ring + 1, segment));
        }

        settings.faces.push_back({bottom, at(rings - 1, segment), at(rings - 1, segment + 1)});
    }

    return settings;
}

void SoftBodyShape3D::Settings::validate() const {
    if (vertices.empty() || vertices.size() > kMaxVertices) {
        throw std::invalid_argument(std::format("A 3D soft body takes from 1 to {} vertices.", kMaxVertices));
    }

    if (!std::ranges::all_of(vertices, [](math::Vec3 vertex) { return std::isfinite(vertex.x) && std::isfinite(vertex.y) && std::isfinite(vertex.z); })) {
        throw std::invalid_argument("The vertices of a 3D soft body must have finite coordinates.");
    }

    const std::size_t count = vertices.size();
    for (const std::array<std::uint32_t, 3>& face : faces) {
        requireDistinct("faces", face, count);
        requireApart("faces", vertices, face[0], face[1]);
        requireApart("faces", vertices, face[1], face[2]);
        requireApart("faces", vertices, face[2], face[0]);
    }

    for (const Edge& edge : edges) {
        requireDistinct("edges", std::array<std::uint32_t, 2>{edge.first, edge.second}, count);
        requireApart("edges", vertices, edge.first, edge.second);
    }

    for (const std::array<std::uint32_t, 4>& tetrahedron : tetrahedra) {
        requireDistinct("tetrahedra", tetrahedron, count);
        const math::Vec3 origin = vertices[tetrahedron[0]];
        const float sixVolume = math::Vec3::dot(vertices[tetrahedron[1]] - origin, math::Vec3::cross(vertices[tetrahedron[2]] - origin, vertices[tetrahedron[3]] - origin));
        if (sixVolume == 0.0F) {
            throw std::invalid_argument("The tetrahedra of a 3D soft body hold a volume, and one of them lies flat.");
        }
    }

    for (const std::uint32_t vertex : pinned) {
        requireVertex("pinned vertices", vertex, count);
    }

    if (!std::isfinite(mass) || mass <= 0.0F) {
        throw std::invalid_argument("The mass of a 3D soft body must be a finite number above zero.");
    }

    const std::array<float, 4> compliances{stretchCompliance, shearCompliance, bendCompliance, volumeCompliance};
    if (!std::ranges::all_of(compliances, [](float each) { return std::isfinite(each) && each >= 0.0F; })) {
        throw std::invalid_argument("The stretch, shear, bend and volume compliance of a 3D soft body must be finite numbers of zero or more.");
    }

    if (tether != Tether::None && pinned.empty()) {
        throw std::invalid_argument("A tether of a 3D soft body holds its vertices to its pinned vertices, so it needs a pinned vertex.");
    }

    if (!std::isfinite(tetherStretch) || tetherStretch < 1.0F) {
        throw std::invalid_argument("The tether stretch of a 3D soft body is how much longer than at rest a tether lets a vertex go, so it is 1 or more.");
    }

    for (const SkinnedVertex& skinnedVertex : skinned) {
        requireVertex("skinned vertices", skinnedVertex.vertex, count);
        const bool reaches = std::isfinite(skinnedVertex.maxDistance) && skinnedVertex.maxDistance >= 0.0F && std::isfinite(skinnedVertex.backStopRadius) && skinnedVertex.backStopRadius > 0.0F;
        const bool backStop = !skinnedVertex.backStopDistance || (std::isfinite(*skinnedVertex.backStopDistance) && *skinnedVertex.backStopDistance >= 0.0F);
        if (!reaches || !backStop) {
            throw std::invalid_argument("A skinned vertex of a 3D soft body takes a max distance and a back stop distance of zero or more and a back stop radius above zero.");
        }

        if (std::ranges::none_of(skinnedVertex.weights, [](const SkinWeight& weight) { return weight.weight > 0.0F; })) {
            throw std::invalid_argument("A skinned vertex of a 3D soft body follows at least one joint, by a weight above zero.");
        }

        for (const SkinWeight& weight : skinnedVertex.weights) {
            if (!std::isfinite(weight.weight) || weight.weight < 0.0F || (weight.weight > 0.0F && weight.joint >= inverseBinds.size())) {
                throw std::invalid_argument("The weights of a skinned vertex of a 3D soft body are zero or more, and each weight above zero names a joint that has an inverse bind.");
            }
        }
    }
}

} // namespace haylen::physics3d
