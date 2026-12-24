#include <gtest/gtest.h>

#include <cmath>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/VectorFormats.hpp"
#include "haylen/graphics/VectorImage.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Polygon2D.hpp"
#include "haylen/math/Spline3D.hpp"
#include "haylen/text/FontFamily.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "haylen/text/Outlines.hpp"
#include "support/EngineFixture.hpp"
#include "support/MeshChecks3D.hpp"
#include "support/TestFiles.hpp"

namespace haylen::graphics3d {

// Checks the generators of meshes: the volume and the closure of their solids, where their faces look and the sentences of the options they refuse.
class Primitives3DTest : public ::testing::Test {
  protected:
    // Whether every normal of the mesh points away from the axis `y` or the origin, as the outside of a solid of revolution or a sphere does.
    [[nodiscard]] static bool facesOut(const MeshData3D& mesh, bool aroundAxis) {
        for (std::size_t vertex = 0; vertex < mesh.positions.size(); ++vertex) {
            math::Vec3 away = mesh.positions[vertex];
            if (aroundAxis) {
                away.y = 0.0F;
            }
            if (away.getLength() < 1e-4F) {
                continue;
            }
            if (math::Vec3::dot(mesh.normals[vertex], away) < 0.0F) {
                return false;
            }
        }
        return true;
    }

