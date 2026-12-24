#include <gtest/gtest.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "gpu/support/GpuFixture.hpp"
#include "gpu/support/Renderer3DFixture.hpp"
#include "haylen/3d/graphics/LightInstance3D.hpp"
#include "haylen/3d/graphics/LightmapBake3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/MeshInstance3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/3d/lighting/Environment3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// Bakes lightmaps on the device of each graphics API while the engine runs, and compares their light with the one that the geometry of the scene gives.
class GpuLightmapBake3DTest : public test::Renderer3DFixture {
  protected:
    // One bake with the light that it ended with, or the reason why it did not.
    struct Baked {
        LightmapBake3D options;
        std::optional<LightmapBake3D::Result> result{};
        std::string error{};
    };

    void SetUp() override {
        Renderer3DFixture::SetUp();
        if (IsSkipped() || HasFatalFailure()) {
            return;
        }

        if (!fixture->engine().getService<Renderer3D>().canBakeLightmaps()) {
            GTEST_SKIP() << Renderer3D::kUnbakedLightmaps;
        }
    }

    [[nodiscard]] static Material3D makeMatte(math::Color albedo) {
        return Material3D::create({.baseColor = math::Color::fromLinear(albedo), .roughness = 1.0F, .specular = 0.0F});
    }

    MeshInstance3D add(const MeshData3D& data, const Material3D& material, math::Vec3 position = {}, std::uint32_t layers = 1, math::Quat rotation = math::Quat::identity()) {
        return world->add({.mesh = Mesh3D::create(fixture->engine().getGraphics(), data), .materials = {material}, .transform = placedAt(position, rotation), .layers = layers});
    }

    // A square floor of 4 meters whose lightmap runs along x to the right.
    MeshInstance3D addFloor() {
        MeshData3D data = Primitives3D::plane({.size = {4.0F, 4.0F}});
        data.uv1 = data.uv0;
        return add(data, makeMatte({0.5F, 0.5F, 0.5F, 1.0F}));
    }

    // Asks for every bake at once and plays frames until the last one ended.
    void bake(MeshInstance3D instance, std::vector<Baked>& bakes) {
        const core::LifetimeSource owner;
        std::size_t ended = 0;
        for (Baked& asked : bakes) {
            // clang-format off
            fixture->engine().getService<Renderer3D>().bakeLightmap(world, instance, asked.options, [&asked, &ended](const core::Result<LightmapBake3D::Result>& result) {
                if (result.isOk()) {
                    asked.result = result.getValue();
                } else {
                    asked.error = result.getFailure().message;
                }

                ++ended;
            }, {}, owner.getLifetime());
            // clang-format on
        }

        EXPECT_TRUE(fixture->frameUntil([&] { return ended == bakes.size(); }, std::chrono::minutes(2))) << "The lightmaps never ended.";
        for (const Baked& asked : bakes) {
            ASSERT_TRUE(asked.result) << asked.error;
            ASSERT_EQ(asked.result->texels.size(), static_cast<std::size_t>(asked.options.width) * static_cast<std::size_t>(asked.options.height) * 4);
        }
    }

    // The mean light of the columns of a lightmap.
    [[nodiscard]] static math::Vec3 getMean(const LightmapBake3D::Result& light, int first, int last) {
        math::Vec3 sum;
        for (int y = 0; y < light.height; ++y) {
            for (int x = first; x < last; ++x) {
                const std::size_t texel = (static_cast<std::size_t>(y) * static_cast<std::size_t>(light.width) + static_cast<std::size_t>(x)) * 4;
                sum = sum + math::Vec3{light.texels.at(texel), light.texels.at(texel + 1), light.texels.at(texel + 2)};
            }
        }

        return sum * (1.0F / static_cast<float>((last - first) * light.height));
    }
};

// The walls of a closed room take all the light of its lamp, `4 * pi` lumens, and what each bounce scatters, so walls of 24 square meters that scatter half of it hold twice the light that reaches them first. A lamp that lights in real time beside the lightmap leaves only what bounces there, and one that the bake leaves out nothing.
TEST_P(GpuLightmapBake3DTest, KeepsTheLightOfALampInAClosedRoom) {
    MeshData3D data = Primitives3D::box({.size = {2.0F, 2.0F, 2.0F}, .inward = true});
    data.uv1.resize(data.uv0.size());
    for (std::size_t vertex = 0; vertex < data.uv0.size(); ++vertex) {
        const std::size_t wall = vertex / 4;
        data.uv1[vertex] = {(data.uv0[vertex].x + static_cast<float>(wall % 3)) / 3.0F, (data.uv0[vertex].y + static_cast<float>(wall / 3)) / 2.0F};
    }

    const MeshInstance3D room = add(data, makeMatte({0.5F, 0.5F, 0.5F, 1.0F}));
    const LightInstance3D lamp = world->addLight({.type = lighting3d::Light3D::Type::Point, .position = {0.2F, 0.1F, -0.1F}, .range = 1000.0F, .castsShadows = true});
    std::vector<Baked> bakes{
        {.options = {.width = 24, .height = 16, .samples = 64, .bounces = 16, .realTime = {lamp}}},
        {.options = {.width = 24, .height = 32, .samples = 64, .bounces = 16}},
        {.options = {.width = 48, .height = 32, .samples = 64, .bounces = 16, .baked = {lamp}}},
    };
    ASSERT_NO_FATAL_FAILURE(bake(room, bakes));

    constexpr float kFirst = 4.0F * math::Math::kPi / 24.0F;
    EXPECT_EQ(getMean(*bakes[0].result, 0, 24).x, 0.0F);
    EXPECT_NEAR(getMean(*bakes[1].result, 0, 24).x, kFirst, kFirst * 0.03F);
    EXPECT_NEAR(getMean(*bakes[2].result, 0, 48).x, kFirst * 2.0F, kFirst * 0.06F);
}

