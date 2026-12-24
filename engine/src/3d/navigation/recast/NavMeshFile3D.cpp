#include "3d/navigation/recast/NavMeshFile3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <limits>
#include <set>
#include <stdexcept>
#include <tuple>
#include <utility>

#include "3d/navigation/recast/LayerCodec3D.hpp"
#include "3d/navigation/recast/PolygonValidator3D.hpp"
#include "haylen/3d/navigation/SourceGeometry3D.hpp"
#include "haylen/content/Error.hpp"
#include "haylen/core/ByteReader.hpp"
#include "haylen/core/ByteWriter.hpp"

namespace haylen::navigation3d::recast {

void NavMeshFile3D::writeVector(core::ByteWriter& writer, const std::array<float, 3>& value) {
    for (const float component : value) {
        writer.writeFloat(component);
    }
}

void NavMeshFile3D::writeArea(core::ByteWriter& writer, std::string_view name) {
    if (name.size() > std::numeric_limits<std::uint16_t>::max()) {
        throw std::length_error("The name of an area of a 3D navigation mesh holds at most 65535 bytes.");
    }

    writer.writeInteger(static_cast<std::uint16_t>(name.size()));
    writer.writeBytes(std::as_bytes(std::span(name)));
}

void NavMeshFile3D::writeSettings(core::ByteWriter& writer, const NavMeshSettings3D& settings) {
    for (const float value : {settings.cellSize, settings.cellHeight, settings.agentHeight, settings.agentRadius, settings.agentMaxClimb, settings.agentMaxSlope, settings.regionMinArea, settings.regionMergeArea, settings.edgeMaxLength, settings.edgeMaxError, settings.detailSampleDistance, settings.detailSampleMaxError, settings.tileSize}) {
        writer.writeFloat(value);
    }

    writer.writeInteger(static_cast<std::uint8_t>(settings.polygonMaxVertices));
    writer.writeInteger(static_cast<std::uint8_t>(settings.partition));
    writer.writeInteger(static_cast<std::uint8_t>(settings.filterLowObstacles));
    writer.writeInteger(static_cast<std::uint8_t>(settings.filterLedges));
    writer.writeInteger(static_cast<std::uint8_t>(settings.filterLowCeilings));
    writer.writeInteger(static_cast<std::uint8_t>(settings.obstacles));
    writer.writeInteger(static_cast<std::uint32_t>(settings.maxObstacles));
    writer.writeInteger(static_cast<std::uint8_t>(settings.bounds.has_value()));
    if (settings.bounds) {
        writeVector(writer, {settings.bounds->min.x, settings.bounds->min.y, settings.bounds->min.z});
        writeVector(writer, {settings.bounds->max.x, settings.bounds->max.y, settings.bounds->max.z});
    }
}

void NavMeshFile3D::writeMesh(core::ByteWriter& writer, const TileMesh3D& mesh) {
    writer.writeInteger(std::int32_t{mesh.x});
    writer.writeInteger(std::int32_t{mesh.z});
    writeVector(writer, mesh.min);
    writeVector(writer, mesh.max);
    writer.writeInteger(static_cast<std::uint32_t>(mesh.getVertexCount()));
    writer.writeInteger(static_cast<std::uint32_t>(mesh.getPolygonCount()));
    writer.writeInteger(static_cast<std::uint32_t>(mesh.detailVertices.size() / 3));
    writer.writeInteger(static_cast<std::uint32_t>(mesh.detailTriangles.size() / 4));
    for (const std::uint16_t value : mesh.vertices) {
        writer.writeInteger(value);
    }
    for (const std::uint16_t value : mesh.polygons) {
        writer.writeInteger(value);
    }
    writer.writeBytes(std::as_bytes(std::span(mesh.areas)));
    for (const std::uint32_t value : mesh.detailMeshes) {
        writer.writeInteger(value);
    }
    for (const float value : mesh.detailVertices) {
        writer.writeFloat(value);
    }
    writer.writeBytes(std::as_bytes(std::span(mesh.detailTriangles)));
}

void NavMeshFile3D::writeLayer(core::ByteWriter& writer, const TileLayer3D& layer) {
    writer.writeInteger(std::int32_t{layer.x});
    writer.writeInteger(std::int32_t{layer.z});
    writer.writeInteger(static_cast<std::uint8_t>(layer.layer));
    writeVector(writer, layer.min);
    writeVector(writer, layer.max);
    writer.writeInteger(layer.minHeight);
    writer.writeInteger(layer.maxHeight);
    writer.writeInteger(layer.width);
    writer.writeInteger(layer.height);
    writer.writeInteger(layer.minX);
    writer.writeInteger(layer.maxX);
    writer.writeInteger(layer.minZ);
    writer.writeInteger(layer.maxZ);
    writer.writeInteger(static_cast<std::uint32_t>(layer.compressed.size()));
    writer.writeBytes(std::as_bytes(std::span(layer.compressed)));
}

std::vector<std::uint8_t> NavMeshFile3D::encode(const Contents& contents) {
    core::ByteWriter writer;
    writer.writeInteger(kMagic);
    writer.writeInteger(kVersion);
    writeSettings(writer, contents.settings);
    writeVector(writer, {contents.bounds.min.x, contents.bounds.min.y, contents.bounds.min.z});
    writeVector(writer, {contents.bounds.max.x, contents.bounds.max.y, contents.bounds.max.z});

    writer.writeInteger(static_cast<std::uint32_t>(contents.areas.size()));
    for (const std::string& area : contents.areas) {
        writeArea(writer, area);
    }

    writer.writeInteger(static_cast<std::uint32_t>(contents.links.size()));
    for (const MeshLink3D& link : contents.links) {
        writer.writeInteger(link.id);
        writeVector(writer, {link.link.start.x, link.link.start.y, link.link.start.z});
        writeVector(writer, {link.link.end.x, link.link.end.y, link.link.end.z});
        writer.writeFloat(link.link.radius);
        writer.writeInteger(static_cast<std::uint8_t>(link.link.bidirectional));
        writer.writeInteger(static_cast<std::uint8_t>(link.link.kind));
        writer.writeInteger(link.area);
    }

    writer.writeInteger(static_cast<std::uint32_t>(contents.meshes.size()));
    for (const TileMesh3D& mesh : contents.meshes) {
        writeMesh(writer, mesh);
    }

    writer.writeInteger(static_cast<std::uint32_t>(contents.layers.size()));
    for (const TileLayer3D& layer : contents.layers) {
        writeLayer(writer, layer);
    }

    const std::span<const std::byte> written = writer.getBytes();
    std::vector<std::uint8_t> bytes(written.size());
    std::ranges::transform(written, bytes.begin(), [](std::byte value) { return std::to_integer<std::uint8_t>(value); });
    return bytes;
}

float NavMeshFile3D::readFinite(core::ByteReader& reader) {
    const float value = reader.readFloat();
    if (!std::isfinite(value)) {
        refuse();
    }

    return value;
}

float NavMeshFile3D::readCoordinate(core::ByteReader& reader) {
    const float value = readFinite(reader);
    if (std::fabs(value) > SourceGeometry3D::kMaxCoordinate) {
        refuse();
    }

    return value;
}

std::array<float, 3> NavMeshFile3D::readVector(core::ByteReader& reader) {
    return {readCoordinate(reader), readCoordinate(reader), readCoordinate(reader)};
}

bool NavMeshFile3D::readFlag(core::ByteReader& reader) {
    const auto value = reader.readInteger<std::uint8_t>();
    if (value > 1) {
        refuse();
    }

    return value == 1;
}

std::size_t NavMeshFile3D::readCount(core::ByteReader& reader, std::size_t itemSize) {
    const std::size_t count = reader.readInteger<std::uint32_t>();
    if (count > reader.getRemaining() / itemSize) {
        refuse();
    }

    return count;
}

NavMeshSettings3D NavMeshFile3D::readSettings(core::ByteReader& reader) {
    NavMeshSettings3D settings;
    for (float* value : {&settings.cellSize, &settings.cellHeight, &settings.agentHeight, &settings.agentRadius, &settings.agentMaxClimb, &settings.agentMaxSlope, &settings.regionMinArea, &settings.regionMergeArea, &settings.edgeMaxLength, &settings.edgeMaxError, &settings.detailSampleDistance, &settings.detailSampleMaxError, &settings.tileSize}) {
        *value = readFinite(reader);
    }

    settings.polygonMaxVertices = reader.readInteger<std::uint8_t>();
    const auto partition = reader.readInteger<std::uint8_t>();
    if (partition > static_cast<std::uint8_t>(NavMeshSettings3D::Partition::Layers)) {
        refuse();
    }

    settings.partition = static_cast<NavMeshSettings3D::Partition>(partition);
    settings.filterLowObstacles = readFlag(reader);
    settings.filterLedges = readFlag(reader);
    settings.filterLowCeilings = readFlag(reader);
    settings.obstacles = readFlag(reader);
    settings.maxObstacles = reader.readInteger<std::uint32_t>();
    if (readFlag(reader)) {
        const std::array<float, 3> min = readVector(reader);
        const std::array<float, 3> max = readVector(reader);
        settings.bounds = math::Box3D{{min[0], min[1], min[2]}, {max[0], max[1], max[2]}};
    }

    settings.validate();
    return settings;
}

std::vector<std::uint8_t> NavMeshFile3D::readBytes(core::ByteReader& reader, std::size_t count) {
    const std::span<const std::byte> field = reader.readBytes(count);
    std::vector<std::uint8_t> bytes(field.size());
    std::ranges::transform(field, bytes.begin(), [](std::byte value) { return std::to_integer<std::uint8_t>(value); });
    return bytes;
}

std::string NavMeshFile3D::readArea(core::ByteReader& reader) {
    const std::size_t length = reader.readInteger<std::uint16_t>();
    if (length > kMaxAreaName) {
        refuse();
    }

    const std::span<const std::byte> text = reader.readBytes(length);
    return {reinterpret_cast<const char*>(text.data()), text.size()};
}

std::vector<std::string> NavMeshFile3D::readAreas(core::ByteReader& reader) {
    const std::size_t count = readCount(reader, 2);
    if (count == 0 || count > SourceGeometry3D::kMaxAreas) {
        refuse();
    }

    std::vector<std::string> areas;
    areas.reserve(count);
    for (std::size_t index = 0; index < count; ++index) {
        std::string name = readArea(reader);
        const bool repeated = std::ranges::find(areas, name) != areas.end();
        if (name.empty() || name == SourceGeometry3D::kNone || repeated || (index == 0) != (name == SourceGeometry3D::kGround)) {
            refuse();
        }

        areas.push_back(std::move(name));
    }

    return areas;
}

MeshLink3D NavMeshFile3D::readLink(core::ByteReader& reader, std::size_t areaCount) {
    MeshLink3D link;
    link.id = reader.readInteger<std::uint32_t>();
    const std::array<float, 3> start = readVector(reader);
    const std::array<float, 3> end = readVector(reader);
    link.link.start = {start[0], start[1], start[2]};
    link.link.end = {end[0], end[1], end[2]};
    link.link.radius = readCoordinate(reader);
    link.link.bidirectional = readFlag(reader);
    const auto kind = reader.readInteger<std::uint8_t>();
    link.area = reader.readInteger<std::uint8_t>();
    if (link.id == 0 || !(link.link.radius > 0.0F) || kind > static_cast<std::uint8_t>(NavLink3D::Kind::Teleport) || link.area > areaCount) {
        refuse();
    }

    link.link.kind = static_cast<NavLink3D::Kind>(kind);
    return link;
}

void NavMeshFile3D::checkTile(const TileGrid3D& grid, float cellSize, int x, int z, const std::array<float, 3>& min, const std::array<float, 3>& max) {
    if (x < 0 || z < 0 || x >= grid.columns || z >= grid.rows || min[0] > max[0] || min[1] > max[1] || min[2] > max[2]) {
        refuse();
    }

    // A tile covers its own column of the grid on the ground, within half a voxel, so tiles never overlap.
    const math::Box3D column = grid.getColumnBounds(x, z);
    const float tolerance = cellSize * 0.5F;
    const bool placed = std::fabs(min[0] - column.min.x) <= tolerance && std::fabs(min[2] - column.min.z) <= tolerance && std::fabs(max[0] - column.max.x) <= tolerance && std::fabs(max[2] - column.max.z) <= tolerance;
    if (!placed) {
        refuse();
    }
}

void NavMeshFile3D::checkPolygons(const TileMesh3D& mesh, std::size_t areaCount, int tileCells) {
    const PolygonValidator3D::Polygons polygons{.vertices = mesh.vertices, .polygons = mesh.polygons, .areas = mesh.areas, .maxVertices = mesh.maxVertices, .areaCount = areaCount, .width = tileCells, .depth = tileCells};
    if (!PolygonValidator3D::isValid(polygons)) {
        refuse();
    }
}

void NavMeshFile3D::checkDetail(const TileMesh3D& mesh) {
    const auto stride = static_cast<std::size_t>(mesh.maxVertices);
    const std::size_t detailVertexCount = mesh.detailVertices.size() / 3;
    const std::size_t detailTriangleCount = mesh.detailTriangles.size() / 4;
    std::size_t extraVertices = 0;
    for (std::size_t polygon = 0; polygon < mesh.getPolygonCount(); ++polygon) {
        const std::uint16_t* corners = &mesh.polygons[polygon * stride * 2];
        const auto used = static_cast<std::size_t>(std::find(corners, corners + stride, std::uint16_t{0xFFFF}) - corners);
        const std::uint64_t firstVertex = mesh.detailMeshes[polygon * 4];
        const std::uint64_t vertices = mesh.detailMeshes[polygon * 4 + 1];
        const std::uint64_t firstTriangle = mesh.detailMeshes[polygon * 4 + 2];
        const std::uint64_t triangles = mesh.detailMeshes[polygon * 4 + 3];
        if (vertices < used || vertices - used > 255 || firstVertex + vertices > detailVertexCount || triangles == 0 || triangles > 255 || firstTriangle + triangles > detailTriangleCount) {
            refuse();
        }

        // The closest point of a polygon is searched along the edges that its detail triangles mark as its outline, so every polygon marks some.
        extraVertices += static_cast<std::size_t>(vertices) - used;
        bool outlined = false;
        for (std::uint64_t triangle = firstTriangle; triangle < firstTriangle + triangles; ++triangle) {
            const std::uint8_t* corner = &mesh.detailTriangles[static_cast<std::size_t>(triangle) * 4];
            if (corner[0] >= vertices || corner[1] >= vertices || corner[2] >= vertices) {
                refuse();
            }
            outlined = outlined || (corner[3] & kOutlineEdges) != 0;
        }
        if (!outlined) {
            refuse();
        }
    }

    // Detour numbers the detail vertices beyond the corners of the polygons with 16 bits.
    if (extraVertices > 0xFFFF) {
        refuse();
    }
}

TileMesh3D NavMeshFile3D::readMesh(core::ByteReader& reader, const Contents& contents, const TileGrid3D& grid) {
    TileMesh3D mesh;
    mesh.x = reader.readInteger<std::int32_t>();
    mesh.z = reader.readInteger<std::int32_t>();
    mesh.min = readVector(reader);
    mesh.max = readVector(reader);
    mesh.maxVertices = static_cast<int>(contents.settings.polygonMaxVertices);
    checkTile(grid, contents.settings.cellSize, mesh.x, mesh.z, mesh.min, mesh.max);

    // The counts are checked against the bytes that remain in 64 bits, so no product wraps on a 32-bit target.
    const std::uint64_t vertexCount = reader.readInteger<std::uint32_t>();
    const std::uint64_t polygonCount = reader.readInteger<std::uint32_t>();
    const std::uint64_t detailVertexCount = reader.readInteger<std::uint32_t>();
    const std::uint64_t detailTriangleCount = reader.readInteger<std::uint32_t>();
    const auto stride = static_cast<std::size_t>(mesh.maxVertices) * 2;
    const std::uint64_t size = vertexCount * 6 + polygonCount * (stride * 2 + 1 + 16) + detailVertexCount * 12 + detailTriangleCount * 4;
    if (vertexCount == 0 || vertexCount >= 0xFFFF || polygonCount == 0 || polygonCount >= 0xFFFF || size > reader.getRemaining()) {
        refuse();
    }

    mesh.vertices.resize(static_cast<std::size_t>(vertexCount) * 3);
    for (std::uint16_t& value : mesh.vertices) {
        value = reader.readInteger<std::uint16_t>();
    }
    mesh.polygons.resize(static_cast<std::size_t>(polygonCount) * stride);
    for (std::uint16_t& value : mesh.polygons) {
        value = reader.readInteger<std::uint16_t>();
    }
    mesh.areas = readBytes(reader, static_cast<std::size_t>(polygonCount));
    mesh.detailMeshes.resize(static_cast<std::size_t>(polygonCount) * 4);
    for (std::uint32_t& value : mesh.detailMeshes) {
        value = reader.readInteger<std::uint32_t>();
    }
    mesh.detailVertices.resize(static_cast<std::size_t>(detailVertexCount) * 3);
    for (float& value : mesh.detailVertices) {
        value = readCoordinate(reader);
    }
    mesh.detailTriangles = readBytes(reader, static_cast<std::size_t>(detailTriangleCount) * 4);

    checkPolygons(mesh, contents.areas.size(), grid.tileCells);
    checkDetail(mesh);
    return mesh;
}

void NavMeshFile3D::checkVoxels(const TileLayer3D& layer, std::size_t areaCount) {
    std::vector<std::uint8_t> voxels;
    const std::size_t cells = layer.getCellCount();
    if (!LayerCodec3D::decompress(layer.compressed, cells * 3, voxels)) {
        refuse();
    }

    // Each of the four low bits of a connection leads to the voxel at its side, in the order of Recast: toward smaller x, larger z, larger x and smaller z.
    const int width = layer.width;
    const int height = layer.height;
    for (int z = 0; z < height; ++z) {
        for (int x = 0; x < width; ++x) {
            const auto cell = static_cast<std::size_t>(z) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x);
            const std::uint8_t area = voxels[cells + cell];
            const std::uint8_t connections = voxels[cells * 2 + cell];
            const bool outside = ((connections & 1U) != 0 && x == 0) || ((connections & 2U) != 0 && z + 1 == height) || ((connections & 4U) != 0 && x + 1 == width) || ((connections & 8U) != 0 && z == 0);
            if (area > areaCount || outside) {
                refuse();
            }
        }
    }
}

