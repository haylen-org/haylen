#include "2d/navigation/delaunay/NavMeshFile2D.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <set>
#include <stdexcept>
#include <utility>

#include "2d/navigation/delaunay/TileGrid2D.hpp"
#include "content/format/BinaryReader.hpp"
#include "content/format/BinaryWriter.hpp"
#include "haylen/2d/navigation/SourceGeometry2D.hpp"

namespace haylen::navigation2d::delaunay {

std::string NavMeshFile2D::getSubject(std::string_view file) {
    return "The navigation mesh \"" + std::string(file) + "\"";
}

void NavMeshFile2D::writeFloat(content::BinaryWriter& writer, float value) {
    writer.write(std::bit_cast<std::uint32_t>(value));
}

void NavMeshFile2D::writePoint(content::BinaryWriter& writer, math::Vec2 point) {
    writeFloat(writer, point.x);
    writeFloat(writer, point.y);
}

std::vector<std::uint8_t> NavMeshFile2D::encode(const Contents& contents) {
    content::BinaryWriter writer;
    writer.write(kMagic).write(kVersion);
    writeFloat(writer, contents.settings.tileSize);
    writer.write(static_cast<std::uint32_t>(contents.settings.maxObstacles));
    writer.write(static_cast<std::uint8_t>(contents.settings.bounds.has_value()));
    if (contents.settings.bounds) {
        writePoint(writer, contents.settings.bounds->getPosition());
        writePoint(writer, contents.settings.bounds->getSize());
    }
    writePoint(writer, contents.bounds.getPosition());
    writePoint(writer, contents.bounds.getSize());

    writer.write(static_cast<std::uint32_t>(contents.areas.size()));
    for (const std::string& area : contents.areas) {
        writer.writeString(area);
    }

    writer.write(static_cast<std::uint32_t>(contents.links.size()));
    for (const MeshLink2D& link : contents.links) {
        writer.write(link.id);
        writePoint(writer, link.link.start);
        writePoint(writer, link.link.end);
        writeFloat(writer, link.link.radius);
        writer.write(static_cast<std::uint8_t>(link.link.bidirectional)).write(static_cast<std::uint8_t>(link.link.kind)).write(link.area);
    }

    writer.write(static_cast<std::uint32_t>(contents.tiles.size()));
    for (const Tile& tile : contents.tiles) {
        writer.write(static_cast<std::uint32_t>(tile.sources.size()));
        for (const NavTile2D::Polygon& polygon : tile.sources) {
            writer.write(polygon.area).write(static_cast<std::uint32_t>(polygon.points.size()));
            for (const math::Vec2 point : polygon.points) {
                writePoint(writer, point);
            }
        }

        writer.write(static_cast<std::uint32_t>(tile.mesh.vertices.size()));
        for (const math::Vec2 vertex : tile.mesh.vertices) {
            writePoint(writer, vertex);
        }

        writer.write(static_cast<std::uint32_t>(tile.mesh.triangles.size()));
        for (const NavTile2D::Triangle& triangle : tile.mesh.triangles) {
            for (const std::uint32_t vertex : triangle.vertices) {
                writer.write(vertex);
            }
            for (const std::int32_t neighbor : triangle.neighbors) {
                writer.write(static_cast<std::uint32_t>(neighbor));
            }
            writer.write(triangle.area);
        }
    }

    return writer.take();
}

float NavMeshFile2D::readFinite(content::BinaryReader& reader) {
    const float value = std::bit_cast<float>(reader.read<std::uint32_t>());
    if (!std::isfinite(value) || std::fabs(value) > SourceGeometry2D::kMaxCoordinate) {
        reader.fail();
    }

    return value;
}

math::Vec2 NavMeshFile2D::readPoint(content::BinaryReader& reader) {
    const float x = readFinite(reader);
    const float y = readFinite(reader);
    return {x, y};
}

bool NavMeshFile2D::readFlag(content::BinaryReader& reader) {
    const auto value = reader.read<std::uint8_t>();
    if (value > 1) {
        reader.fail();
    }

    return value == 1;
}

std::size_t NavMeshFile2D::readCount(content::BinaryReader& reader, std::size_t itemSize) {
    const std::size_t count = reader.read<std::uint32_t>();
    if (count > reader.getRemaining() / itemSize) {
        reader.fail();
    }

    return count;
}

math::Rect2D NavMeshFile2D::readRect(content::BinaryReader& reader) {
    const math::Vec2 position = readPoint(reader);
    const math::Vec2 size = readPoint(reader);
    return {position.x, position.y, size.x, size.y};
}

NavMeshSettings2D NavMeshFile2D::readSettings(content::BinaryReader& reader) {
    NavMeshSettings2D settings;
    settings.tileSize = readFinite(reader);
    settings.maxObstacles = reader.read<std::uint32_t>();
    if (readFlag(reader)) {
        settings.bounds = readRect(reader);
    }

    try {
        settings.validate();
    } catch (const std::invalid_argument&) {
        reader.fail();
    }

    return settings;
}

std::vector<std::string> NavMeshFile2D::readAreas(content::BinaryReader& reader) {
    const std::size_t count = readCount(reader, 2);
    if (count == 0 || count > SourceGeometry2D::kMaxAreas) {
        reader.fail();
    }

    std::vector<std::string> areas;
    areas.reserve(count);
    for (std::size_t index = 0; index < count; ++index) {
        const std::string_view name = reader.readString(kMaxAreaName);
        const bool repeated = std::ranges::find(areas, name) != areas.end();
        if (name.empty() || name == SourceGeometry2D::kNone || repeated || (index == 0) != (name == SourceGeometry2D::kGround)) {
            reader.fail();
        }

        areas.emplace_back(name);
    }

    return areas;
}

MeshLink2D NavMeshFile2D::readLink(content::BinaryReader& reader, std::size_t areaCount) {
    MeshLink2D link;
    link.id = reader.read<std::uint32_t>();
    link.link.start = readPoint(reader);
    link.link.end = readPoint(reader);
    link.link.radius = readFinite(reader);
    link.link.bidirectional = readFlag(reader);
    const auto kind = reader.read<std::uint8_t>();
    link.area = reader.read<std::uint8_t>();
    if (link.id == 0 || !(link.link.radius > 0.0F) || kind > static_cast<std::uint8_t>(NavLink2D::Kind::Teleport) || link.area == 0 || link.area > areaCount) {
        reader.fail();
    }

    link.link.kind = static_cast<NavLink2D::Kind>(kind);
    return link;
}

bool NavMeshFile2D::isInsideTile(math::Vec2 point, math::Vec2 min, math::Vec2 max) noexcept {
    // The points of a tile were clipped to it, so every one lies on the tile within the rounding of a float.
    const float slack = std::max(max.x - min.x, max.y - min.y) * 1e-4F;
    return point.x >= min.x - slack && point.x <= max.x + slack && point.y >= min.y - slack && point.y <= max.y + slack;
}

std::vector<NavTile2D::Polygon> NavMeshFile2D::readSources(content::BinaryReader& reader, std::size_t areaCount, math::Vec2 min, math::Vec2 max, std::size_t& points) {
    const std::size_t count = readCount(reader, 29);
    std::vector<NavTile2D::Polygon> polygons;
    polygons.reserve(count);
    for (std::size_t index = 0; index < count; ++index) {
        NavTile2D::Polygon polygon;
        polygon.area = reader.read<std::uint8_t>();
        const std::size_t size = readCount(reader, 8);
        if (polygon.area > areaCount || size < 3 || size > SourceGeometry2D::kMaxPoints - points) {
            reader.fail();
        }

        points += size;
        polygon.points.reserve(size);
        for (std::size_t point = 0; point < size; ++point) {
            const math::Vec2 value = readPoint(reader);
            if (!isInsideTile(value, min, max)) {
                reader.fail();
            }
            polygon.points.push_back(value);
        }

        polygons.push_back(std::move(polygon));
    }

    return polygons;
}

NavTile2D::Triangle NavMeshFile2D::readTriangle(content::BinaryReader& reader, std::size_t areaCount, std::size_t vertexCount, std::size_t triangleCount, std::size_t index) {
    NavTile2D::Triangle triangle;
    for (std::uint32_t& vertex : triangle.vertices) {
        vertex = reader.read<std::uint32_t>();
        if (vertex >= vertexCount) {
            reader.fail();
        }
    }
    for (std::int32_t& neighbor : triangle.neighbors) {
        neighbor = std::bit_cast<std::int32_t>(reader.read<std::uint32_t>());
        const bool wall = neighbor == -1;
        const bool other = neighbor >= 0 && static_cast<std::size_t>(neighbor) < triangleCount && static_cast<std::size_t>(neighbor) != index;
        if (!wall && !other) {
            reader.fail();
        }
    }
    triangle.area = reader.read<std::uint8_t>();

    const std::array<std::uint32_t, 3>& corners = triangle.vertices;
    if (corners[0] == corners[1] || corners[1] == corners[2] || corners[2] == corners[0] || triangle.area == SourceGeometry2D::kNoneArea || triangle.area > areaCount) {
        reader.fail();
    }

    return triangle;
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

NavTile2D::Mesh NavMeshFile2D::readMesh(content::BinaryReader& reader, std::size_t areaCount, math::Vec2 min, math::Vec2 max) {
    NavTile2D::Mesh mesh;
    mesh.min = min;
    mesh.max = max;

    const std::size_t vertexCount = readCount(reader, 8);
    mesh.vertices.reserve(vertexCount);
    for (std::size_t vertex = 0; vertex < vertexCount; ++vertex) {
        const math::Vec2 value = readPoint(reader);
        if (!isInsideTile(value, min, max)) {
            reader.fail();
        }
        mesh.vertices.push_back(value);
    }

    // Every corner and neighbor of a triangle is checked before the mesh takes it, so its queries never read past the tile.
    const std::size_t triangleCount = readCount(reader, 25);
    if (triangleCount > NavTile2D::kMaxTriangles) {
        reader.fail();
    }

    mesh.triangles.reserve(triangleCount);
    for (std::size_t index = 0; index < triangleCount; ++index) {
        mesh.triangles.push_back(readTriangle(reader, areaCount, vertexCount, triangleCount, index));
    }
    if (!areNeighborsShared(mesh.triangles)) {
        reader.fail();
    }

    return mesh;
}

NavMeshFile2D::Tile NavMeshFile2D::readTile(content::BinaryReader& reader, std::size_t areaCount, math::Vec2 min, math::Vec2 max, std::size_t& points) {
    Tile tile;
    tile.sources = readSources(reader, areaCount, min, max, points);
    tile.mesh = readMesh(reader, areaCount, min, max);
    return tile;
}

NavMeshFile2D::Contents NavMeshFile2D::decode(std::span<const std::uint8_t> bytes, std::string_view file) {
    content::BinaryReader reader(bytes, content::Error::Code::UnsupportedFormat, getSubject(file));
    if (reader.read<std::uint32_t>() != kMagic || reader.read<std::uint32_t>() != kVersion) {
        reader.fail();
    }

    Contents contents;
    contents.settings = readSettings(reader);
    contents.bounds = readRect(reader);
    if (!(contents.bounds.width > 0.0F) || !(contents.bounds.height > 0.0F)) {
        reader.fail();
    }

    TileGrid2D grid;
    try {
        grid = TileGrid2D::make(contents.bounds, contents.settings.tileSize);
    } catch (const std::invalid_argument&) {
        reader.fail();
    }

    contents.areas = readAreas(reader);
    const std::size_t linkCount = readCount(reader, 27);
    std::set<std::uint32_t> linkIds;
    for (std::size_t index = 0; index < linkCount; ++index) {
        MeshLink2D link = readLink(reader, contents.areas.size());
        if (!linkIds.insert(link.id).second) {
            reader.fail();
        }
        contents.links.push_back(std::move(link));
    }

    // Every tile of the bounds is in the file once, in the order of the grid.
    const std::size_t tileCount = readCount(reader, 12);
    if (tileCount != grid.getTileCount()) {
        reader.fail();
    }

    std::size_t points = 0;
    contents.tiles.reserve(tileCount);
    for (std::size_t tile = 0; tile < tileCount; ++tile) {
        contents.tiles.push_back(readTile(reader, contents.areas.size(), grid.getTileMin(tile), grid.getTileMax(tile), points));
    }

    reader.requireEnd();
    return contents;
}

} // namespace haylen::navigation2d::delaunay
