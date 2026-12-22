#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "2d/navigation/delaunay/MeshLink2D.hpp"
#include "2d/navigation/delaunay/NavTile2D.hpp"
#include "haylen/2d/navigation/NavMeshSettings2D.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::content {
class BinaryReader;
class BinaryWriter;
} // namespace haylen::content

namespace haylen::navigation2d::delaunay {

// The `.navmesh2d` format: the settings and bounds of a navigation mesh of 2D, the names of its areas, its links, and for every tile its clipped polygons, which obstacles rebuild the tile from, and its triangles without obstacles, which the mesh takes as they are, in little-endian order after the magic `HNM2` and the version. Its bytes may be hostile, so the reader checks every count against the bytes that remain, every area against the areas it names, every point against the tile it belongs to, every corner and neighbor of a triangle against the tile and every neighbor against the triangle across its side, and the number of tiles against the bounds, and fails with the sentence that the file is damaged or was not made by this version of Haylen.
class NavMeshFile2D final {
  public:
    // A tile: the polygons it builds from and its triangles without obstacles.
    struct Tile {
        std::vector<NavTile2D::Polygon> sources;
        NavTile2D::Mesh mesh;
    };

    struct Contents {
        NavMeshSettings2D settings;
        math::Rect2D bounds;
        std::vector<std::string> areas;
        std::vector<MeshLink2D> links;
        std::vector<Tile> tiles;
    };

    static constexpr std::uint32_t kMagic = 0x324D4E48;
    static constexpr std::uint32_t kVersion = 2;
    static constexpr std::size_t kMaxAreaName = 256;

    [[nodiscard]] static std::vector<std::uint8_t> encode(const Contents& contents);

    // Throws `content::Error` that names the file for bytes that break any rule of the format.
    [[nodiscard]] static Contents decode(std::span<const std::uint8_t> bytes, std::string_view file);

  private:
    [[nodiscard]] static std::string getSubject(std::string_view file);

    static void writeFloat(content::BinaryWriter& writer, float value);
    static void writePoint(content::BinaryWriter& writer, math::Vec2 point);

    [[nodiscard]] static float readFinite(content::BinaryReader& reader);
    [[nodiscard]] static math::Vec2 readPoint(content::BinaryReader& reader);
    [[nodiscard]] static bool readFlag(content::BinaryReader& reader);
    [[nodiscard]] static std::size_t readCount(content::BinaryReader& reader, std::size_t itemSize);
    [[nodiscard]] static NavMeshSettings2D readSettings(content::BinaryReader& reader);
    [[nodiscard]] static math::Rect2D readRect(content::BinaryReader& reader);
    [[nodiscard]] static std::vector<std::string> readAreas(content::BinaryReader& reader);
    [[nodiscard]] static MeshLink2D readLink(content::BinaryReader& reader, std::size_t areaCount);
    [[nodiscard]] static Tile readTile(content::BinaryReader& reader, std::size_t areaCount, math::Vec2 min, math::Vec2 max, std::size_t& points);
    [[nodiscard]] static std::vector<NavTile2D::Polygon> readSources(content::BinaryReader& reader, std::size_t areaCount, math::Vec2 min, math::Vec2 max, std::size_t& points);
    [[nodiscard]] static NavTile2D::Mesh readMesh(content::BinaryReader& reader, std::size_t areaCount, math::Vec2 min, math::Vec2 max);
    [[nodiscard]] static NavTile2D::Triangle readTriangle(content::BinaryReader& reader, std::size_t areaCount, std::size_t vertexCount, std::size_t triangleCount, std::size_t index);

    // Tells whether every neighbor of every triangle shares its side, from its other end, and names the triangle back across it.
    [[nodiscard]] static bool areNeighborsShared(const std::vector<NavTile2D::Triangle>& triangles) noexcept;
    [[nodiscard]] static bool isInsideTile(math::Vec2 point, math::Vec2 min, math::Vec2 max) noexcept;
};

} // namespace haylen::navigation2d::delaunay