TileLayer3D NavMeshFile3D::readLayer(core::ByteReader& reader, const Contents& contents, const TileGrid3D& grid) {
    TileLayer3D layer;
    layer.x = reader.readInteger<std::int32_t>();
    layer.z = reader.readInteger<std::int32_t>();
    layer.layer = reader.readInteger<std::uint8_t>();
    layer.min = readVector(reader);
    layer.max = readVector(reader);
    checkTile(grid, contents.settings.cellSize, layer.x, layer.z, layer.min, layer.max);

    layer.minHeight = reader.readInteger<std::uint16_t>();
    layer.maxHeight = reader.readInteger<std::uint16_t>();
    layer.width = reader.readInteger<std::uint8_t>();
    layer.height = reader.readInteger<std::uint8_t>();
    layer.minX = reader.readInteger<std::uint8_t>();
    layer.maxX = reader.readInteger<std::uint8_t>();
    layer.minZ = reader.readInteger<std::uint8_t>();
    layer.maxZ = reader.readInteger<std::uint8_t>();
    if (layer.width == 0 || layer.height == 0 || layer.minX > layer.maxX || layer.maxX >= layer.width || layer.minZ > layer.maxZ || layer.maxZ >= layer.height || layer.minHeight > layer.maxHeight) {
        refuse();
    }

    layer.compressed = readBytes(reader, readCount(reader, 1));
    checkVoxels(layer, contents.areas.size());
    return layer;
}

