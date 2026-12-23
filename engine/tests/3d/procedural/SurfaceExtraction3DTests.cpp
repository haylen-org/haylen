#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <utility>

#include "haylen/3d/procedural/DistanceField3D.hpp"
#include "haylen/3d/procedural/Geometry3D.hpp"
#include "haylen/3d/procedural/SurfaceExtraction3D.hpp"

namespace haylen::procedural3d {

// Checks the surfaces of distance fields that a game builds region by region and digs while it runs.
class SurfaceExtraction3DTest : public ::testing::TestWithParam<SurfaceExtraction3D::Method> {
  protected:
    using Place = std::array<float, 3>;

    // The regions split the field in the middle along each axis, through the solid.
    static constexpr int kRegions = 8;

    // A ball with a rough relief, a hole and a smooth arm, which leaves cells whose surface splits their faces in every way.
    [[nodiscard]] static DistanceField3D makeRock(int width = 41, float start = -5.0F) {
        DistanceField3D field({.width = width, .height = 41, .depth = 41, .spacing = 0.25F, .origin = {start, -5.0F, -5.0F}});
        field.apply({.shape = {.radius = 3.0F, .relief = DistanceField3D::Relief{.seed = 7, .frequency = 0.3F, .amplitude = 0.8F, .fractal = {.octaves = 1}}}});
        field.apply({.shape = {.kind = DistanceField3D::ShapeKind::Capsule, .center = {1.0F, 2.0F, 0.0F}, .radius = 0.7F, .height = 4.0F}, .blend = 0.8F});
        field.apply({.operation = DistanceField3D::Operation::Subtract, .shape = {.center = {0.0F, 0.3F, 2.5F}, .radius = 1.2F}});
        return field;
    }

    [[nodiscard]] static math::Box3D getRegion(const DistanceField3D& field, int region) {
        const math::Box3D bounds = field.getBounds();
        const math::Vec3 middle = bounds.getCenter();
        const math::Vec3 low{(region & 1) != 0 ? middle.x : bounds.min.x, (region & 2) != 0 ? middle.y : bounds.min.y, (region & 4) != 0 ? middle.z : bounds.min.z};
        return {low, low + bounds.getHalfExtents()};
    }

    [[nodiscard]] static Place toPlace(math::Vec3 point) {
        return {point.x, point.y, point.z};
    }

    // How often each edge runs in its direction less how often it runs back, which is zero for every edge of a closed surface whose triangles all face out.
    static void countEdges(const Geometry3D& geometry, std::map<std::pair<Place, Place>, int>& edges) {
        for (std::size_t corner = 0; corner < geometry.indices.size(); ++corner) {
            const std::size_t next = corner % 3 == 2 ? corner - 2 : corner + 1;
            const Place from = toPlace(geometry.positions[geometry.indices[corner]]);
            const Place to = toPlace(geometry.positions[geometry.indices[next]]);
            edges[{std::min(from, to), std::max(from, to)}] += from < to ? 1 : -1;
        }
    }

    // The places of the vertices, each with its normal.
    [[nodiscard]] static std::set<std::pair<Place, Place>> getVertices(const Geometry3D& geometry) {
        std::set<std::pair<Place, Place>> vertices;
        for (std::size_t vertex = 0; vertex < geometry.positions.size(); ++vertex) {
            vertices.emplace(toPlace(geometry.positions[vertex]), toPlace(geometry.normals[vertex]));
        }
        return vertices;
    }

    [[nodiscard]] static float measureVolume(const Geometry3D& geometry) {
        float volume = 0.0F;
        for (std::size_t corner = 0; corner < geometry.indices.size(); corner += 3) {
            volume += math::Vec3::dot(geometry.positions[geometry.indices[corner]], math::Vec3::cross(geometry.positions[geometry.indices[corner + 1]], geometry.positions[geometry.indices[corner + 2]])) / 6.0F;
        }
        return volume;
    }

