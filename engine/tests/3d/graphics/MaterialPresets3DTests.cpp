#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <memory>
#include <stdexcept>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/MaterialPresets3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/3d/graphics/ShieldHits3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/io/Package.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::graphics3d {

// The ready materials of the engine, with the hits of a shield that its shader reads.
class MaterialPresets3DTest : public ::testing::Test {
  protected:
    using Preset = MaterialPresets3D::Preset;

    void SetUp() override {
        ASSERT_TRUE(fixture.readShaders3D());
    }

    [[nodiscard]] Material3D make(Preset preset) {
        return MaterialPresets3D::create(preset, fixture.engine().getService<Graphics3DPlugin>().getShaders());
    }

    test::EngineFixture fixture;
};

// The options, the values and the variants of each ready material fit its shader, so every one draws in a lit view with shadows as it comes.
TEST_F(MaterialPresets3DTest, DrawsEveryPresetInALitViewWithShadows) {
    const auto world = std::make_shared<RenderWorld3D>();
    const Mesh3D ball = Mesh3D::create(fixture.engine().getGraphics(), Primitives3D::sphere({}));
    for (const auto& [name, preset] : core::EnumNames<Preset>::kNames) {
        static_cast<void>(world->add({.mesh = ball, .materials = {make(preset)}}));
    }

    static_cast<void>(world->addLight({.direction = {0.3F, -1.0F, -0.2F}, .castsShadows = true}));
    Camera3D camera;
    camera.position = {0.0F, 0.0F, 5.0F};
    // clang-format off
    fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([&](core::Engine& engine) {
        engine.getService<Renderer3D>().render(world, camera);
    }));
    // clang-format on
    fixture.frames(3);
    EXPECT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    EXPECT_GE(fixture.engine().getService<Renderer3D>().getStats().drawCalls, core::EnumNames<Preset>::kNames.size());
}

// A material that only takes the water shader draws the water of the preset until it sets a value itself, also a zero, while a shader of an app with the same uniforms starts at zeros.
TEST_F(MaterialPresets3DTest, AShaderOfTheEngineStartsWithTheValuesOfItsPreset) {
    const Shaders3D& shaders = fixture.engine().getService<Graphics3DPlugin>().getShaders();
    const Material3D ready = make(Preset::Water);
    Material3D plain = Material3D::create({.shader = shaders.getSurface("water")});
    for (const std::string_view name : {"water_color", "water_foam", "water_surface", "water_transmission"}) {
        EXPECT_EQ(plain.get(name), ready.get(name)) << name;
    }

    EXPECT_TRUE(std::ranges::equal(plain.getUniformBytes(), ready.getUniformBytes()));

    const std::array<float, 4> none{};
    plain.set("water_foam", none);
    EXPECT_EQ(plain.get("water_foam"), std::vector<float>(4, 0.0F));
    EXPECT_FALSE(std::ranges::equal(plain.getUniformBytes(), ready.getUniformBytes()));

    const graphics::Shader own = graphics::Shader::open(fixture.engine().getPackage().openReader("haylen-shaders/water3d.shader"));
    EXPECT_EQ(Material3D::create({.shader = own}).get("water_foam"), std::vector<float>(4, 0.0F));
}

// A shield shows its last hits, so a hit past the most it shows takes the place of the oldest one.
TEST_F(MaterialPresets3DTest, AHitTakesThePlaceOfTheOldestOne) {
    Material3D shield = make(Preset::Shield);
    for (std::size_t hit = 0; hit <= ShieldHits3D::kMaxHits; ++hit) {
        ShieldHits3D::add(shield, {static_cast<float>(hit), 0.0F, 0.0F}, 1.0F + static_cast<float>(hit));
    }

    const std::vector<float> hits = shield.get("hit_points");
    EXPECT_EQ(hits[0], static_cast<float>(ShieldHits3D::kMaxHits));
    EXPECT_EQ(hits[3], 1.0F + static_cast<float>(ShieldHits3D::kMaxHits));
    EXPECT_EQ(hits[4], 1.0F);

    EXPECT_THROW(ShieldHits3D::add(shield, {}, 0.0F), std::invalid_argument);
    Material3D brick = make(Preset::Brick);
    EXPECT_THROW(ShieldHits3D::add(brick, {}, 1.0F), std::invalid_argument);
}

} // namespace haylen::graphics3d
