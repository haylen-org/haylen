#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "gpu/NullDevice.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Quat.hpp"
#include "support/AllocationTracker.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"
#include "support/MaterialShaders.hpp"

namespace haylen::graphics3d {

// The contours of materials: the normals that a mesh keeps for them, the draws that they take in a frame and the surfaces that take none.
class Contour3DTest : public ::testing::Test {
  protected:
    using AlphaMode = Material3D::AlphaMode;
    using Options = Material3D::Options;

    void SetUp() override {
        ASSERT_TRUE(fixture.readShaders3D());
        box = Mesh3D::create(getDevice(), Primitives3D::box({}));
        colors = getDevice().createTexture(graphics::Image(2, 2));
        camera.position = {0.0F, 1.0F, 6.0F};
    }

    [[nodiscard]] graphics::Device& getDevice() {
        return fixture.engine().getGraphics();
    }

    // The sentence that refuses the options, or nothing for options that make a material.
    [[nodiscard]] static std::string refuse(const Options& options) {
        try {
            static_cast<void>(Material3D::create(options));
        } catch (const std::invalid_argument& error) {
            return error.what();
        }

        return {};
    }

    void renderEachFrame() {
        // clang-format off
        fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([this](core::Engine& engine) {
            engine.getService<Renderer3D>().render(world, camera);
        }));
        // clang-format on
    }

    // The draws and the instances of the passes of a frame once the world settled, without the passes of the screen.
    [[nodiscard]] std::vector<std::array<int, 2>> drawFrame() {
        fixture.frames(2);
        EXPECT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
        std::vector<std::array<int, 2>> drawn;
        for (const gpu::NullDevice::PassRecord& pass : fixture.device().getGpu().getLastFrame().passes) {
            if (!pass.swapchain) {
                drawn.push_back({pass.draws, pass.instances});
            }
        }

        return drawn;
    }

    [[nodiscard]] static math::Mat4 placeAt(float x, float mirror = 1.0F) {
        return math::Mat4::compose({x, 0.0F, 0.0F}, math::Quat::identity(), {mirror, 1.0F, 1.0F});
    }

    test::EngineFixture fixture;
    Mesh3D box;
    graphics::Texture colors;
    Camera3D camera;
    std::shared_ptr<RenderWorld3D> world = std::make_shared<RenderWorld3D>();
};

// Every corner of a box holds three vertices, one for each face, which move out together along the diagonal of the corner.
TEST_F(Contour3DTest, JoinsTheNormalsOfTheFacesThatMeetAtAHardEdge) {
    const MeshData3D data = Primitives3D::box({});
    const std::vector<math::Vec3> normals = data.makeContourNormals();
    ASSERT_EQ(normals.size(), data.positions.size());
    for (std::size_t vertex = 0; vertex < normals.size(); ++vertex) {
        const math::Vec3 diagonal = data.positions[vertex].getNormalized();
        EXPECT_NEAR(math::Vec3::dot(normals[vertex], diagonal), 1.0F, 1e-5F) << vertex;
    }
}

TEST_F(Contour3DTest, LeavesSmoothAndTwoSidedMeshesToTheirOwnNormals) {
    EXPECT_TRUE(Primitives3D::sphere({}).makeContourNormals().empty());

    MeshData3D sheet;
    sheet.positions = {{0.0F, 0.0F, 0.0F}, {1.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F}, {0.0F, 0.0F, 0.0F}, {1.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F}};
    sheet.normals = {{0.0F, 0.0F, 1.0F}, {0.0F, 0.0F, 1.0F}, {0.0F, 0.0F, 1.0F}, {0.0F, 0.0F, -1.0F}, {0.0F, 0.0F, -1.0F}, {0.0F, 0.0F, -1.0F}};
    sheet.indices = {0, 1, 2, 3, 5, 4};
    const std::vector<math::Vec3> normals = sheet.makeContourNormals();
    ASSERT_EQ(normals.size(), sheet.normals.size());
    for (std::size_t vertex = 0; vertex < normals.size(); ++vertex) {
        EXPECT_NEAR(math::Vec3::dot(normals[vertex], sheet.normals[vertex]), 1.0F, 1e-5F) << vertex;
    }
}