std::string NavMeshFile3D::describeDamage(std::string_view file) {
    return std::format("The navigation mesh \"{}\" is damaged or was not made by this version of Haylen.", file);
}

void NavMeshFile3D::refuse() {
    throw std::invalid_argument("The bytes break a rule of the format of 3D navigation meshes.");
}

NavMeshFile3D::Contents NavMeshFile3D::decode(std::span<const std::uint8_t> bytes, std::string_view file) {
    core::ByteReader reader(std::as_bytes(bytes));
    try {
        return read(reader);
    } catch (const std::invalid_argument&) {
        throw content::Error(content::Error::Code::UnsupportedFormat, describeDamage(file));
    }
}

NavMeshFile3D::Contents NavMeshFile3D::read(core::ByteReader& reader) {
    if (reader.readInteger<std::uint32_t>() != kMagic || reader.readInteger<std::uint32_t>() != kVersion) {
        refuse();
    }

    Contents contents;
    contents.settings = readSettings(reader);
    const std::array<float, 3> min = readVector(reader);
    const std::array<float, 3> max = readVector(reader);
    contents.bounds = {{min[0], min[1], min[2]}, {max[0], max[1], max[2]}};
    if (contents.bounds.isEmpty()) {
        refuse();
    }

    const TileGrid3D grid = TileGrid3D::make(contents.settings, contents.bounds);
    contents.areas = readAreas(reader);
    const std::size_t linkCount = readCount(reader, 32);
    std::set<std::uint32_t> linkIds;
    for (std::size_t index = 0; index < linkCount; ++index) {
        MeshLink3D link = readLink(reader, contents.areas.size());
        if (!linkIds.insert(link.id).second) {
            refuse();
        }
        contents.links.push_back(std::move(link));
    }

    // Every place of a tile holds one tile, and a mesh holds polygons or layers by the kind it was baked as.
    std::set<std::tuple<int, int, int>> places;
    const std::size_t meshCount = readCount(reader, 40);
    for (std::size_t index = 0; index < meshCount; ++index) {
        TileMesh3D mesh = readMesh(reader, contents, grid);
        if (contents.settings.obstacles || !places.emplace(mesh.x, mesh.z, mesh.layer).second) {
            refuse();
        }
        contents.meshes.push_back(std::move(mesh));
    }

    const std::size_t layerCount = readCount(reader, 41);
    for (std::size_t index = 0; index < layerCount; ++index) {
        TileLayer3D layer = readLayer(reader, contents, grid);
        if (!contents.settings.obstacles || !places.emplace(layer.x, layer.z, layer.layer).second) {
            refuse();
        }
        contents.layers.push_back(std::move(layer));
    }

    if (reader.getRemaining() != 0) {
        refuse();
    }

    return contents;
}

} // namespace haylen::navigation3d::recast
