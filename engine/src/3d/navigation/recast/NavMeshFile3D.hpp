#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "3d/navigation/recast/MeshLink3D.hpp"
#include "3d/navigation/recast/TileGrid3D.hpp"
#include "3d/navigation/recast/TileLayer3D.hpp"
#include "3d/navigation/recast/TileMesh3D.hpp"
#include "haylen/3d/navigation/NavMeshSettings3D.hpp"
#include "haylen/math/Box3D.hpp"

namespace haylen::core {
class ByteReader;
class ByteWriter;
} // namespace haylen::core

namespace haylen::navigation3d::recast {

// The `.navmesh3d` format: the settings and bounds of the bake, the names of the areas, the links and the stored tiles of a navigation mesh, in little-endian order after the magic `HNAV` and the version. Its bytes may be hostile, so the reader checks every count against the bytes that remain and every index, neighbor, area, detail triangle and layer voxel against what it names, with the placement of every tile, the shape of every polygon and the reach of every point that the queries of Detour count on, before any of it reaches Detour, and fails with the sentence that the file is damaged or was not made by this version of Haylen.
class NavMeshFile3D final {
  public:
    struct Contents {
        NavMeshSettings3D settings;
        math::Box3D bounds;
        std::vector<std::string> areas;
        std::vector<MeshLink3D> links;
        std::vector<TileMesh3D> meshes;
        std::vector<TileLayer3D> layers;
    };

    static constexpr std::uint32_t kMagic = 0x56414E48;
    static constexpr std::uint32_t kVersion = 1;
    static constexpr std::size_t kMaxAreaName = 256;

    // The flag of each of the three edges of a detail triangle that lie on the outline of its polygon, two bits apart.
    static constexpr std::uint8_t kOutlineEdges = 0x15;

    [[nodiscard]] static std::vector<std::uint8_t> encode(const Contents& contents);

    // Throws `std::runtime_error` that names the file for bytes that break any rule of the format.
    [[nodiscard]] static Contents decode(std::span<const std::uint8_t> bytes, std::string_view file);

    // The sentence of a file that is damaged or was not made by this version of Haylen, for the bytes that the reader refuses and for layers whose voxels make polygons that no path crosses.
    [[nodiscard]] static std::string describeDamage(std::string_view file);

  private:
    // Refuses bytes that break a rule of the format, as a read past their end does, which `decode` turns into the error that names the file.
    [[noreturn]] static void refuse();
    [[nodiscard]] static Contents read(core::ByteReader& reader);

    static void writeVector(core::ByteWriter& writer, const std::array<float, 3>& value);
    static void writeArea(core::ByteWriter& writer, std::string_view name);
    static void writeSettings(core::ByteWriter& writer, const NavMeshSettings3D& settings);
    static void writeMesh(core::ByteWriter& writer, const TileMesh3D& mesh);
    static void writeLayer(core::ByteWriter& writer, const TileLayer3D& layer);

    [[nodiscard]] static float readFinite(core::ByteReader& reader);
    [[nodiscard]] static float readCoordinate(core::ByteReader& reader);
    [[nodiscard]] static std::array<float, 3> readVector(core::ByteReader& reader);
    [[nodiscard]] static bool readFlag(core::ByteReader& reader);
    [[nodiscard]] static std::size_t readCount(core::ByteReader& reader, std::size_t itemSize);
    [[nodiscard]] static NavMeshSettings3D readSettings(core::ByteReader& reader);
    [[nodiscard]] static std::vector<std::uint8_t> readBytes(core::ByteReader& reader, std::size_t count);
    [[nodiscard]] static std::string readArea(core::ByteReader& reader);
    [[nodiscard]] static std::vector<std::string> readAreas(core::ByteReader& reader);
    [[nodiscard]] static MeshLink3D readLink(core::ByteReader& reader, std::size_t areaCount);
    [[nodiscard]] static TileMesh3D readMesh(core::ByteReader& reader, const Contents& contents, const TileGrid3D& grid);
    [[nodiscard]] static TileLayer3D readLayer(core::ByteReader& reader, const Contents& contents, const TileGrid3D& grid);

    // These check what Detour trusts: the vertices and neighbors of every polygon and the vertices of every detail triangle, and the areas and the connections of every voxel of a layer, which must lead to a voxel of the layer.
    static void checkPolygons(const TileMesh3D& mesh, std::size_t areaCount, int tileCells);
    static void checkDetail(const TileMesh3D& mesh);
    static void checkVoxels(const TileLayer3D& layer, std::size_t areaCount);
    static void checkTile(const TileGrid3D& grid, float cellSize, int x, int z, const std::array<float, 3>& min, const std::array<float, 3>& max);
};

} // namespace haylen::navigation3d::recast