TEST_F(Contour3DTest, KeepsTheNormalsOfAMeshOnlyWhereItsContourNeedsThem) {
    EXPECT_TRUE(box.getContourNormals().isValid());
    EXPECT_FALSE(Mesh3D::create(getDevice(), Primitives3D::sphere({})).getContourNormals().isValid());
    EXPECT_FALSE(Mesh3D::create(getDevice(), Primitives3D::box({}), {.contour = false}).getContourNormals().isValid());
    EXPECT_FALSE(Mesh3D::create(getDevice(), Primitives3D::box({}), {.dynamic = true}).getContourNormals().isValid());

    const std::vector<math::Vec3> tooFew(3, math::Vec3::up());
    EXPECT_THROW(static_cast<void>(Mesh3D::create(getDevice(), Primitives3D::box({}), {.contourNormals = &tooFew})), std::invalid_argument);
}

TEST_F(Contour3DTest, RefusesTheContoursThatNoSurfaceShows) {
    EXPECT_EQ(refuse({.contourWidth = 0.02F}), "");
    EXPECT_EQ(refuse({.baseColorTexture = colors, .alphaMode = AlphaMode::Mask, .contourWidth = 2.0F, .contourUnit = Material3D::ContourUnit::Points}), "");
    EXPECT_EQ(refuse({.contourWidth = -0.1F}), "The contour width of a material must be a finite number of 0 or more.");
    EXPECT_EQ(refuse({.contourWidth = std::numeric_limits<float>::infinity()}), "The contour width of a material must be a finite number of 0 or more.");
    EXPECT_EQ(refuse({.contourColor = {.r = std::nanf(""), .g = 0.0F, .b = 0.0F, .a = 1.0F}}), R"(The "contourColor" of a material must be a color of finite numbers.)");
    EXPECT_NE(refuse({.alphaMode = AlphaMode::Blend, .contourWidth = 0.02F}).find("only a solid material takes one"), std::string::npos);
    EXPECT_NE(refuse({.contourWidth = 0.02F, .transmission = 0.5F}).find("only a solid material takes one"), std::string::npos);
    EXPECT_NE(refuse({.projection = Material3D::Projection::World, .alphaMode = AlphaMode::Mask, .contourWidth = 0.02F}).find("cut by the alpha of its base color texture"), std::string::npos);

    const graphics::Shader glow = graphics::Shader::parse(test::MaterialShaders::read("surface-glow"));
    EXPECT_NE(refuse({.contourWidth = 0.02F, .shader = glow}).find("Only the standard surface draws a contour"), std::string::npos);
}

// Two copies of a box take one draw for their surfaces and one for their contours, which the G-buffer of a view holds too, while the shadow map of the sun holds the surfaces alone.
TEST_F(Contour3DTest, DrawsTheContoursOfARunOfCopiesInOneMoreDrawAndCastsNoShadow) {
    Material3D ink = Material3D::create();
    static_cast<void>(world->add({.mesh = box, .materials = {ink}, .transform = placeAt(-1.0F)}));
    static_cast<void>(world->add({.mesh = box, .materials = {ink}, .transform = placeAt(1.0F)}));
    static_cast<void>(world->addLight({.direction = math::Vec3{0.3F, -1.0F, -0.2F}.getNormalized(), .castsShadows = true}));
    camera.antialiasing = "temporal";
    renderEachFrame();
    const std::vector<std::array<int, 2>> plain = drawFrame();

    Options options = ink.getOptions();
    options.contourWidth = 0.02F;
    ink.setOptions(options);
    const std::vector<std::array<int, 2>> contoured = drawFrame();
    ASSERT_EQ(contoured.size(), plain.size());

    int grown = 0;
    int kept = 0;
    for (std::size_t pass = 0; pass < plain.size(); ++pass) {
        const int draws = contoured[pass][0] - plain[pass][0];
        EXPECT_EQ(contoured[pass][1] - plain[pass][1], draws * 2) << pass;
        grown += draws;
        kept += draws == 0 ? 1 : 0;
    }

    // The G-buffer and the view, and none of the passes of the shadows.
    EXPECT_EQ(grown, 2);
    EXPECT_GE(kept, 1);

    options.contourWidth = 0.0F;
    ink.setOptions(options);
    EXPECT_EQ(drawFrame(), plain);
}

