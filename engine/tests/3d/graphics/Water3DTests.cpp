#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/3d/graphics/Water3D.hpp"
#include "haylen/3d/physics/BackendRegistry3D.hpp"
#include "haylen/3d/physics/ForceField3D.hpp"
#include "haylen/3d/physics/Physics3DPlugin.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/GerstnerWaves3D.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Obb3D.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/WaveSpectrum3D.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::graphics3d {

// The water of a render world, which hands the surface shader of its material the waves of the physics, what pushes it and the boxes that keep it out.
class Water3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        ASSERT_TRUE(fixture.readShaders3D());
    }

    [[nodiscard]] Material3D makeMaterial(std::string_view surface) {
        Material3D::Options options;
        options.shader = fixture.engine().getService<Graphics3DPlugin>().getShaders().getSurface(surface);
        return Material3D::create(options);
    }

    [[nodiscard]] std::shared_ptr<Water3D> make(Water3D::Options options) {
        return fixture.engine().getService<Graphics3DPlugin>().createWater(std::move(options));
    }

    // Adds the water to the world, which writes its material as a view of the world does.
    [[nodiscard]] std::shared_ptr<Water3D> add(Water3D::Options options) {
        std::shared_ptr<Water3D> water = make(std::move(options));
        world.addPart(water);
        world.prepareParts();
        return water;
    }

    void drawNextFrame() {
        fixture.frames(1);
        world.prepareParts();
    }

    // Whether the three rows of a box take the point inside it, where it spans -1 to 1 on each axis.
    [[nodiscard]] static bool isInsideBox(const std::vector<float>& rows, std::size_t box, math::Vec3 point) {
        std::array<float, 3> place{};
        for (std::size_t axis = 0; axis < place.size(); ++axis) {
            const float* row = rows.data() + (box * 3 + axis) * 4;
            place[axis] = row[0] * point.x + row[1] * point.y + row[2] * point.z + row[3];
        }

        return std::max({std::abs(place[0]), std::abs(place[1]), std::abs(place[2])}) < 1.0F;
    }

    // The height that the shader gives the water at rest at a point of the grid, by the rows of its waves.
    [[nodiscard]] static float sumHeight(const Material3D& material, math::Vec2 rest) {
        const std::vector<float> header = material.get("water_count");
        const std::vector<float> rows = material.get("water_waves");
        float height = 0.0F;
        for (std::size_t wave = 0; wave < static_cast<std::size_t>(header[0]); ++wave) {
            const float* row = rows.data() + wave * 8;
            height += row[4] * std::sin(row[2] * (row[0] * rest.x + row[1] * rest.y) - row[3] * header[1] + row[6]);
        }

        return height;
    }

    test::EngineFixture fixture;
    RenderWorld3D world;
};

// What floats keeps on the water that shows: the shader sums the waves of the physics, those of a list and the long ones of a wind alike, at the time of the physics.
TEST_F(Water3DTest, DrawsTheHeightOfThePhysics) {
    const Material3D material = makeMaterial("water");
    const math::GerstnerWaves3D waves({{.direction = {3.0F, 4.0F}, .wavelength = 8.0F, .amplitude = 0.5F, .steepness = 0.6F, .phase = 0.25F}, {.direction = {-1.0F, 0.0F}, .wavelength = 20.0F, .amplitude = 1.0F, .steepness = 0.2F}});
    const std::shared_ptr<Water3D> water = add({.material = material, .waves = waves, .time = 2.5});
    EXPECT_NEAR(sumHeight(material, {1.0F, 2.0F}), waves.getDisplacement({1.0F, 2.0F}, 2.5F).y, 1e-5F);

    const math::WaveSpectrum3D sea({.windSpeed = 12.0F});
    water->setSpectrum(sea);
    drawNextFrame();
    EXPECT_NEAR(sumHeight(material, {1.0F, 2.0F}), sea.getWaves().getDisplacement({1.0F, 2.0F}, 2.5F).y, 1e-4F);
}

