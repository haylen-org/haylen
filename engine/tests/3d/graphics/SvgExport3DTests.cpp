#include <gtest/gtest.h>

#include <cstdint>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/ClipPlanes3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/SvgExport3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/VectorFormats.hpp"
#include "haylen/graphics/VectorImage.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Plane3D.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::graphics3d {

// Draws a world into an SVG image and looks at the colors of the picture that the image shows.
class SvgExport3DTest : public ::testing::Test {
  protected:
    void add(const MeshData3D& data, const math::Color& color, math::Vec3 position, const math::Quat& rotation = math::Quat::identity()) {
        const Mesh3D mesh = Mesh3D::create(app.engine().getGraphics(), data, {.keepData = true});
        static_cast<void>(world.add({.mesh = mesh, .materials = {Material3D::create({.model = Material3D::Model::Unlit, .baseColor = color, .doubleSided = true})}, .transform = math::Mat4::compose(position, rotation, {1.0F, 1.0F, 1.0F})}));
    }

    [[nodiscard]] graphics::Image draw(const Camera3D& camera, const SvgExport3D& options) {
        std::optional<std::string> image;
        std::string failure;
        bool done = false;
        // clang-format off
        app.engine().getService<Graphics3DPlugin>().encodeSvg(app.engine(), world, camera, options, [&](core::Result<std::string> text) {
            if (text.isOk()) {
                image = std::move(text).getValue();
            } else {
                failure = text.getFailure().message;
            }
            done = true;
        }, lifetime.getLifetime());
        // clang-format on
        if (!app.frameUntil([&done] { return done; }) || !image) {
            throw std::runtime_error("The export drew no image. " + failure);
        }

        return graphics::VectorFormats().open(std::span(reinterpret_cast<const std::uint8_t*>(image->data()), image->size())).rasterize(1.0F);
    }

    static void expectColor(const graphics::Image& image, int x, int y, const math::Color& expected) {
        const math::Color color = image.getPixel(x, y);
        EXPECT_NEAR(color.r, expected.r, 0.02F) << "at " << x << ", " << y;
        EXPECT_NEAR(color.g, expected.g, 0.02F) << "at " << x << ", " << y;
        EXPECT_NEAR(color.b, expected.b, 0.02F) << "at " << x << ", " << y;
    }

    test::EngineFixture app;
    RenderWorld3D world;
    core::LifetimeSource lifetime;
};

// Two walls that pass through each other each cover the other where they stand nearer, a small box stands on a floor that runs under the camera, and only the edges of the box have lines.
TEST_F(SvgExport3DTest, DrawsWhatStandsNearerOverWhatStandsFarther) {
    constexpr math::Color kRed{1.0F, 0.0F, 0.0F, 1.0F};
    constexpr math::Color kGreen{0.0F, 1.0F, 0.0F, 1.0F};
    constexpr math::Color kBlue{0.0F, 0.0F, 1.0F, 1.0F};
    constexpr math::Color kLine{1.0F, 0.0F, 1.0F, 1.0F};
    constexpr math::Color kSky{0.0F, 0.0F, 0.0F, 1.0F};
    constexpr float kEighth = math::Math::kPi / 4.0F;
    add(Primitives3D::quad({.size = {2.0F, 2.0F}}), kRed, {}, math::Quat::fromAxisAngle(math::Vec3::up(), -kEighth));
    add(Primitives3D::quad({.size = {2.0F, 2.0F}}), kBlue, {}, math::Quat::fromAxisAngle(math::Vec3::up(), kEighth));
    add(Primitives3D::box({.size = {0.5F, 0.5F, 0.5F}}), math::Color::white(), {0.0F, -1.25F, 2.0F});
    add(Primitives3D::plane({.size = {100.0F, 100.0F}}), kGreen, {0.0F, -1.5F, 0.0F});

    for (const Camera3D::Projection projection : {Camera3D::Projection::Perspective, Camera3D::Projection::Orthographic}) {
        SCOPED_TRACE(core::EnumNames<Camera3D::Projection>::name(projection));
        const bool flat = projection == Camera3D::Projection::Orthographic;
        const Camera3D camera{.position = {0.0F, 0.0F, 5.0F}, .projection = projection, .orthographicSize = 4.0F};
        const graphics::Image plain = draw(camera, {.width = 200, .height = 200, .background = kSky, .edgeWidth = 0.0F});
        expectColor(plain, 119, 90, kRed);
        expectColor(plain, 81, 90, kBlue);
        expectColor(plain, 100, flat ? 163 : 178, math::Color::white());
        expectColor(plain, 100, 10, kSky);
        if (flat) {
            continue;
        }

        expectColor(plain, 20, 178, kGreen);
        const graphics::Image lined = draw(camera, {.width = 200, .height = 200, .background = kSky, .edgeWidth = 4.0F, .edgeColor = kLine});
        expectColor(lined, 84, 178, kLine);
        expectColor(lined, 100, 179, math::Color::white());
    }
}

// Clip planes cut the shapes of the image as they cut the surfaces of a view: a union leaves the quarter in front of both planes, and an intersection takes away only the quarter behind both.
TEST_F(SvgExport3DTest, CutsItsShapesByTheClipPlanes) {
    constexpr math::Color kRed{1.0F, 0.0F, 0.0F, 1.0F};
    constexpr math::Color kSky{0.0F, 0.0F, 0.0F, 1.0F};
    add(Primitives3D::quad({.size = {2.0F, 2.0F}}), kRed, {});
    Camera3D camera{.position = {0.0F, 0.0F, 5.0F}, .projection = Camera3D::Projection::Orthographic, .orthographicSize = 4.0F};
    camera.clipPlanes = {math::Plane3D{.normal = {1.0F, 0.0F, 0.0F}, .distance = 0.0F}, math::Plane3D{.normal = {0.0F, 1.0F, 0.0F}, .distance = 0.0F}};
    const SvgExport3D options{.width = 200, .height = 200, .background = kSky, .edgeWidth = 0.0F};
    const graphics::Image quarter = draw(camera, options);
    expectColor(quarter, 125, 75, kRed);
    expectColor(quarter, 75, 75, kSky);
    expectColor(quarter, 125, 125, kSky);

    camera.clipMode = ClipPlanes3D::Mode::Intersection;
    const graphics::Image rest = draw(camera, options);
    expectColor(rest, 75, 75, kRed);
    expectColor(rest, 125, 125, kRed);
    expectColor(rest, 75, 125, kSky);
}

} // namespace haylen::graphics3d