// Every kind of surface that takes a contour draws it, in views with and without a G-buffer, also mirrored and on both tiers of the renderer.
TEST_F(Contour3DTest, DrawsTheContourOfEverySurfaceThatTakesOne) {
    const Options masked{.baseColorTexture = colors, .alphaMode = AlphaMode::Mask, .contourWidth = 0.02F};
    Options hashed{.alphaMode = AlphaMode::Hashed, .contourWidth = 3.0F, .contourUnit = Material3D::ContourUnit::Points};
    hashed.fadeStart = 10.0F;
    hashed.fadeEnd = 20.0F;
    Options toon{.model = Material3D::Model::Toon, .contourWidth = 0.02F, .contourColor = {.r = 0.2F, .g = 0.0F, .b = 0.1F, .a = 1.0F}};
    MeshData3D painted = Primitives3D::sphere({});
    painted.colors.assign(painted.positions.size(), {1.0F, 1.0F, 1.0F, 0.5F});
    const Mesh3D sphere = Mesh3D::create(getDevice(), painted);

    renderEachFrame();
    for (const std::string& antialiasing : {std::string(), std::string("temporal")}) {
        camera.antialiasing = antialiasing;
        for (const Options& options : {masked, hashed, toon}) {
            for (const Mesh3D& mesh : {box, sphere}) {
                const Material3D material = Material3D::create(options);
                const std::array placed{world->add({.mesh = mesh, .materials = {material}, .transform = placeAt(-1.0F)}), world->add({.mesh = mesh, .materials = {material}, .transform = placeAt(1.0F, -1.0F)})};
                static_cast<void>(drawFrame());
                ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
                for (const MeshInstance3D& instance : placed) {
                    world->remove(instance);
                }
            }
        }
    }
}

// The line of a surface tests the stencil as the front faces of the surface do and leaves its values alone, so the line shows where its surface shows and marks no pixel.
TEST_F(Contour3DTest, TestsTheStencilOfItsSurfaceWithoutWritingIt) {
    const Material3D::Stencil stencil{.front = {.compare = gpu::Device::CompareFunction::Equal, .pass = gpu::Device::StencilOperation::IncrementClamp}, .back = gpu::Device::StencilFace{}, .reference = 2, .readMask = 0x0F};
    const Material3D material = Material3D::create({.stencil = stencil, .contourWidth = 0.02F});
    static_cast<void>(world->add({.mesh = box, .materials = {material}}));
    renderEachFrame();
    static_cast<void>(drawFrame());
    ASSERT_TRUE(material.getContour().isValid());

    const std::optional<Material3D::Stencil>& line = material.getContour().getOptions().stencil;
    ASSERT_TRUE(line.has_value());
    EXPECT_EQ(line->front, stencil.front);
    EXPECT_FALSE(line->back.has_value());
    EXPECT_EQ(line->reference, 2);
    EXPECT_EQ(line->readMask, 0x0F);
    EXPECT_EQ(line->writeMask, 0);
}