// A sea that ran for hours counts each step whole, so what floats stays on the water that a clock of the app shows.
TEST_F(Water3DTest, FloatsBodiesOnTheWaterThatShowsAfterHours) {
    static constexpr double kHours = 4.0 * 3600.0;
    static constexpr float kStep = 1.0F / 60.0F;
    static constexpr int kSteps = 600;

    const math::GerstnerWaves3D waves({{.direction = {3.0F, 4.0F}, .wavelength = 8.0F, .amplitude = 0.5F, .steepness = 0.0F, .phase = 0.25F}, {.direction = {-1.0F, 0.0F}, .wavelength = 20.0F, .amplitude = 1.0F, .steepness = 0.0F}});
    physics3d::PhysicsWorld3D physics({}, fixture.engine().getService<physics3d::Physics3DPlugin>().getBackends().getSelected());
    physics3d::ForceField3D sea(physics, {.kind = physics3d::ForceField3D::Kind::Buoyancy, .position = {0.0F, -5.0F, 0.0F}, .size = {60.0F, 10.0F, 60.0F}, .waves = waves});
    sea.setTime(kHours);
    for (int step = 0; step < kSteps; ++step) {
        physics.step(kStep);
    }

    const Material3D material = makeMaterial("water");
    static_cast<void>(add({.material = material, .waves = waves, .time = kHours + kSteps / 60.0}));
    EXPECT_NEAR(sumHeight(material, {1.0F, 2.0F}), sea.getSurface({1.0F, 0.0F, 2.0F}).point.y, 1e-3F);
}

// The motion vectors of the water take the time of the frame before, which the water of a time that stands still ends with.
TEST_F(Water3DTest, KeepsTheTimeOfTheFrameBeforeForItsMotion) {
    const Material3D material = makeMaterial("water");
    const std::shared_ptr<Water3D> water = add({.material = material, .waves = math::GerstnerWaves3D({{}}), .time = 2.0});
    water->setTime(2.5);
    drawNextFrame();
    EXPECT_FLOAT_EQ(material.get("water_count")[1], 2.5F);
    EXPECT_FLOAT_EQ(material.get("water_count")[2], 2.0F);

    // A second view of the same frame draws the same motion.
    world.prepareParts();
    EXPECT_FLOAT_EQ(material.get("water_count")[2], 2.0F);
    drawNextFrame();
    EXPECT_FLOAT_EQ(material.get("water_count")[2], 2.5F);
}

// The water of a world whose origin moved shows the waves, the ripples and the foam of the same places, and what pushes it and keeps it out stays where it stands.
TEST_F(Water3DTest, StaysInPlaceAsTheOriginMoves) {
    Material3D material = makeMaterial("water");
    material.set("water_surface", std::array{0.05F, 0.2F, 0.5F, 0.3F});
    const math::GerstnerWaves3D waves({{.direction = {3.0F, 4.0F}, .wavelength = 8.0F, .amplitude = 0.5F, .phase = 0.25F}});
    static_cast<void>(add({.material = material, .waves = waves, .time = 2.0, .pushers = {{.center = {4098.0F, 0.0F, -60.0F}}}, .exclusions = {{.center = {4100.0F, 0.0F, -62.0F}, .rotation = math::Quat::identity(), .halfExtents = {1.0F, 1.0F, 1.0F}}}}));
    world.setOrigin({4096.0, 0.0, -64.0});
    drawNextFrame();

    const math::Vec2 rest{3.25F, 1.5F};
    EXPECT_NEAR(sumHeight(material, rest), waves.getDisplacement({4099.25F, -62.5F}, 2.0F).y, 2e-3F);
    const std::vector<float> pushers = material.get("water_pushers");
    EXPECT_FLOAT_EQ(pushers[0], 2.0F);
    EXPECT_FLOAT_EQ(pushers[1], 4.0F);
    EXPECT_TRUE(isInsideBox(material.get("water_exclusions"), 0, {4.5F, 0.0F, 2.5F}));

    const std::vector<float> ripples = material.get("water_ripples");
    EXPECT_NEAR(std::cos(rest.x / 0.5F * 1.7F + ripples[0]), std::cos(4099.25 / 0.5 * static_cast<double>(1.7F)), 1e-4);

    const std::vector<float> cells = material.get("water_cells");
    const float place = rest.x / 0.5F * 5.3F + cells[6];
    const double distant = 4099.25 / 0.5 * static_cast<double>(5.3F);
    EXPECT_EQ(static_cast<double>(std::floor(place) + cells[4]), std::floor(distant));
    EXPECT_NEAR(place - std::floor(place), distant - std::floor(distant), 1e-3);
}

// The ripples and the foam of the water run on its own time, whatever the time of its world, and come as far after days as a clock without rounding says.
TEST_F(Water3DTest, MovesItsRipplesAndItsFoamByItsOwnTimeAfterDays) {
    static constexpr double kTime = 3.0 * 86400.0 + 100.25;
    static constexpr double kRun = kTime * static_cast<double>(0.3F) / 0.5;
    Material3D material = makeMaterial("water");
    material.set("water_surface", std::array{0.05F, 0.2F, 0.5F, 0.3F});
    world.setTime(7.0);
    static_cast<void>(add({.material = material, .time = kTime}));

    const float travel = material.get("water_time")[0] * 0.3F / 0.5F;
    EXPECT_NEAR(std::cos(travel + material.get("water_ripples")[0]), std::cos(kRun), 1e-3);

    const std::vector<float> cells = material.get("water_cells");
    const float place = -travel * 1.7F + cells[6];
    EXPECT_NEAR(static_cast<double>(place) + static_cast<double>(cells[4]), -kRun * 1.7, 1e-3);
}