    // The message of the error that the generator throws, or an empty text when it throws none.
    template <typename Generator> [[nodiscard]] static std::string refusalOf(Generator generator) {
        try {
            static_cast<void>(generator());
        } catch (const std::invalid_argument& error) {
            return error.what();
        }
        return {};
    }
};

TEST_F(Primitives3DTest, BoxEnclosesItsVolumeAndTurnsInwardOnRequest) {
    const MeshData3D box = Primitives3D::box({.size = {2.0F, 2.0F, 2.0F}, .widthSegments = 2});
    const MeshData3D room = Primitives3D::box({.size = {2.0F, 2.0F, 2.0F}, .inward = true});

    EXPECT_NEAR(test::MeshChecks3D::getVolume(box), 8.0F, 1e-4F);
    EXPECT_NEAR(test::MeshChecks3D::getVolume(room), -8.0F, 1e-4F);
    EXPECT_TRUE(test::MeshChecks3D::isClosed(box));
    EXPECT_EQ(box.tangents.size(), box.positions.size());
}

TEST_F(Primitives3DTest, SphereApproachesTheVolumeOfItsRadiusAndFacesOut) {
    const MeshData3D sphere = Primitives3D::sphere({.radius = 1.0F, .widthSegments = 64, .heightSegments = 32});
    const float expected = 4.0F / 3.0F * math::Math::kPi;

    EXPECT_NEAR(test::MeshChecks3D::getVolume(sphere), expected, expected * 0.02F);
    EXPECT_TRUE(facesOut(sphere, false));
}

// A sphere whose faces look in encloses its volume the other way around and keeps the middle of its texture along negative z, with positive x three quarters across it, as an equirectangular panorama lies around a camera at its middle, and an arc keeps the part of the turn around that middle.
TEST_F(Primitives3DTest, SphereTurnsInwardAroundThePanoramaOfItsTextureAndKeepsItsArc) {
    const MeshData3D room = Primitives3D::sphere({.radius = 1.0F, .widthSegments = 4, .heightSegments = 2, .inward = true});
    const MeshData3D half = Primitives3D::sphere({.radius = 1.0F, .widthSegments = 4, .heightSegments = 2, .arc = math::Math::kPi, .inward = true});

    EXPECT_LT(test::MeshChecks3D::getVolume(room), 0.0F);
    EXPECT_FALSE(facesOut(room, false));
    for (std::size_t vertex = 0; vertex < room.positions.size(); ++vertex) {
        const math::Vec3& position = room.positions[vertex];
        if (std::abs(position.y) > 1e-4F) {
            continue;
        }
        const float u = room.uv0[vertex].x;
        if (std::abs(u - 0.5F) < 1e-4F) {
            EXPECT_NEAR(position.z, -1.0F, 1e-4F);
        }
        if (std::abs(u - 0.75F) < 1e-4F) {
            EXPECT_NEAR(position.x, 1.0F, 1e-4F);
        }
    }

    for (const math::Vec3& position : half.positions) {
        EXPECT_LE(position.z, 1e-4F);
    }
    EXPECT_EQ(refusalOf([] { return Primitives3D::sphere({.arc = 0.0F}); }), "The arc of a primitive must be a finite number above 0.");
}

TEST_F(Primitives3DTest, PlatonicSolidsAndTheIcosphereAreClosed) {
    EXPECT_TRUE(test::MeshChecks3D::isClosed(Primitives3D::tetrahedron({})));
    EXPECT_TRUE(test::MeshChecks3D::isClosed(Primitives3D::octahedron({})));
    EXPECT_TRUE(test::MeshChecks3D::isClosed(Primitives3D::dodecahedron({})));
    EXPECT_TRUE(test::MeshChecks3D::isClosed(Primitives3D::icosahedron({})));

    const MeshData3D icosphere = Primitives3D::icosphere({.radius = 1.0F, .subdivisions = 2});
    EXPECT_EQ(test::MeshChecks3D::getTriangleCount(icosphere), 20U * 9U);
    EXPECT_GT(test::MeshChecks3D::getVolume(icosphere), 0.0F);
}

TEST_F(Primitives3DTest, FlatSolidsReachTheSphereOfTheirRadius) {
    for (const auto& make : {&Primitives3D::tetrahedron, &Primitives3D::octahedron, &Primitives3D::dodecahedron, &Primitives3D::icosahedron}) {
        const MeshData3D solid = make({.radius = 2.0F});
        for (const math::Vec3 position : solid.positions) {
            EXPECT_NEAR(position.getLength(), 2.0F, 1e-5F);
        }
    }
}

// A teapot of two centimeters keeps the triangles that one of a meter has, so no size opens holes in it.
TEST_F(Primitives3DTest, TeapotKeepsItsTrianglesAtEverySize) {
    const MeshData3D large = Primitives3D::teapot({.segments = 16, .tangents = false});
    const MeshData3D small = Primitives3D::teapot({.size = 0.02F, .segments = 16, .tangents = false});

    EXPECT_EQ(test::MeshChecks3D::getTriangleCount(small), test::MeshChecks3D::getTriangleCount(large));
}

// The last points of a full turn take the very positions of the first, so the seam of each closed primitive shares its positions and the mesh tools see one closed surface.
TEST_F(Primitives3DTest, ClosedPrimitivesMeetAtTheVeryPositionsOfTheirSeams) {
    const std::vector<math::Vec2> outline{{0.0F, -0.5F}, {0.4F, -0.3F}, {0.5F, 0.2F}, {0.0F, 0.5F}};

    EXPECT_TRUE(test::MeshChecks3D::isClosed(Primitives3D::sphere({.radius = 0.35F, .widthSegments = 24, .heightSegments = 16})));
    EXPECT_TRUE(test::MeshChecks3D::isClosed(Primitives3D::capsule({})));
    EXPECT_TRUE(test::MeshChecks3D::isClosed(Primitives3D::cylinder({.topRadius = 0.3F})));
    EXPECT_TRUE(test::MeshChecks3D::isClosed(Primitives3D::torus({})));
    EXPECT_TRUE(test::MeshChecks3D::isClosed(Primitives3D::torusKnot({})));
    EXPECT_TRUE(test::MeshChecks3D::isClosed(Primitives3D::lathe(outline, {.segments = 20})));
    EXPECT_TRUE(test::MeshChecks3D::isClosed(Primitives3D::icosphere({.radius = 1.0F, .subdivisions = 3})));
}

TEST_F(Primitives3DTest, BeveledExtrusionIsAClosedSolid) {
    const std::vector<std::vector<math::Vec2>> outlines{{{0.0F, 0.0F}, {1.0F, 0.0F}, {1.0F, 1.0F}, {0.0F, 1.0F}}};
    const MeshData3D extruded = Primitives3D::extrude(outlines, {.depth = 0.5F, .bevelThickness = 0.05F, .bevelSize = 0.05F});

    EXPECT_GT(test::MeshChecks3D::getVolume(extruded), 0.0F);
    EXPECT_TRUE(test::MeshChecks3D::isClosed(extruded));
}

// The letters and the colored shapes are closed solids of their area times their depth, upright around the origin, whose faces look out.
TEST_F(Primitives3DTest, RaisesTextAndVectorImagesIntoClosedSolids) {
    test::EngineFixture fixture;
    const auto layout = fixture.engine().getService<text::FontLibrary>().getDefaultFamily()->layout("Bo", {.size = 100.0F});
    const MeshData3D letters = Primitives3D::text(*layout, {.extrude = {.depth = 0.2F}, .scale = 0.01F});
    const float area = math::Polygon2D::getArea(text::Outlines::make(*layout)) * 0.0001F;
    EXPECT_TRUE(test::MeshChecks3D::isClosed(letters));
    EXPECT_NEAR(test::MeshChecks3D::getVolume(letters), area * 0.2F, area * 0.002F);
    EXPECT_LT(letters.box.min.x, 0.0F);
    EXPECT_GT(letters.box.max.x, 0.0F);

    const std::string document = R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 100 100"><rect width="100" height="100" fill="#FF0000"/><rect x="10" y="10" width="30" height="30" fill="#0000FF"/></svg>)";
    const graphics::VectorImage image = graphics::VectorFormats().open(test::TestFiles::bytes(document));
    const Primitives3D::RaisedImage sign = Primitives3D::vectorImage(image, {.extrude = {.depth = 0.1F}});
    ASSERT_EQ(sign.colors.size(), 2U);
    EXPECT_EQ(sign.colors[1], (math::Color{0.0F, 0.0F, 1.0F, 1.0F}));
    ASSERT_EQ(sign.mesh.getSubmeshes().size(), 2U);
    EXPECT_EQ(sign.mesh.getSubmeshes()[1].material, 1U);
    EXPECT_NEAR(test::MeshChecks3D::getVolume(sign.mesh), 0.1F, 1e-4F);

    // The blue square lies above the middle on the left, as the document shows it.
    const std::uint32_t corner = sign.mesh.getCorner(sign.mesh.getSubmeshes()[1].firstIndex);
    EXPECT_LT(sign.mesh.positions[corner].x, 0.0F);
    EXPECT_GT(sign.mesh.positions[corner].y, 0.0F);
    EXPECT_EQ(refusalOf([&] { return Primitives3D::text(*fixture.engine().getService<text::FontLibrary>().getDefaultFamily()->layout(" ", {}), {}); }), "The text shows no outline to raise. Write letters of a TrueType or an OpenType font.");
}

TEST_F(Primitives3DTest, SplitsTheTwelveEdgesOfALineBox) {
    const std::vector<math::Vec3> lines = Primitives3D::lineBox({.size = {2.0F, 4.0F, 6.0F}, .widthSegments = 2, .heightSegments = 1, .depthSegments = 3});
    ASSERT_EQ(lines.size(), 48U);
    float length = 0.0F;
    for (std::size_t point = 0; point < lines.size(); point += 2) {
        length += math::Vec3::distance(lines[point], lines[point + 1]);
    }

    EXPECT_NEAR(length, 48.0F, 1e-3F);
    EXPECT_EQ(refusalOf([] { return Primitives3D::lineBox({.depthSegments = 0}); }), "A primitive needs 1 or more segments along the depth, but it has 0.");
}

TEST_F(Primitives3DTest, LatheNormalsLookAwayFromTheAxis) {
    const std::vector<math::Vec2> outline{{0.5F, 0.0F}, {0.6F, 0.5F}, {0.5F, 1.0F}};
    const MeshData3D vase = Primitives3D::lathe(outline, {.segments = 24});

    EXPECT_TRUE(facesOut(vase, true));
}

TEST_F(Primitives3DTest, TubeFollowsItsCurve) {
    const math::Spline3D curve{{{0.0F, 0.0F, 0.0F}, {0.0F, 0.0F, -2.0F}, {1.0F, 0.0F, -4.0F}}};
    const MeshData3D tube = Primitives3D::tube(curve, {});

    EXPECT_FALSE(tube.positions.empty());
    EXPECT_EQ(tube.normals.size(), tube.positions.size());
}

TEST_F(Primitives3DTest, RefusalsSayWhatIsWrong) {
    EXPECT_EQ(refusalOf([] { return Primitives3D::capsule({.radius = 1.0F, .height = 1.0F}); }), "The height of a capsule must be at least twice its radius, since it holds both of its ends.");
    EXPECT_EQ(refusalOf([] { return Primitives3D::box({.widthSegments = 0}); }), "A primitive needs 1 or more segments along the width, but it has 0.");

    const std::vector<math::Vec2> point{{1.0F, 0.0F}};
    EXPECT_EQ(refusalOf([&point] { return Primitives3D::lathe(point, {}); }), "A lathe needs 2 points or more in its outline, but it has 1.");
}

} // namespace haylen::graphics3d