// A box under the sun leaves its shadow in the lightmap of the floor, and one that moves later, in a layer that the bake does not take, leaves none.
TEST_P(GpuLightmapBake3DTest, HoldsTheShadowsOfTheLayersThatItTakes) {
    constexpr float kSun = 3.0F;
    const MeshInstance3D floor = addFloor();
    static_cast<void>(add(Primitives3D::box({.size = {2.0F, 0.2F, 6.0F}}), makeMatte(math::Color::black()), {1.0F, 1.0F, 0.0F}, 2));
    const LightInstance3D sun = world->addLight({.intensity = kSun, .castsShadows = true});
    std::vector<Baked> bakes{
        {.options = {.width = 32, .height = 32, .samples = 64, .baked = {sun}}},
        {.options = {.width = 32, .height = 32, .samples = 64, .layers = 1, .baked = {sun}}},
    };
    ASSERT_NO_FATAL_FAILURE(bake(floor, bakes));

    EXPECT_NEAR(getMean(*bakes[0].result, 0, 14).x, kSun, kSun * 0.01F);
    EXPECT_NEAR(getMean(*bakes[0].result, 18, 32).x, 0.0F, kSun * 0.01F);
    EXPECT_NEAR(getMean(*bakes[1].result, 0, 32).x, kSun, kSun * 0.01F);
}

// A pane over the floor whose texture cuts its left half away holds back the sun on the right alone, from the first sample on, also while the device never read a texture for its paths before.
TEST_P(GpuLightmapBake3DTest, LetsTheSunThroughTheHolesOfATexture) {
    constexpr float kSun = 3.0F;
    graphics::Image holes(2, 1, math::Color::white());
    holes.setPixel(0, 0, math::Color::transparent());
    const Material3D pane = Material3D::create({.baseColorTexture = fixture->engine().getGraphics().createTexture(holes, {.filter = graphics::Texture::Filter::Nearest}), .alphaMode = Material3D::AlphaMode::Mask, .doubleSided = true});
    static_cast<void>(add(Primitives3D::plane({.size = {4.0F, 4.0F}}), pane, {0.0F, 1.0F, 0.0F}));
    const LightInstance3D sun = world->addLight({.intensity = kSun, .castsShadows = true});
    std::vector<Baked> bakes{{.options = {.width = 32, .height = 32, .samples = 64, .bounces = 0, .baked = {sun}}}};
    ASSERT_NO_FATAL_FAILURE(bake(addFloor(), bakes));

    EXPECT_NEAR(getMean(*bakes.front().result, 0, 14).x, kSun, kSun * 0.01F);
    EXPECT_NEAR(getMean(*bakes.front().result, 18, 32).x, 0.0F, kSun * 0.01F);
}

// A floor under an open sky takes the light of all of it, in its colors.
TEST_P(GpuLightmapBake3DTest, TakesTheLightOfTheSky) {
    const math::Vec3 sky{0.8F, 0.4F, 0.2F};
    world->setEnvironment(lighting3d::Environment3D::create({.sky = lighting3d::Environment3D::Sky::Color, .color = math::Color::fromLinear({sky.x, sky.y, sky.z, 1.0F}), .resolution = 16}));
    std::vector<Baked> bakes{{.options = {.width = 32, .height = 32}}};
    ASSERT_NO_FATAL_FAILURE(bake(addFloor(), bakes));

    const math::Vec3 light = getMean(*bakes.front().result, 0, 32);
    EXPECT_NEAR(light.x, sky.x * math::Math::kPi, 0.05F);
    EXPECT_NEAR(light.y, sky.y * math::Math::kPi, 0.03F);
    EXPECT_NEAR(light.z, sky.z * math::Math::kPi, 0.02F);
}

// A wall of 6 meters that stands a meter beside the floor holds back the sky behind it, also where it turns its back, which no camera sees, to the floor. A point at a distance `d` from a long wall of the height `h` loses `(1 - d / sqrt(d * d + h * h)) / 2` of the light of an even sky.
TEST_P(GpuLightmapBake3DTest, KeepsTheSkyBehindTheBackOfAWall) {
    world->setEnvironment(lighting3d::Environment3D::create({.sky = lighting3d::Environment3D::Sky::Color, .color = math::Color::white(), .resolution = 16}));
    static_cast<void>(add(Primitives3D::plane({.size = {6.0F, 200.0F}}), makeMatte(math::Color::black()), {3.0F, 3.0F, 0.0F}, 1, math::Quat::between(math::Vec3::up(), math::Vec3::right())));
    std::vector<Baked> bakes{{.options = {.width = 32, .height = 32}}};
    ASSERT_NO_FATAL_FAILURE(bake(addFloor(), bakes));

    // The mean over the floor, whose points stand from 1 to 5 meters from the wall.
    constexpr float kOpen = 0.716F * math::Math::kPi;
    EXPECT_NEAR(getMean(*bakes.front().result, 0, 32).x, kOpen, kOpen * 0.02F);
}

INSTANTIATE_TEST_SUITE_P(Devices, GpuLightmapBake3DTest, ::testing::ValuesIn(test::GpuFixture::getTestedApis()), test::GpuFixture::nameApi);
GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(GpuLightmapBake3DTest);

} // namespace haylen::graphics3d