// The pushers reach the water by their place on its plane, and the ones that a shorter list leaves out stop pushing.
TEST_F(Water3DTest, TakesThePushersOfTheLastList) {
    const Material3D material = makeMaterial("water");
    const std::shared_ptr<Water3D> water = add({.material = material, .pushers = {{.center = {1.0F, 5.0F, 2.0F}, .radius = 0.8F, .depth = 0.2F}, {}}});
    const std::vector<float> rows = material.get("water_pushers");
    EXPECT_EQ((std::vector<float>(rows.begin(), rows.begin() + 4)), (std::vector<float>{1.0F, 2.0F, 0.8F, 0.2F}));
    EXPECT_GT(rows[6], 0.0F);

    water->setPushers({{}});
    drawNextFrame();
    EXPECT_EQ(material.get("water_pushers")[6], 0.0F);
}

// Each box that keeps the water out cuts a point away exactly where it lies inside the box, however the box turns.
TEST_F(Water3DTest, CutsTheWaterAwayInsideItsBoxes) {
    const Material3D material = makeMaterial("water");
    const math::Quat turn = math::Quat::fromAxisAngle(math::Vec3::up(), math::Math::kPi * 0.5F);
    const std::shared_ptr<Water3D> water = add({.material = material, .exclusions = {{.center = {1.0F, 2.0F, 3.0F}, .rotation = math::Quat::identity(), .halfExtents = {0.5F, 1.0F, 2.0F}}, {.center = {-4.0F, 0.0F, 0.0F}, .rotation = turn, .halfExtents = {1.0F, 0.5F, 0.25F}}}});

    EXPECT_FLOAT_EQ(material.get("water_exclusion_count")[0], 2.0F);
    const std::vector<float> rows = material.get("water_exclusions");
    EXPECT_TRUE(isInsideBox(rows, 0, {1.4F, 2.9F, 1.1F}));
    EXPECT_FALSE(isInsideBox(rows, 0, {1.6F, 2.0F, 3.0F}));

    // The second box turns a quarter around up, so its long side runs along z of the world and its short side along x.
    EXPECT_TRUE(isInsideBox(rows, 1, {-4.0F, 0.0F, 0.9F}));
    EXPECT_FALSE(isInsideBox(rows, 1, {-4.9F, 0.0F, 0.0F}));

    water->setExclusions({});
    drawNextFrame();
    EXPECT_FLOAT_EQ(material.get("water_exclusion_count")[0], 0.0F);
}

TEST_F(Water3DTest, RefusesWhatItsShaderCannotDraw) {
    const Material3D material = makeMaterial("water");
    const math::Obb3D box{.center = {}, .rotation = math::Quat::identity(), .halfExtents = {1.0F, 1.0F, 1.0F}};
    math::Obb3D flat = box;
    flat.halfExtents.y = 0.0F;
    math::Obb3D lost = box;
    lost.center.x = std::numeric_limits<float>::quiet_NaN();
    const math::GerstnerWaves3D many(std::vector<math::GerstnerWaves3D::Wave>(Water3D::kMaxWaves + 1));
    const std::vector<std::pair<const char*, Water3D::Options>> cases{
        {"no material", {}}, {"another surface", {.material = makeMaterial("foliage")}}, {"too many waves", {.material = material, .waves = many}}, {"waves and a wind", {.material = material, .waves = math::GerstnerWaves3D({{}}), .spectrum = math::WaveSpectrum3D(math::WaveSpectrum3D::Options{})}}, {"a lost time", {.material = material, .time = std::numeric_limits<double>::infinity()}}, {"a lost origin", {.material = material, .origin = {std::numeric_limits<double>::quiet_NaN(), 0.0, 0.0}}}, {"too many pushers", {.material = material, .pushers = std::vector<Water3D::Pusher>(Water3D::kMaxPushers + 1)}}, {"a pusher without a size", {.material = material, .pushers = {{.radius = 0.0F}}}}, {"too many boxes", {.material = material, .exclusions = std::vector<math::Obb3D>(Water3D::kMaxExclusions + 1, box)}}, {"a flat box", {.material = material, .exclusions = {flat}}}, {"a lost box", {.material = material, .exclusions = {lost}}}, {"a size between two", {.material = material, .detailSize = 100}}, {"foam without life", {.material = material, .foamLife = 0.0F}},
    };
    for (const auto& [name, options] : cases) {
        EXPECT_THROW(static_cast<void>(make(options)), std::invalid_argument) << name;
    }
}

} // namespace haylen::graphics3d