// A static mesh without normals makes them for its contours, while a dynamic one, whose contours follow the normals that its updates bring, names what it lacks.
TEST_F(Contour3DTest, NamesTheNormalsThatTheContourOfADynamicMeshNeeds) {
    MeshData3D data = Primitives3D::box({});
    data.normals.clear();
    data.tangents.clear();
    const Material3D ink = Material3D::create({.model = Material3D::Model::Unlit, .contourWidth = 0.02F});
    static_cast<void>(world->add({.mesh = Mesh3D::create(getDevice(), data), .materials = {ink}}));
    renderEachFrame();
    static_cast<void>(drawFrame());

    static_cast<void>(world->add({.mesh = Mesh3D::create(getDevice(), data, {.dynamic = true}), .materials = {ink}}));
    fixture.frames(1);
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_EQ(std::string(fixture.engine().getError()->what()), "The contour of a material moves the vertices of the mesh it draws out along their normals, which the mesh lacks. Give the mesh normals, or set the contour width of the material to 0.");
}

// The line reaches past the bounds of its instance, so an instance whose bounds just left the view draws until its line left too, by the width in meters with the scale of the instance or by the width in points at its distance, and it follows a width that changes.
TEST_F(Contour3DTest, DrawsAnInstanceUntilItsLineLeftTheView) {
    camera.position = {0.0F, 0.0F, 6.0F};
    const float slope = std::tan(camera.fieldOfView * 0.5F);

    // The center lies past the top of the view by the radius of the box and a tenth of a meter more, measured across the top, and the instance draws at twice the size of its mesh.
    const float height = 6.0F * slope + (box.getSphere().radius * 2.0F + 0.1F) * std::sqrt(1.0F + slope * slope);
    const Material3D ink = Material3D::create({});
    static_cast<void>(world->add({.mesh = box, .materials = {ink}, .transform = math::Mat4::compose({0.0F, height, 0.0F}, math::Quat::identity(), {2.0F, 2.0F, 2.0F})}));
    renderEachFrame();
    const Renderer3D& renderer = fixture.engine().getService<Renderer3D>();
    // clang-format off
    const auto countCulled = [&](float width, Material3D::ContourUnit unit) {
        Material3D changed = ink;
        changed.setOptions({.contourWidth = width, .contourUnit = unit});
        fixture.frames(2);
        EXPECT_EQ(fixture.engine().getError(), nullptr);
        return renderer.getStats().culled;
    };
    // clang-format on
    EXPECT_EQ(countCulled(0.0F, Material3D::ContourUnit::Meters), 1U);
    EXPECT_EQ(countCulled(0.04F, Material3D::ContourUnit::Meters), 1U);
    EXPECT_EQ(countCulled(0.06F, Material3D::ContourUnit::Meters), 0U);
    EXPECT_EQ(countCulled(0.1F, Material3D::ContourUnit::Points), 1U);
    EXPECT_EQ(countCulled(60.0F, Material3D::ContourUnit::Points), 0U);
    EXPECT_EQ(countCulled(0.0F, Material3D::ContourUnit::Meters), 1U);
}

TEST_F(Contour3DTest, DrawsTheContoursOfAFrameThatRepeatsWithoutAllocating) {
    Options options{.contourWidth = 0.02F};
    const Material3D ink = Material3D::create(options);
    for (int index = 0; index < 8; ++index) {
        static_cast<void>(world->add({.mesh = box, .materials = {ink}, .transform = placeAt(static_cast<float>(index) * 0.5F - 2.0F, index % 2 == 0 ? 1.0F : -1.0F)}));
    }

    renderEachFrame();
    fixture.frames(5);
    const test::AllocationTracker drawn;
    fixture.frames(10);
    const std::size_t contoured = drawn.getTotal();

    // clang-format off
    fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([](core::Engine&) {}));
    // clang-format on
    fixture.frames(5);
    const test::AllocationTracker empty;
    fixture.frames(10);
    EXPECT_EQ(contoured, empty.getTotal());
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

} // namespace haylen::graphics3d