    // How closely the normals of the vertices follow their triangles, 1 where every normal stands straight on them.
    [[nodiscard]] static float measureAgreement(const Geometry3D& geometry) {
        float agreement = 0.0F;
        float area = 0.0F;
        for (std::size_t corner = 0; corner < geometry.indices.size(); corner += 3) {
            const std::array<std::uint32_t, 3> vertices{geometry.indices[corner], geometry.indices[corner + 1], geometry.indices[corner + 2]};
            const math::Vec3 face = math::Vec3::cross(geometry.positions[vertices[1]] - geometry.positions[vertices[0]], geometry.positions[vertices[2]] - geometry.positions[vertices[0]]);
            area += face.getLength();
            for (const std::uint32_t vertex : vertices) {
                agreement += math::Vec3::dot(face, geometry.normals[vertex]) / 3.0F;
            }
        }
        return agreement / area;
    }
};

// The regions come from one field, and then from two fields that meet in the middle, each of which goes on for one cell past the plane where they meet.
TEST_P(SurfaceExtraction3DTest, RegionsMeetInOneClosedSurfaceThatFacesOut) {
    const DistanceField3D whole = makeRock();
    const DistanceField3D left = makeRock(22);
    const DistanceField3D right = makeRock(22, -0.25F);

    // Every vertex of a region is one of the whole surface with its normal, so no line shows in the light where two meshes meet.
    const std::set<std::pair<Place, Place>> vertices = getVertices(SurfaceExtraction3D::extract(whole, {.method = GetParam()}));

    // The samples inside the solid measure its volume.
    float inside = 0.0F;
    for (const float distance : whole.getValues()) {
        inside += distance < 0.0F ? 0.25F * 0.25F * 0.25F : 0.0F;
    }

    for (const std::array<const DistanceField3D*, 2>& fields : {std::array{&whole, &whole}, std::array{&left, &right}}) {
        std::map<std::pair<Place, Place>, int> edges;
        float volume = 0.0F;
        for (int region = 0; region < kRegions; ++region) {
            const DistanceField3D& field = *fields[static_cast<std::size_t>(region & 1)];
            const Geometry3D geometry = SurfaceExtraction3D::extract(field, {.method = GetParam(), .region = getRegion(whole, region)});
            countEdges(geometry, edges);
            EXPECT_TRUE(std::ranges::includes(vertices, getVertices(geometry)));
            volume += measureVolume(geometry);
            EXPECT_GT(measureAgreement(geometry), 0.95F);
        }

        ASSERT_FALSE(edges.empty());
        for (const auto& [edge, count] : edges) {
            EXPECT_EQ(count, 0);
        }
        EXPECT_NEAR(volume, inside, inside * 0.05F);
    }
}

TEST_P(SurfaceExtraction3DTest, DiggingChangesOnlyTheRegionsThatItsBoxTouches) {
    DistanceField3D field = makeRock();
    std::array<Geometry3D, kRegions> before;
    for (int region = 0; region < kRegions; ++region) {
        before[static_cast<std::size_t>(region)] = SurfaceExtraction3D::extract(field, {.method = GetParam(), .region = getRegion(field, region)});
    }

    const std::optional<math::Box3D> changed = field.apply({.operation = DistanceField3D::Operation::Subtract, .shape = {.center = {-1.9F, -1.9F, -1.9F}, .radius = 0.6F}});
    ASSERT_TRUE(changed.has_value());
    int kept = 0;
    for (int region = 0; region < kRegions; ++region) {
        const math::Box3D box = getRegion(field, region);
        const std::optional<DistanceField3D> part = field.copyRegion(box);
        ASSERT_TRUE(part.has_value());
        const bool isSame = SurfaceExtraction3D::extract(*part, {.method = GetParam(), .region = box}) == before[static_cast<std::size_t>(region)];
        EXPECT_TRUE(isSame || changed->intersects(box));
        kept += isSame ? 1 : 0;
    }

    // The hole lies in the first region alone.
    EXPECT_EQ(kept, kRegions - 1);
}

INSTANTIATE_TEST_SUITE_P(Methods, SurfaceExtraction3DTest, ::testing::Values(SurfaceExtraction3D::Method::MarchingCubes, SurfaceExtraction3D::Method::SurfaceNets), [](const auto& test) { return test.param == SurfaceExtraction3D::Method::MarchingCubes ? "MarchingCubes" : "SurfaceNets"; });

} // namespace haylen::procedural3d
