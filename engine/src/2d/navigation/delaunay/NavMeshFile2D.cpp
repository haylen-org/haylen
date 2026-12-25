#include "2d/navigation/delaunay/NavMeshFile2D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <limits>
#include <set>
#include <stdexcept>
#include <utility>

#include "2d/navigation/delaunay/TileGrid2D.hpp"
#include "haylen/2d/navigation/SourceGeometry2D.hpp"
#include "haylen/content/Error.hpp"
#include "haylen/core/ByteReader.hpp"
#include "haylen/core/ByteWriter.hpp"

namespace haylen::navigation2d::delaunay {

void NavMeshFile2D::writePoint(core::ByteWriter& writer, math::Vec2 point) {
    writer.writeFloat(point.x);
    writer.writeFloat(point.y);
}

void NavMeshFile2D::writeArea(core::ByteWriter& writer, std::string_view name) {
    if (name.size() > std::numeric_limits<std::uint16_t>::max()) {
        throw std::length_error("The name of an area of a 2D navigation mesh holds at most 65535 bytes.");
    }

    writer.writeInteger(static_cast<std::uint16_t>(name.size()));
    writer.writeBytes(std::as_bytes(std::span(name)));
}

std::vector<std::uint8_t> NavMeshFile2D::encode(const Contents& contents) {
    core::ByteWriter writer;
    writer.writeInteger(kMagic);
    writer.writeInteger(kVersion);
    writer.writeFloat(contents.settings.tileSize);
    writer.writeInteger(static_cast<std::uint32_t>(contents.settings.maxObstacles));
    writer.writeInteger(static_cast<std::uint8_t>(contents.settings.bounds.has_value()));
    if (contents.settings.bounds) {
        writePoint(writer, contents.settings.bounds->getPosition());
        writePoint(writer, contents.settings.bounds->getSize());
    }
    writePoint(writer, contents.bounds.getPosition());
    writePoint(writer, contents.bounds.getSize());

    writer.writeInteger(static_cast<std::uint32_t>(contents.areas.size()));
    for (const std::string& area : contents.areas) {
        writeArea(writer, area);
    }

    writer.writeInteger(static_cast<std::uint32_t>(contents.links.size()));
    for (const MeshLink2D& link : contents.links) {
        writer.writeInteger(link.id);
        writePoint(writer, link.link.start);
        writePoint(writer, link.link.end);
        writer.writeFloat(link.link.radius);
        writer.writeInteger(static_cast<std::uint8_t>(link.link.bidirectional));
        writer.writeInteger(static_cast<std::uint8_t>(link.link.kind));
        writer.writeInteger(link.area);
    }

    writer.writeInteger(static_cast<std::uint32_t>(contents.tiles.size()));
    for (const Tile& tile : contents.tiles) {
        writer.writeInteger(static_cast<std::uint32_t>(tile.sources.size()));
        for (const NavTile2D::Polygon& polygon : tile.sources) {
            writer.writeInteger(polygon.area);
            writer.writeInteger(static_cast<std::uint32_t>(polygon.points.size()));
            for (const math::Vec2 point : polygon.points) {
                writePoint(writer, point);
            }
        }

        writer.writeInteger(static_cast<std::uint32_t>(tile.mesh.vertices.size()));
        for (const math::Vec2 vertex : tile.mesh.vertices) {
            writePoint(writer, vertex);
        }

        writer.writeInteger(static_cast<std::uint32_t>(tile.mesh.triangles.size()));
        for (const NavTile2D::Triangle& triangle : tile.mesh.triangles) {
            for (const std::uint32_t vertex : triangle.vertices) {
                writer.writeInteger(vertex);
            }
            for (const std::int32_t neighbor : triangle.neighbors) {
                writer.writeInteger(static_cast<std::uint32_t>(neighbor));
            }
            writer.writeInteger(triangle.area);
        }
    }

    const std::span<const std::byte> written = writer.getBytes();
    std::vector<std::uint8_t> bytes(written.size());
    std::ranges::transform(written, bytes.begin(), [](std::byte value) { return std::to_integer<std::uint8_t>(value); });
    return bytes;
}

float NavMeshFile2D::readFinite(core::ByteReader& reader) {
    const float value = reader.readFloat();
    if (!std::isfinite(value) || std::fabs(value) > SourceGeometry2D::kMaxCoordinate) {
        refuse();
    }

    return value;
}

math::Vec2 NavMeshFile2D::readPoint(core::ByteReader& reader) {
    const float x = readFinite(reader);
    const float y = readFinite(reader);
    return {x, y};
}

bool NavMeshFile2D::readFlag(core::ByteReader& reader) {
    const auto value = reader.readInteger<std::uint8_t>();
    if (value > 1) {
        refuse();
    }

    return value == 1;
}

std::size_t NavMeshFile2D::readCount(core::ByteReader& reader, std::size_t itemSize) {
    const std::size_t count = reader.readInteger<std::uint32_t>();
    if (count > reader.getRemaining() / itemSize) {
        refuse();
    }

    return count;
}

math::Rect2D NavMeshFile2D::readRect(core::ByteReader& reader) {
    const math::Vec2 position = readPoint(reader);
    const math::Vec2 size = readPoint(reader);
    return {position.x, position.y, size.x, size.y};
}

NavMeshSettings2D NavMeshFile2D::readSettings(core::ByteReader& reader) {
    NavMeshSettings2D settings;
    settings.tileSize = readFinite(reader);
    settings.maxObstacles = reader.readInteger<std::uint32_t>();
    if (readFlag(reader)) {
        settings.bounds = readRect(reader);
    }

    settings.validate();
    return settings;
}

std::string NavMeshFile2D::readArea(core::ByteReader& reader) {
    const std::size_t length = reader.readInteger<std::uint16_t>();
    if (length > kMaxAreaName) {
        refuse();
    }

    const std::span<const std::byte> text = reader.readBytes(length);
    return {reinterpret_cast<const char*>(text.data()), text.size()};
}

std::vector<std::string> NavMeshFile2D::readAreas(core::ByteReader& reader) {
    const std::size_t count = readCount(reader, 2);
    if (count == 0 || count > SourceGeometry2D::kMaxAreas) {
        refuse();
    }

    std::vector<std::string> areas;
    areas.reserve(count);
    for (std::size_t index = 0; index < count; ++index) {
        std::string name = readArea(reader);
        const bool repeated = std::ranges::find(areas, name) != areas.end();
        if (name.empty() || name == SourceGeometry2D::kNone || repeated || (index == 0) != (name == SourceGeometry2D::kGround)) {
            refuse();
        }

        areas.push_back(std::move(name));
    }

    return areas;
}

MeshLink2D NavMeshFile2D::readLink(core::ByteReader& reader, std::size_t areaCount) {
    MeshLink2D link;
    link.id = reader.readInteger<std::uint32_t>();
    link.link.start = readPoint(reader);
    link.link.end = readPoint(reader);
    link.link.radius = readFinite(reader);
    link.link.bidirectional = readFlag(reader);
    const auto kind = reader.readInteger<std::uint8_t>();
    link.area = reader.readInteger<std::uint8_t>();
    if (link.id == 0 || !(link.link.radius > 0.0F) || kind > static_cast<std::uint8_t>(NavLink2D::Kind::Teleport) || link.area == 0 || link.area > areaCount) {
        refuse();
    }

    link.link.kind = static_cast<NavLink2D::Kind>(kind);
    return link;
}

bool NavMeshFile2D::isInsideTile(math::Vec2 point, math::Vec2 min, math::Vec2 max) noexcept {
    // The points of a tile were clipped to it, so every one lies on the tile within the rounding of a float, which grows with the distance to the origin.
    const float farthest = std::max({std::fabs(min.x), std::fabs(min.y), std::fabs(max.x), std::fabs(max.y)});
    const float slack = std::max(max.x - min.x, max.y - min.y) * 1e-4F + farthest * std::numeric_limits<float>::epsilon();
    return point.x >= min.x - slack && point.x <= max.x + slack && point.y >= min.y - slack && point.y <= max.y + slack;
}

std::vector<NavTile2D::Polygon> NavMeshFile2D::readSources(core::ByteReader& reader, std::size_t areaCount, math::Vec2 min, math::Vec2 max, std::size_t& points) {
    const std::size_t count = readCount(reader, 29);
    std::vector<NavTile2D::Polygon> polygons;
    polygons.reserve(count);
    for (std::size_t index = 0; index < count; ++index) {
        NavTile2D::Polygon polygon;
        polygon.area = reader.readInteger<std::uint8_t>();
        const std::size_t size = readCount(reader, 8);
        if (polygon.area > areaCount || size < 3 || size > SourceGeometry2D::kMaxPoints - points) {
            refuse();
        }

        points += size;
        polygon.points.reserve(size);
        for (std::size_t point = 0; point < size; ++point) {
            const math::Vec2 value = readPoint(reader);
            if (!isInsideTile(value, min, max)) {
                refuse();
            }
            polygon.points.push_back(value);
        }

        polygons.push_back(std::move(polygon));
    }

    return polygons;
}

NavTile2D::Triangle NavMeshFile2D::readTriangle(core::ByteReader& reader, std::size_t areaCount, std::size_t vertexCount, std::size_t triangleCount, std::size_t index) {
    NavTile2D::Triangle triangle;
    for (std::uint32_t& vertex : triangle.vertices) {
        vertex = reader.readInteger<std::uint32_t>();
        if (vertex >= vertexCount) {
            refuse();
        }
    }
    for (std::int32_t& neighbor : triangle.neighbors) {
        neighbor = reader.readInteger<std::int32_t>();
        const bool wall = neighbor == -1;
        const bool other = neighbor >= 0 && static_cast<std::size_t>(neighbor) < triangleCount && static_cast<std::size_t>(neighbor) != index;
        if (!wall && !other) {
            refuse();
        }
    }
    triangle.area = reader.readInteger<std::uint8_t>();

    const std::array<std::uint32_t, 3>& corners = triangle.vertices;
    if (corners[0] == corners[1] || corners[1] == corners[2] || corners[2] == corners[0] || triangle.area == SourceGeometry2D::kNoneArea || triangle.area > areaCount) {
        refuse();
    }

    return triangle;
}

// The triangulation runs in doubles, so a sliver may turn over by as much as its corners moved as they became floats, and every other triangle keeps its way around.
bool NavMeshFile2D::runsCounterclockwise(const NavTile2D::Mesh& mesh, const NavTile2D::Triangle& triangle) noexcept {
    const math::Vec2 a = mesh.vertices[triangle.vertices[0]];
    const math::Vec2 b = mesh.vertices[triangle.vertices[1]];
    const math::Vec2 c = mesh.vertices[triangle.vertices[2]];
    const double firstX = static_cast<double>(b.x) - a.x;
    const double firstY = static_cast<double>(b.y) - a.y;
    const double secondX = static_cast<double>(c.x) - a.x;
    const double secondY = static_cast<double>(c.y) - a.y;

    const double largest = std::max({std::fabs(a.x), std::fabs(a.y), std::fabs(b.x), std::fabs(b.y), std::fabs(c.x), std::fabs(c.y)});
    const double moved = largest * std::numeric_limits<float>::epsilon();
    const double rounding = moved * (std::fabs(firstX) + std::fabs(firstY) + std::fabs(secondX) + std::fabs(secondY) + moved * 2.0);
    return firstX * secondY - firstY * secondX >= -rounding;
}

bool NavMeshFile2D::areNeighborsShared(const std::vector<NavTile2D::Triangle>& triangles) noexcept {
    for (std::size_t index = 0; index < triangles.size(); ++index) {
        const NavTile2D::Triangle& triangle = triangles[index];
        for (std::size_t side = 0; side < 3; ++side) {
            if (triangle.neighbors[side] < 0) {
                continue;
            }

            const NavTile2D::Triangle& other = triangles[static_cast<std::size_t>(triangle.neighbors[side])];
            const std::uint32_t from = triangle.vertices[side];
            const std::uint32_t to = triangle.vertices[(side + 1) % 3];
            bool shared = false;
            for (std::size_t back = 0; back < 3; ++back) {
                shared = shared || (other.neighbors[back] == static_cast<std::int32_t>(index) && other.vertices[back] == to && other.vertices[(back + 1) % 3] == from);
            }
            if (!shared) {
                return false;
            }
        }
    }

    return true;
}

NavTile2D::Mesh NavMeshFile2D::readMesh(core::ByteReader& reader, std::size_t areaCount, math::Vec2 min, math::Vec2 max) {
    NavTile2D::Mesh mesh;
    mesh.min = min;
    mesh.max = max;

    const std::size_t vertexCount = readCount(reader, 8);
    mesh.vertices.reserve(vertexCount);
    for (std::size_t vertex = 0; vertex < vertexCount; ++vertex) {
        const math::Vec2 value = readPoint(reader);
        if (!isInsideTile(value, min, max)) {
            refuse();
        }
        mesh.vertices.push_back(value);
    }

    // Every corner and neighbor of a triangle is checked before the mesh takes it, so its queries never read past the tile, and a triangle that is turned over would lie on the wrong side of its walls.
    const std::size_t triangleCount = readCount(reader, 25);
    if (triangleCount > NavTile2D::kMaxTriangles) {
        refuse();
    }

    mesh.triangles.reserve(triangleCount);
    for (std::size_t index = 0; index < triangleCount; ++index) {
        mesh.triangles.push_back(readTriangle(reader, areaCount, vertexCount, triangleCount, index));
        if (!runsCounterclockwise(mesh, mesh.triangles.back())) {
            refuse();
        }
    }
    if (!areNeighborsShared(mesh.triangles)) {
        refuse();
    }

    return mesh;
}

NavMeshFile2D::Tile NavMeshFile2D::readTile(core::ByteReader& reader, std::size_t areaCount, math::Vec2 min, math::Vec2 max, std::size_t& points) {
    Tile tile;
    tile.sources = readSources(reader, areaCount, min, max, points);
    tile.mesh = readMesh(reader, areaCount, min, max);
    return tile;
}

NavMeshFile2D::Contents NavMeshFile2D::decode(std::span<const std::uint8_t> bytes, std::string_view file) {
    core::ByteReader reader(std::as_bytes(bytes));
    try {
        return read(reader);
    } catch (const std::invalid_argument&) {
        throw content::Error(content::Error::Code::UnsupportedFormat, std::format("The navigation mesh \"{}\" is damaged or was not made by this version of Haylen.", file));
    }
}

void NavMeshFile2D::refuse() {
    throw std::invalid_argument("The bytes break a rule of the format of 2D navigation meshes.");
}

NavMeshFile2D::Contents NavMeshFile2D::read(core::ByteReader& reader) {
    if (reader.readInteger<std::uint32_t>() != kMagic || reader.readInteger<std::uint32_t>() != kVersion) {
        refuse();
    }

    Contents contents;
    contents.settings = readSettings(reader);
    contents.bounds = readRect(reader);
    if (!(contents.bounds.width > 0.0F) || !(contents.bounds.height > 0.0F)) {
        refuse();
    }

    const TileGrid2D grid = TileGrid2D::make(contents.bounds, contents.settings.tileSize);
    contents.areas = readAreas(reader);
    const std::size_t linkCount = readCount(reader, 27);
    std::set<std::uint32_t> linkIds;
    for (std::size_t index = 0; index < linkCount; ++index) {
        MeshLink2D link = readLink(reader, contents.areas.size());
        if (!linkIds.insert(link.id).second) {
            refuse();
        }
        contents.links.push_back(std::move(link));
    }

    // Every tile of the bounds is in the file once, in the order of the grid.
    const std::size_t tileCount = readCount(reader, 12);
    if (tileCount != grid.getTileCount()) {
        refuse();
    }

    std::size_t points = 0;
    contents.tiles.reserve(tileCount);
    for (std::size_t tile = 0; tile < tileCount; ++tile) {
        contents.tiles.push_back(readTile(reader, contents.areas.size(), grid.getTileMin(tile), grid.getTileMax(tile), points));
    }

    if (reader.getRemaining() != 0) {
        refuse();
    }

    return contents;
}

} // namespace haylen::navigation2d::delaunay
