#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "2d/physics/box2d/Backend2D.hpp"
#include "haylen/2d/graphics/DistanceField2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/lighting/LightFlicker2D.hpp"
#include "haylen/2d/particles/ImageShape2D.hpp"
#include "haylen/2d/particles/Module2DProvider.hpp"
#include "haylen/2d/particles/Modules2DClient.hpp"
#include "haylen/2d/particles/ParticleEffect2D.hpp"
#include "haylen/2d/particles/ParticleEmitter2D.hpp"
#include "haylen/2d/particles/ParticleSystem2D.hpp"
#include "haylen/2d/particles/Particles2DPlugin.hpp"
#include "haylen/2d/particles/Ribbon2D.hpp"
#include "haylen/2d/particles/Trail2D.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TextureAssetOptions.hpp"
#include "haylen/math/Rect2D.hpp"
#include "support/AllocationTracker.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"
#include "support/TestFiles.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::particles2d {

class Particles2DTest : public ::testing::Test {
  protected:
    // A module of a plugin that blows every particle to the right and ends the oldest one, through the views of the arrays of its emitter.
    class Wind final : public Module2DProvider {
      public:
        void update(const Module2DClient::Step& step) override {
            ++updates;
            const varn::dataview::DataView velocities = varn::dataview::DataView::share(step.velocities);
            const varn::dataview::DataView ages = varn::dataview::DataView::share(step.ages);
            const varn::dataview::DataView lifetimes = varn::dataview::DataView::share(step.lifetimes);
            const std::span<math::Vec2> velocity(reinterpret_cast<math::Vec2*>(velocities.data()), step.count);
            const std::span<float> age(reinterpret_cast<float*>(ages.data()), step.count);
            const std::span<const float> lifetime(reinterpret_cast<const float*>(lifetimes.data()), step.count);
            for (math::Vec2& value : velocity) {
                value.x = 50.0F;
            }

            if (step.count > 0) {
                age[0] = lifetime[0];
            }
        }

        int updates = 0;
    };

    // The result of a call of the contract, which is `HAYLEN_RESULT_OK` for a call that did not fail.
    [[nodiscard]] static HaylenResult resultOf(const std::function<void()>& call) {
        try {
            call();
        } catch (const core::ContractError& error) {
            return error.getResult();
        }

        return HAYLEN_RESULT_OK;
    }

    // The package of the app, whose effect files name the modules of plugins.
    [[nodiscard]] static std::map<std::string, std::string> getFiles() {
        const std::vector<std::uint8_t> png = test::TestFiles::pngImage(4, 4, 0xFFFFFFFFU);
        return {
            {"content/effects/windy.particles2d", R"({"texture": "spark.png", "modules": ["test.wind"], "subEmitters": [{"effect": "calm.particles2d", "trigger": "death"}]})"},
            {"content/effects/calm.particles2d", R"({"texture": "spark.png", "modules": ["test.wind"]})"},
            {"content/effects/lost.particles2d", R"({"texture": "spark.png", "modules": ["test.lost"]})"},
            {"content/effects/spark.png", std::string(png.begin(), png.end())},
        };
    }

    [[nodiscard]] graphics::Texture texture(int width = 4, int height = 4) {
        return fixture.engine().getGraphics().createTexture(graphics::Image(width, height, math::Color::white()));
    }

    // Draws the emitters in a world canvas, lit when an ambient light is given, and returns the statistics of the frame.
    graphics2d::Renderer2D::Stats drawFrame(const std::vector<const ParticleEmitter2D*>& emitters, std::optional<math::Color> ambient = std::nullopt) {
        // clang-format off
        fixture.engine().getService<core::SceneManager>().push(std::make_shared<test::DrawingScene>([&emitters, ambient](core::Engine& engine) {
            engine.getService<haylen::graphics2d::Renderer2D>().beginWorld(graphics2d::Camera2D{}, {.ambientLight = ambient});

            for (const ParticleEmitter2D* emitter : emitters) {
                emitter->draw(engine.getService<haylen::graphics2d::Renderer2D>());
            }
        }));
        // clang-format on
        fixture.frames(1);
        const graphics2d::Renderer2D::Stats stats = fixture.engine().getService<haylen::graphics2d::Renderer2D>().getStats();
        fixture.engine().getService<core::SceneManager>().pop();
        fixture.frames(1);
        return stats;
    }

    test::EngineFixture fixture{getFiles()};
    std::shared_ptr<physics2d::box2d::Backend2D> backend = std::make_shared<physics2d::box2d::Backend2D>();
};

TEST_F(Particles2DTest, EmitsMovesAndExpiresParticles) {
    ParticleEmitter2D emitter({.texture = texture(), .rate = 10.0F, .maxParticles = 5, .lifetime = {1.0F, 1.0F}, .speed = {10.0F, 10.0F}, .direction = 0.0F, .spread = 0.0F, .gravity = {0.0F, 20.0F}}, 7);
    emitter.position = {100.0F, 100.0F};
    emitter.update(0.25F);
    EXPECT_EQ(emitter.getCount(), 2U);
    emitter.update(0.25F);
    EXPECT_EQ(emitter.getCount(), 5U);
    emitter.update(1.0F);
    EXPECT_EQ(emitter.getCount(), 5U);
    EXPECT_TRUE(emitter.isAlive());

    emitter.emitting = false;
    emitter.update(1.5F);
    EXPECT_EQ(emitter.getCount(), 0U);
    EXPECT_FALSE(emitter.isAlive());

    emitter.burst(3);
    EXPECT_EQ(emitter.getCount(), 3U);
    EXPECT_EQ(emitter.getParticle(0).position, emitter.position);
    EXPECT_THROW(static_cast<void>(emitter.getParticle(3)), std::out_of_range);
    emitter.clear();
    EXPECT_EQ(emitter.getCount(), 0U);
    EXPECT_THROW(emitter.setConfig({}), std::invalid_argument);
}

TEST_F(Particles2DTest, DrawsEveryShapeAndColorRamp) {
    const graphics::Texture sheet = texture(16, 8);
    std::vector<std::unique_ptr<ParticleEmitter2D>> emitters;
    for (const EmitterConfig2D::Shape shape : {EmitterConfig2D::Shape::Point, EmitterConfig2D::Shape::Circle, EmitterConfig2D::Shape::Ring, EmitterConfig2D::Shape::Rectangle}) {
        const EmitterConfig2D config{.texture = sheet, .frames = {{0.0F, 0.0F, 8.0F, 8.0F}, {8.0F, 0.0F, 8.0F, 8.0F}}, .rate = 0.0F, .lifetime = {0.5F, 1.0F}, .startSize = {4.0F, 8.0F}, .endSize = {0.0F, 0.0F}, .spin = {-1.0F, 1.0F}, .colors = {math::Color::white(), math::Color{1.0F, 0.5F, 0.0F, 1.0F}, math::Color::transparent()}, .shape = shape, .shapeSize = {20.0F, 10.0F}, .localSpace = shape == EmitterConfig2D::Shape::Ring, .order = {.layer = 2, .blend = graphics::BlendMode::Type::Additive}};
        emitters.push_back(std::make_unique<ParticleEmitter2D>(config, 3));
        emitters.back()->burst(10);
        emitters.back()->update(0.3F);
    }

    const ParticleEmitter2D empty({.texture = sheet});
    std::vector<const ParticleEmitter2D*> drawn{&empty};
    for (const std::unique_ptr<ParticleEmitter2D>& emitter : emitters) {
        drawn.push_back(emitter.get());
    }

    EXPECT_EQ(drawFrame(drawn).sprites, 40U);

    EXPECT_EQ(core::EnumNames<EmitterConfig2D::Shape>::fromName("ring"), EmitterConfig2D::Shape::Ring);
    EXPECT_EQ(core::EnumNames<EmitterConfig2D::Shape>::fromName("rectangleEdge"), EmitterConfig2D::Shape::RectangleEdge);
    EXPECT_FALSE(core::EnumNames<EmitterConfig2D::Shape>::fromName("fan").has_value());
    EXPECT_EQ(core::EnumNames<EmitterConfig2D::Shape>::name(EmitterConfig2D::Shape::Rectangle), "rectangle");
    EXPECT_EQ(core::EnumNames<EmitterConfig2D::FrameMode>::name(EmitterConfig2D::FrameMode::LoopRandomStart), "loopRandomStart");
    EXPECT_THROW(ParticleEmitter2D({.texture = sheet, .lifetime = {0.0F, 1.0F}}), std::invalid_argument);
    EXPECT_THROW(ParticleEmitter2D({.texture = sheet, .colors = {}}), std::invalid_argument);
}

TEST_F(Particles2DTest, RunsEmissionCyclesWithBurstsAndLoops) {
    ParticleEmitter2D once({.texture = texture(), .rate = 0.0F, .bursts = {{.time = 0.5F, .count = {3, 3}}, {.time = 0.0F, .count = {5, 5}}}, .cycle = EmitterConfig2D::Cycle::Once, .duration = 1.0F, .lifetime = {10.0F, 10.0F}});
    once.update(0.1F);
    EXPECT_EQ(once.getCount(), 5U);
    once.update(0.5F);
    EXPECT_EQ(once.getCount(), 8U);
    EXPECT_TRUE(once.emitting);
    once.update(0.5F);
    EXPECT_FALSE(once.emitting);
    EXPECT_EQ(once.getCycleTime(), 1.0F);
    EXPECT_TRUE(once.isAlive());
    once.restart();
    EXPECT_EQ(once.getCount(), 0U);
    EXPECT_TRUE(once.emitting);
    EXPECT_EQ(once.getCycleTime(), 0.0F);

    // One long frame runs every cycle it spans, firing the bursts of each.
    ParticleEmitter2D looping({.texture = texture(), .rate = 0.0F, .bursts = {{.time = 0.0F, .count = {2, 2}}}, .cycle = EmitterConfig2D::Cycle::Loop, .duration = 1.0F, .lifetime = {10.0F, 10.0F}});
    looping.update(2.5F);
    EXPECT_EQ(looping.getCount(), 6U);
    EXPECT_DOUBLE_EQ(looping.getCycleTime(), 0.5);
    EXPECT_TRUE(looping.emitting);

    ParticleEmitter2D timed({.texture = texture(), .rate = 10.0F, .cycle = EmitterConfig2D::Cycle::Once, .duration = 0.5F, .lifetime = {10.0F, 10.0F}});
    timed.update(1.0F);
    EXPECT_EQ(timed.getCount(), 5U);
    EXPECT_FALSE(timed.emitting);

    EXPECT_THROW(ParticleEmitter2D({.texture = texture(), .cycle = EmitterConfig2D::Cycle::Loop, .duration = 0.0F}), std::invalid_argument);
    EXPECT_THROW(ParticleEmitter2D({.texture = texture(), .bursts = {{.time = 2.0F, .count = {1, 1}}}, .cycle = EmitterConfig2D::Cycle::Once, .duration = 1.0F}), std::invalid_argument);
    EXPECT_THROW(ParticleEmitter2D({.texture = texture(), .prewarm = -1.0F}), std::invalid_argument);
}

TEST_F(Particles2DTest, KeepsHugeRatesBurstsAndFramesWithinItsRoom) {
    // Spawning stops at `maxParticles` at once, however many particles a burst or a rate asks for.
    ParticleEmitter2D flood({.texture = texture(), .rate = 1.0e30F, .maxParticles = 5, .lifetime = {10.0F, 10.0F}});
    flood.update(0.1F);
    EXPECT_EQ(flood.getCount(), 5U);
    flood.clear();
    flood.burst(std::numeric_limits<std::size_t>::max());
    EXPECT_EQ(flood.getCount(), 5U);

    // A frame far longer than the loop counts its whole loops at once, bursts included.
    ParticleEmitter2D looping({.texture = texture(), .rate = 0.0F, .bursts = {{.time = 0.0F, .count = {1, 1}}}, .cycle = EmitterConfig2D::Cycle::Loop, .duration = 0.01F, .maxParticles = 1000, .lifetime = {1.0e7F, 1.0e7F}});
    looping.update(1.0e6F);
    EXPECT_EQ(looping.getCount(), 1000U);
    EXPECT_GE(looping.getCycleTime(), 0.0F);
    EXPECT_LE(looping.getCycleTime(), 0.01F);

    // Values that cannot end in a frame are rejected: infinite rates and durations, cycles shorter than a millisecond, prewarm times beyond a minute and more than a million particles.
    const float infinity = std::numeric_limits<float>::infinity();
    EXPECT_THROW(ParticleEmitter2D({.texture = texture(), .rate = infinity}), std::invalid_argument);
    EXPECT_THROW(ParticleEmitter2D({.texture = texture(), .duration = infinity}), std::invalid_argument);
    EXPECT_THROW(ParticleEmitter2D({.texture = texture(), .cycle = EmitterConfig2D::Cycle::Loop, .duration = 1.0e-10F}), std::invalid_argument);
    EXPECT_THROW(ParticleEmitter2D({.texture = texture(), .prewarm = 61.0F}), std::invalid_argument);
    EXPECT_THROW(ParticleEmitter2D({.texture = texture(), .maxParticles = 1000001}), std::invalid_argument);
    EXPECT_NO_THROW(ParticleEmitter2D({.texture = texture(), .cycle = EmitterConfig2D::Cycle::Loop, .duration = 0.001F, .prewarm = 60.0F}));
}

// The steps run on worker threads, where a direction that does not exist would end the app without its error screen, so the update refuses its cause first.
TEST_F(Particles2DTest, RefusesAStepOfNumbersThatAreNotFinite) {
    const float missing = std::numeric_limits<float>::quiet_NaN();
    const float infinity = std::numeric_limits<float>::infinity();
    ParticleEmitter2D emitter({.texture = texture(), .rate = 0.0F, .lifetime = {5.0F, 5.0F}, .radialAcceleration = {10.0F, 10.0F}}, 4);
    emitter.burst(8);
    for (const float seconds : {missing, infinity, -0.1F}) {
        EXPECT_THROW(emitter.update(seconds), std::invalid_argument);
    }

    emitter.position = {missing, 0.0F};
    EXPECT_THROW(emitter.update(0.1F), std::invalid_argument);
    emitter.position = {};
    emitter.scale = infinity;
    EXPECT_THROW(emitter.update(0.1F), std::invalid_argument);
    emitter.scale = 1.0F;
    emitter.rotation = missing;
    EXPECT_THROW(emitter.update(0.1F), std::invalid_argument);
    emitter.rotation = 0.0F;
    emitter.update(0.1F);
    EXPECT_EQ(emitter.getCount(), 8U);

    // Particles that a pull threw past the range of their numbers have no direction any more, and the emitter goes on until they end.
    const float strongest = std::numeric_limits<float>::max();
    ParticleEmitter2D thrown({.texture = texture(), .rate = 0.0F, .lifetime = {5.0F, 5.0F}, .gravity = {strongest, 0.0F}, .radialAcceleration = {10.0F, 10.0F}}, 4);
    thrown.burst(8);
    for (int step = 0; step < 4; ++step) {
        thrown.update(1.0F);
    }

    EXPECT_FALSE(thrown.getPositions().front().isFinite());
    thrown.update(2.0F);
    EXPECT_EQ(thrown.getCount(), 0U);
}

TEST_F(Particles2DTest, PrewarmsConesAndAcceleratesAroundTheEmitter) {
    // Prewarming waits for the first update, so it starts where the app placed the emitter.
    ParticleEmitter2D warm({.texture = texture(), .rate = 10.0F, .prewarm = 1.0F, .lifetime = {5.0F, 5.0F}, .speed = {0.0F, 0.0F}}, 1);
    EXPECT_EQ(warm.getCount(), 0U);
    warm.position = {300.0F, 200.0F};
    warm.update(0.0F);
    EXPECT_NEAR(static_cast<double>(warm.getCount()), 10.0, 1.0);
    EXPECT_EQ(warm.getPositions().front(), math::Vec2(300.0F, 200.0F));

    ParticleEmitter2D cone({.texture = texture(), .rate = 0.0F, .lifetime = {5.0F, 5.0F}, .speed = {10.0F, 10.0F}, .direction = 0.0F, .spread = 0.0F, .shape = EmitterConfig2D::Shape::Cone, .shapeSize = {8.0F, 0.0F}}, 2);
    cone.burst(20);

    for (const math::Vec2 point : cone.getPositions()) {
        EXPECT_GE(point.x, 0.0F);
        EXPECT_LE(point.x, 8.0F);
        EXPECT_NEAR(point.y, 0.0F, 1e-5F);
    }

    ParticleEmitter2D radial({.texture = texture(), .rate = 0.0F, .lifetime = {5.0F, 5.0F}, .speed = {0.0F, 0.0F}, .radialAcceleration = {100.0F, 100.0F}, .shape = EmitterConfig2D::Shape::Ring, .shapeSize = {10.0F, 0.0F}}, 3);
    radial.position = {50.0F, 50.0F};
    radial.burst(8);
    radial.update(0.1F);
    for (const math::Vec2 point : radial.getPositions()) {
        EXPECT_NEAR((point - radial.position).getLength(), 11.0F, 1e-3F);
    }

    // A particle right on the center has no way out of it, so the radial acceleration leaves it there instead of failing.
    ParticleEmitter2D centered({.texture = texture(), .rate = 0.0F, .lifetime = {5.0F, 5.0F}, .speed = {0.0F, 0.0F}, .radialAcceleration = {100.0F, 100.0F}, .tangentialAcceleration = {50.0F, 50.0F}}, 3);
    centered.burst(2);
    centered.update(0.1F);
    for (const math::Vec2 point : centered.getPositions()) {
        EXPECT_EQ(point, centered.position);
    }

    ParticleEmitter2D swirl({.texture = texture(), .rate = 0.0F, .lifetime = {5.0F, 5.0F}, .speed = {0.0F, 0.0F}, .tangentialAcceleration = {100.0F, 100.0F}, .shape = EmitterConfig2D::Shape::Ring, .shapeSize = {10.0F, 0.0F}, .localSpace = true}, 4);
    swirl.burst(1);
    const math::Vec2 before = swirl.getPositions().front();
    swirl.update(0.1F);
    const math::Vec2 after = swirl.getPositions().front();
    EXPECT_GT(before.x * after.y - before.y * after.x, 0.0F);
}

TEST_F(Particles2DTest, UpdatesLargeEmittersInParallel) {
    const EmitterConfig2D config{.texture = texture(), .rate = 0.0F, .maxParticles = 20000, .lifetime = {0.5F, 2.0F}, .gravity = {0.0F, 30.0F}, .radialAcceleration = {-20.0F, 20.0F}, .tangentialAcceleration = {5.0F, 15.0F}, .damping = 0.3F, .turbulence = {.strength = 40.0F}, .attractors = {{.position = {30.0F, 0.0F}, .strength = 50.0F, .radius = 60.0F, .killRadius = 2.0F}}, .collision = {.type = EmitterConfig2D::Collision::Type::Floor, .y = 30.0F}, .shape = EmitterConfig2D::Shape::Circle, .shapeSize = {40.0F, 0.0F}};
    ParticleEmitter2D serial(config, 9);
    ParticleEmitter2D parallel(config, 9);
    serial.burst(20000);
    parallel.burst(20000);

    for (int frame = 0; frame < 30; ++frame) {
        serial.update(1.0F / 30.0F);
        parallel.update(1.0F / 30.0F, fixture.engine().getJobs());
    }

    ASSERT_EQ(serial.getCount(), parallel.getCount());
    EXPECT_GT(serial.getCount(), 0U);
    EXPECT_LT(serial.getCount(), 20000U);
    EXPECT_TRUE(std::equal(serial.getPositions().begin(), serial.getPositions().end(), parallel.getPositions().begin()));
}

TEST_F(Particles2DTest, ColorsFollowTheirStopsStepsAndTints) {
    const math::Color red{1.0F, 0.0F, 0.0F, 1.0F};
    const math::Color green{0.0F, 1.0F, 0.0F, 1.0F};
    const math::Color blue{0.0F, 0.0F, 1.0F, 1.0F};
    ParticleEmitter2D stops({.texture = texture(), .rate = 0.0F, .lifetime = {1.0F, 1.0F}, .speed = {0.0F, 0.0F}, .colors = {red, green, blue}, .colorTimes = {0.0F, 0.2F, 1.0F}});
    stops.burst(1);
    stops.update(0.1F);
    EXPECT_NEAR(stops.getParticle(0).sprite.color.r, 0.5F, 1e-4F);
    stops.update(0.5F);
    EXPECT_NEAR(stops.getParticle(0).sprite.color.b, 0.5F, 1e-4F);

    ParticleEmitter2D steps({.texture = texture(), .rate = 0.0F, .lifetime = {1.0F, 1.0F}, .speed = {0.0F, 0.0F}, .colors = {red, green, blue}, .colorBlend = EmitterConfig2D::ColorBlend::Steps});
    steps.burst(1);
    steps.update(0.5F);
    EXPECT_EQ(steps.getParticle(0).sprite.color, green);
    steps.update(0.4F);
    EXPECT_EQ(steps.getParticle(0).sprite.color, blue);

    // Tints multiply the ramp, picked in turn, at random or by the moment of the cycle.
    ParticleEmitter2D cycle({.texture = texture(), .rate = 0.0F, .lifetime = {1.0F, 1.0F}, .tints = {red, blue}, .tintMode = EmitterConfig2D::TintMode::Cycle});
    cycle.burst(3);
    EXPECT_EQ(cycle.getParticle(0).sprite.color, red);
    EXPECT_EQ(cycle.getParticle(1).sprite.color, blue);
    EXPECT_EQ(cycle.getParticle(2).sprite.color, red);
    ParticleEmitter2D random({.texture = texture(), .rate = 0.0F, .lifetime = {1.0F, 1.0F}, .tints = {red, blue}}, 5);
    random.burst(40);
    const auto reds = std::count_if(random.getPositions().begin(), random.getPositions().end(), [&random, &red, index = std::size_t{0}](math::Vec2) mutable { return random.getParticle(index++).sprite.color == red; });
    EXPECT_GT(reds, 5);
    EXPECT_LT(reds, 35);
    ParticleEmitter2D timed({.texture = texture(), .rate = 10.0F, .cycle = EmitterConfig2D::Cycle::Once, .duration = 1.0F, .lifetime = {5.0F, 5.0F}, .tints = {red, green}, .tintMode = EmitterConfig2D::TintMode::CycleTime});
    timed.update(0.3F);
    timed.update(0.4F);
    EXPECT_EQ(timed.getParticle(0).sprite.color, red);
    EXPECT_EQ(timed.getParticle(timed.getCount() - 1).sprite.color, green);

    EXPECT_THROW(ParticleEmitter2D({.texture = texture(), .colors = {red, green}, .colorTimes = {0.0F}}), std::invalid_argument);
    EXPECT_THROW(ParticleEmitter2D({.texture = texture(), .colors = {red, green}, .colorTimes = {0.6F, 0.4F}}), std::invalid_argument);
}

TEST_F(Particles2DTest, SizesSpeedsAndSpinsFollowTheirCurves) {
    ParticleEmitter2D popping({.texture = texture(), .rate = 0.0F, .lifetime = {1.0F, 1.0F}, .speed = {0.0F, 0.0F}, .startSize = {0.0F, 0.0F}, .endSize = {10.0F, 10.0F}, .sizeCurve = math::EasingCurve::points({{0.0F, 0.0F}, {0.5F, 1.5F}, {1.0F, 1.0F}})});
    popping.burst(1);
    popping.update(0.5F);
    EXPECT_NEAR(popping.getParticle(0).sprite.size.x, 15.0F, 1e-3F);

    // A scale of the end size keeps the size of each particle in proportion to its own start size.
    ParticleEmitter2D constant({.texture = texture(), .rate = 0.0F, .lifetime = {1.0F, 1.0F}, .startSize = {4.0F, 20.0F}, .endSize = {100.0F, 100.0F}, .endSizeScale = math::FloatRange{1.0F, 1.0F}}, 8);
    constant.burst(10);
    std::vector<float> sizes;
    for (std::size_t index = 0; index < 10; ++index) {
        sizes.push_back(constant.getParticle(index).sprite.size.x);
    }

    constant.update(0.7F);
    for (std::size_t index = 0; index < 10; ++index) {
        EXPECT_FLOAT_EQ(constant.getParticle(index).sprite.size.x, sizes[index]);
    }

    // Speed and spin curves ease the speed and the spin down to nothing, so a step curve stops both at half the life.
    const math::EasingCurve halfway = math::EasingCurve::points({{0.0F, 0.0F}, {0.5F, 0.0F}, {0.5001F, 1.0F}, {1.0F, 1.0F}});
    ParticleEmitter2D stopping({.texture = texture(), .rate = 0.0F, .lifetime = {2.0F, 2.0F}, .speed = {100.0F, 100.0F}, .speedCurve = halfway, .direction = 0.0F, .spread = 0.0F, .stretch = 0.5F, .spin = {2.0F, 2.0F}, .spinCurve = halfway});
    stopping.burst(1);

    for (int step = 0; step < 11; ++step) {
        stopping.update(0.1F);
    }

    const ParticleEmitter2D::Particle stopped = stopping.getParticle(0);
    stopping.update(0.5F);
    EXPECT_NEAR(stopped.position.x, 100.0F, 1.0F);
    EXPECT_FLOAT_EQ(stopped.velocity.x, 0.0F);
    EXPECT_FLOAT_EQ(stopped.sprite.size.x, 16.0F);
    EXPECT_FLOAT_EQ(stopping.getParticle(0).position.x, stopped.position.x);
    EXPECT_FLOAT_EQ(stopping.getParticle(0).sprite.rotation, stopped.sprite.rotation);

    // A curve that eases out stops the particle early, and one that eases in keeps it going until late.
    // clang-format off
    const auto travel = [&](math::Easing::Type type) {
        ParticleEmitter2D puff({.texture = texture(), .rate = 0.0F, .lifetime = {2.0F, 2.0F}, .speed = {100.0F, 100.0F}, .speedCurve = math::EasingCurve(type), .direction = 0.0F, .spread = 0.0F});
        puff.burst(1);
        puff.update(0.1F);
        const float early = puff.getParticle(0).position.x;

        for (int step = 0; step < 18; ++step) {
            puff.update(0.1F);
        }

        return std::pair{early, puff.getParticle(0).position.x};
    };
    // clang-format on
    const auto [abruptEarly, abruptEnd] = travel(math::Easing::Type::ExpoOut);
    const auto [lateEarly, lateEnd] = travel(math::Easing::Type::QuadIn);
    EXPECT_GT(abruptEarly, 6.0F);
    EXPECT_LT(abruptEnd, 40.0F);
    EXPECT_GT(lateEarly, 9.5F);
    EXPECT_GT(lateEnd, 120.0F);
}

TEST_F(Particles2DTest, ParticlesTurnStretchAndSnap) {
    // Rotations start in their range and snap to quarter turns, and aligned particles follow their motion.
    ParticleEmitter2D stepped({.texture = texture(), .rate = 0.0F, .rotation = {0.3F, 1.2F}, .rotationStep = 1.5707964F}, 2);
    stepped.burst(20);

    for (std::size_t index = 0; index < 20; ++index) {
        const float rotation = stepped.getParticle(index).sprite.rotation;
        EXPECT_TRUE(std::fabs(rotation) < 1e-5F || std::fabs(rotation - 1.5707964F) < 1e-5F);
    }

    ParticleEmitter2D aligned({.texture = texture(), .rate = 0.0F, .speed = {100.0F, 100.0F}, .direction = 1.5707964F, .spread = 0.0F, .startSize = {10.0F, 10.0F}, .endSize = {10.0F, 10.0F}, .aspect = {2.0F, 2.0F}, .stretch = 0.1F, .alignToVelocity = true});
    aligned.burst(1);
    const graphics2d::SpriteInstance2D sprite = aligned.getParticle(0).sprite;
    EXPECT_NEAR(sprite.rotation, 1.5707964F, 1e-5F);
    EXPECT_NEAR(sprite.size.x, 30.0F, 1e-4F);
    EXPECT_NEAR(sprite.size.y, 10.0F, 1e-4F);

    // An aligned particle of a turned emitter points along its motion, also once it sticks to a wall.
    ParticleEmitter2D arrow({.texture = texture(), .rate = 0.0F, .lifetime = {10.0F, 10.0F}, .speed = {100.0F, 100.0F}, .direction = 0.0F, .spread = 0.0F, .collision = {.type = EmitterConfig2D::Collision::Type::Floor, .y = 20.0F, .result = EmitterConfig2D::Collision::Result::Stick}, .alignToVelocity = true});
    arrow.rotation = 1.0F;
    arrow.burst(1);
    EXPECT_NEAR(arrow.getParticle(0).sprite.rotation, 1.0F, 1e-5F);
    arrow.update(1.0F);
    ASSERT_TRUE(arrow.getParticle(0).velocity.isZero());
    EXPECT_NEAR(arrow.getParticle(0).sprite.rotation, 1.0F, 1e-5F);

    ParticleEmitter2D snapped({.texture = texture(), .rate = 0.0F, .speed = {0.0F, 0.0F}, .shape = EmitterConfig2D::Shape::Rectangle, .shapeSize = {50.0F, 50.0F}, .pixelSnap = 4.0F}, 3);
    snapped.burst(10);

    for (std::size_t index = 0; index < 10; ++index) {
        const math::Vec2 at = snapped.getParticle(index).sprite.position;
        EXPECT_FLOAT_EQ(std::fmod(std::fabs(at.x), 4.0F), 0.0F);
        EXPECT_FLOAT_EQ(std::fmod(std::fabs(at.y), 4.0F), 0.0F);
    }

    EXPECT_THROW(ParticleEmitter2D({.texture = texture(), .aspect = {0.0F, 1.0F}}), std::invalid_argument);
    EXPECT_THROW(ParticleEmitter2D({.texture = texture(), .pixelSnap = -1.0F}), std::invalid_argument);
}

// A tilted emitter draws its particles on a plane through the emitter, nearer to it by the cosine of the tilt along the height of the screen, while they move as before, and its sprites lie on the same plane.
TEST_F(Particles2DTest, TiltedEmittersLayTheirParticlesOnAPlane) {
    ParticleEmitter2D tilted({.texture = texture(), .rate = 0.0F, .lifetime = {2.0F, 2.0F}, .speed = {100.0F, 100.0F}, .direction = 0.7853982F, .spread = 0.0F, .tilt = math::Math::kPi / 3.0F, .localSpace = true});
    tilted.position = {100.0F, 200.0F};
    tilted.burst(1);
    tilted.update(0.5F);
    const ParticleEmitter2D::Particle particle = tilted.getParticle(0);
    EXPECT_NEAR(particle.position.x, 100.0F + 35.355F, 0.01F);
    EXPECT_NEAR(particle.position.y, 200.0F + 35.355F, 0.01F);
    EXPECT_NEAR(particle.sprite.position.x, particle.position.x, 0.01F);
    EXPECT_NEAR(particle.sprite.position.y, 200.0F + 17.678F, 0.01F);
    EXPECT_FLOAT_EQ(particle.sprite.tilt, math::Math::kPi / 3.0F);

    EXPECT_THROW(ParticleEmitter2D({.texture = texture(), .tilt = -0.1F}), std::invalid_argument);
    EXPECT_THROW(ParticleEmitter2D({.texture = texture(), .tilt = 1.6F}), std::invalid_argument);
}

TEST_F(Particles2DTest, FramesPlayInEveryMode) {
    const graphics::Texture sheet = texture(64, 32);
    ParticleEmitter2D grid({.texture = sheet, .frameGrid = {.columns = 4, .rows = 2, .count = 6}, .rate = 0.0F, .lifetime = {1.0F, 1.0F}});
    grid.burst(1);
    grid.update(0.5F);
    EXPECT_EQ(grid.getParticle(0).sprite.source, (math::Rect2D{48.0F, 0.0F, 16.0F, 16.0F}));
    grid.update(0.4F);
    EXPECT_EQ(grid.getParticle(0).sprite.source, (math::Rect2D{16.0F, 16.0F, 16.0F, 16.0F}));

    ParticleEmitter2D looping({.texture = sheet, .frameGrid = {.columns = 4, .rows = 1}, .frameMode = EmitterConfig2D::FrameMode::Loop, .frameRate = 10.0F, .rate = 0.0F, .lifetime = {5.0F, 5.0F}});
    looping.burst(1);
    looping.update(0.55F);
    EXPECT_EQ(looping.getParticle(0).sprite.source.x, 16.0F);

    // A random frame stays for the whole life, and random starts spread the particles over the frames.
    ParticleEmitter2D random({.texture = sheet, .frameGrid = {.columns = 4, .rows = 1}, .frameMode = EmitterConfig2D::FrameMode::Random, .rate = 0.0F, .lifetime = {5.0F, 5.0F}}, 4);
    random.burst(30);
    std::vector<float> first;
    for (std::size_t index = 0; index < 30; ++index) {
        first.push_back(random.getParticle(index).sprite.source.x);
    }

    random.update(1.0F);
    for (std::size_t index = 0; index < 30; ++index) {
        EXPECT_EQ(random.getParticle(index).sprite.source.x, first[index]);
    }

    EXPECT_GT(std::count(first.begin(), first.end(), 0.0F), 0);
    EXPECT_LT(std::count(first.begin(), first.end(), 0.0F), 30);

    EXPECT_THROW(ParticleEmitter2D({.texture = sheet, .frames = {{0.0F, 0.0F, 4.0F, 4.0F}}, .frameGrid = {.columns = 2, .rows = 1}}), std::invalid_argument);
    EXPECT_THROW(ParticleEmitter2D({.texture = sheet, .frameGrid = {.columns = 2, .rows = 1, .count = 3}}), std::invalid_argument);
    EXPECT_THROW(ParticleEmitter2D({.texture = sheet, .frameRate = 0.0F}), std::invalid_argument);
}

TEST_F(Particles2DTest, TurbulenceAndAttractorsMoveParticles) {
    ParticleEmitter2D calm({.texture = texture(), .rate = 0.0F, .lifetime = {5.0F, 5.0F}, .speed = {0.0F, 0.0F}, .shape = EmitterConfig2D::Shape::Rectangle, .shapeSize = {200.0F, 200.0F}}, 6);
    ParticleEmitter2D stirred({.texture = texture(), .rate = 0.0F, .lifetime = {5.0F, 5.0F}, .speed = {0.0F, 0.0F}, .turbulence = {.strength = 300.0F, .frequency = 0.02F}, .shape = EmitterConfig2D::Shape::Rectangle, .shapeSize = {200.0F, 200.0F}}, 6);
    calm.burst(20);
    stirred.burst(20);
    calm.update(0.5F);
    stirred.update(0.5F);
    float moved = 0.0F;
    for (std::size_t index = 0; index < 20; ++index) {
        moved += math::Vec2::distance(calm.getPositions()[index], stirred.getPositions()[index]);
    }

    EXPECT_GT(moved, 20.0F);

    // Attractors pull particles in and remove the ones that reach the kill radius, and the app can move them.
    ParticleEmitter2D pulled({.texture = texture(), .rate = 0.0F, .lifetime = {10.0F, 10.0F}, .speed = {0.0F, 0.0F}, .attractors = {{.position = {100.0F, 0.0F}, .strength = 2000.0F, .radius = 200.0F, .killRadius = 5.0F}}});
    pulled.burst(1);
    pulled.update(0.1F);
    EXPECT_GT(pulled.getPositions().front().x, 0.0F);

    for (int step = 0; step < 60 && pulled.getCount() > 0; ++step) {
        pulled.update(1.0F / 30.0F);
    }

    EXPECT_EQ(pulled.getCount(), 0U);

    ParticleEmitter2D world({.texture = texture(), .rate = 0.0F, .lifetime = {10.0F, 10.0F}, .speed = {0.0F, 0.0F}, .attractors = {{.strength = 1000.0F, .radius = 1000.0F, .space = EmitterConfig2D::Attractor::Space::World}}});
    world.position = {500.0F, 500.0F};
    world.setAttractor(0, {500.0F, 0.0F});
    world.burst(1);
    world.update(0.1F);
    EXPECT_LT(world.getPositions().front().y, 500.0F);
    EXPECT_FLOAT_EQ(world.getPositions().front().x, 500.0F);
    EXPECT_THROW(world.setAttractor(1, {}), std::out_of_range);

    // An attractor without a kill radius keeps the particles that are born on it.
    ParticleEmitter2D still({.texture = texture(), .rate = 0.0F, .lifetime = {10.0F, 10.0F}, .speed = {0.0F, 0.0F}, .attractors = {{.strength = 1000.0F, .radius = 100.0F}}});
    still.burst(1);
    still.update(0.1F);
    ASSERT_EQ(still.getCount(), 1U);
    EXPECT_EQ(still.getPositions().front(), math::Vec2{});
}

TEST_F(Particles2DTest, ParticlesCollideWithFloorsBoundsAndWorlds) {
    using Collision = EmitterConfig2D::Collision;
    ParticleEmitter2D bouncing({.texture = texture(), .rate = 0.0F, .lifetime = {10.0F, 10.0F}, .speed = {200.0F, 200.0F}, .direction = 1.5707964F, .spread = 0.0F, .collision = {.type = Collision::Type::Floor, .y = 10.0F, .bounce = 0.5F}});
    bouncing.burst(1);
    bouncing.update(0.1F);

    // A particle of 16 units rests on its edge, 8 units above the floor.
    EXPECT_FLOAT_EQ(bouncing.getPositions().front().y, 2.0F);
    EXPECT_NEAR(bouncing.getParticle(0).velocity.y, -100.0F, 1e-3F);

    ParticleEmitter2D sticking({.texture = texture(), .rate = 0.0F, .lifetime = {10.0F, 10.0F}, .speed = {200.0F, 200.0F}, .direction = 1.5707964F, .spread = 0.0F, .gravity = {0.0F, 500.0F}, .collision = {.type = Collision::Type::Floor, .y = 10.0F, .result = Collision::Result::Stick}});
    sticking.burst(1);
    sticking.update(0.1F);
    sticking.update(0.5F);
    EXPECT_FLOAT_EQ(sticking.getPositions().front().y, 2.0F);
    EXPECT_TRUE(sticking.getParticle(0).velocity.isZero());

    ParticleEmitter2D dying({.texture = texture(), .rate = 0.0F, .lifetime = {10.0F, 10.0F}, .speed = {200.0F, 200.0F}, .direction = 0.0F, .spread = 0.0F, .collision = {.type = Collision::Type::Bounds, .area = {-50.0F, -50.0F, 100.0F, 100.0F}, .result = Collision::Result::Die}});
    dying.burst(1);
    dying.update(0.2F);
    dying.update(0.2F);
    EXPECT_EQ(dying.getCount(), 0U);

    // A slow particle that bounces comes to rest on the floor and slides on, while one that sticks stops and one that dies is gone.
    // clang-format off
    const auto land = [&](Collision::Result result) {
        ParticleEmitter2D snow({.texture = texture(), .rate = 0.0F, .lifetime = {60.0F, 60.0F}, .speed = {20.0F, 20.0F}, .direction = 0.7853982F, .spread = 0.0F, .collision = {.type = Collision::Type::Floor, .y = 10.0F, .result = result}});
        snow.burst(1);
        snow.update(0.5F);
        snow.update(0.5F);
        return snow.getCount() == 0 ? math::Vec2{-1.0F, -1.0F} : snow.getParticle(0).velocity;
    };
    // clang-format on
    EXPECT_NEAR(land(Collision::Result::Bounce).x, 14.142F, 1e-2F);
    EXPECT_TRUE(land(Collision::Result::Stick).isZero());
    EXPECT_EQ(land(Collision::Result::Die), (math::Vec2{-1.0F, -1.0F}));

    // World collision casts each move through the shapes of a physics world.
    auto world = std::make_shared<physics2d::PhysicsWorld2D>(physics2d::WorldSettings2D{}, backend);
    static_cast<void>(world->addBody({.type = physics2d::Body2D::Type::Static, .shape = physics2d::CollisionShape2D::make(physics2d::CollisionShape2D::Box{{20.0F, 400.0F}}), .position = {100.0F, 0.0F}}));
    ParticleEmitter2D hitting({.texture = texture(), .rate = 0.0F, .lifetime = {10.0F, 10.0F}, .speed = {400.0F, 400.0F}, .direction = 0.0F, .spread = 0.0F, .collision = {.type = Collision::Type::World, .bounce = 1.0F}});
    hitting.setCollisionWorld(world);
    hitting.burst(1);

    for (int step = 0; step < 10; ++step) {
        hitting.update(0.05F);
    }

    EXPECT_LT(hitting.getPositions().front().x, 90.0F);
    EXPECT_LT(hitting.getParticle(0).velocity.x, 0.0F);

    // A particle that leaves the bounds comes back past the wall between their sides.
    ParticleEmitter2D wrapping({.texture = texture(), .rate = 0.0F, .lifetime = {10.0F, 10.0F}, .speed = {400.0F, 400.0F}, .direction = 3.1415927F, .spread = 0.0F, .collision = {.type = Collision::Type::World}, .bounds = math::Rect2D{-50.0F, -50.0F, 250.0F, 100.0F}, .boundsMode = EmitterConfig2D::BoundsMode::Wrap});
    wrapping.setCollisionWorld(world);
    wrapping.burst(1);
    for (int step = 0; step < 3; ++step) {
        wrapping.update(0.05F);
    }

    EXPECT_NEAR(wrapping.getPositions().front().x, 190.0F, 0.01F);
    wrapping.setCollisionWorld(nullptr);
    const std::weak_ptr<physics2d::PhysicsWorld2D> held = world;
    world.reset();
    EXPECT_FALSE(held.expired());
    hitting.setCollisionWorld(nullptr);
    EXPECT_TRUE(held.expired());

    EXPECT_THROW(ParticleEmitter2D({.texture = texture(), .collision = {.type = Collision::Type::Bounds}}), std::invalid_argument);
    EXPECT_THROW(ParticleEmitter2D({.texture = texture(), .collision = {.friction = 2.0F}}), std::invalid_argument);
    EXPECT_THROW(ParticleEmitter2D({.texture = texture(), .collision = {.sizeScale = -1.0F}}), std::invalid_argument);
}

TEST_F(Particles2DTest, ParticlesTouchSurfacesAtTheShareOfTheirSize) {
    using Collision = EmitterConfig2D::Collision;
    // clang-format off
    const auto rest = [this](Collision collision, float direction, std::shared_ptr<physics2d::PhysicsWorld2D> world) {
        ParticleEmitter2D emitter({.texture = texture(), .rate = 0.0F, .lifetime = {10.0F, 10.0F}, .speed = {300.0F, 300.0F}, .direction = direction, .spread = 0.0F, .collision = collision, .startSize = {20.0F, 20.0F}, .endSize = {20.0F, 20.0F}});
        emitter.setCollisionWorld(std::move(world));
        emitter.burst(1);

        for (int step = 0; step < 20; ++step) {
            emitter.update(0.05F);
        }

        return emitter.getPositions().front();
    };
    // clang-format on

    // A particle of 20 units stops 10 units from what it hits, half of that with a scale of 0.5, and at its center with a scale of 0.
    const float down = 1.5707964F;
    EXPECT_FLOAT_EQ(rest({.type = Collision::Type::Floor, .y = 50.0F, .result = Collision::Result::Stick}, down, nullptr).y, 40.0F);
    EXPECT_FLOAT_EQ(rest({.type = Collision::Type::Floor, .y = 50.0F, .result = Collision::Result::Stick, .sizeScale = 0.5F}, down, nullptr).y, 45.0F);
    EXPECT_FLOAT_EQ(rest({.type = Collision::Type::Floor, .y = 50.0F, .result = Collision::Result::Stick, .sizeScale = 0.0F}, down, nullptr).y, 50.0F);
    EXPECT_FLOAT_EQ(rest({.type = Collision::Type::Bounds, .area = {-50.0F, -50.0F, 100.0F, 100.0F}, .result = Collision::Result::Stick}, 0.0F, nullptr).x, 40.0F);

    auto world = std::make_shared<physics2d::PhysicsWorld2D>(physics2d::WorldSettings2D{}, backend);
    static_cast<void>(world->addBody({.type = physics2d::Body2D::Type::Static, .shape = physics2d::CollisionShape2D::make(physics2d::CollisionShape2D::Box{{20.0F, 400.0F}}), .position = {100.0F, 0.0F}}));
    EXPECT_NEAR(rest({.type = Collision::Type::World, .result = Collision::Result::Stick}, 0.0F, world).x, 80.0F, 0.05F);
}

// A particle that ends a step nearer to a shape of a distance field than its edge, or inside it, moves out along the field until it touches the shape.
TEST_F(Particles2DTest, ParticlesCollideWithTheShapesOfADistanceField) {
    using Collision = EmitterConfig2D::Collision;
    auto field = std::make_shared<graphics2d::DistanceField2D>(graphics2d::DistanceField2D::Options{.area = {0.0F, -50.0F, 200.0F, 100.0F}, .columns = 200, .rows = 100});
    const std::array boxes{math::Rect2D{100.0F, -200.0F, 20.0F, 400.0F}};
    field->build({.boxes = boxes});

    ParticleEmitter2D emitter({.texture = texture(), .rate = 0.0F, .lifetime = {10.0F, 10.0F}, .speed = {300.0F, 300.0F}, .direction = 0.0F, .spread = 0.0F, .collision = {.type = Collision::Type::Field, .result = Collision::Result::Stick}, .startSize = {20.0F, 20.0F}, .endSize = {20.0F, 20.0F}});
    emitter.setCollisionField(field);
    emitter.burst(1);

    // Each step moves the particle 15 units, so it ends one step inside the box and leaves it against the near side.
    for (int step = 0; step < 20; ++step) {
        emitter.update(0.05F);
    }

    EXPECT_NEAR(emitter.getPositions().front().x, 90.0F, 0.05F);
    EXPECT_TRUE(emitter.getParticle(0).velocity.isZero());
}

TEST_F(Particles2DTest, ParticlesOfTheRateSpreadTheirBirthsOverTheStep) {
    ParticleEmitter2D stream({.texture = texture(), .rate = 100.0F, .lifetime = {10.0F, 10.0F}, .speed = {100.0F, 100.0F}, .direction = 0.0F, .spread = 0.0F});
    stream.update(0.1F);
    ASSERT_EQ(stream.getCount(), 10U);

    // Each particle moves for the part of the step it lived, so a long step leaves an evenly spaced stream that ends at the emitter.
    for (std::size_t index = 0; index < 10; ++index) {
        const float lived = 0.1F * static_cast<float>(9 - index) / 10.0F;
        EXPECT_NEAR(stream.getParticle(index).position.x, lived * 100.0F, 1e-3F);
        EXPECT_NEAR(stream.getParticle(index).age, lived, 1e-5F);
    }
}

TEST_F(Particles2DTest, BoundsKillOrWrapParticles) {
    ParticleEmitter2D killing({.texture = texture(), .rate = 0.0F, .lifetime = {10.0F, 10.0F}, .speed = {100.0F, 100.0F}, .direction = 0.0F, .spread = 0.0F, .bounds = math::Rect2D{-50.0F, -50.0F, 100.0F, 100.0F}});
    killing.burst(1);
    killing.update(0.4F);
    EXPECT_EQ(killing.getCount(), 1U);
    killing.update(0.2F);
    EXPECT_EQ(killing.getCount(), 0U);

    ParticleEmitter2D wrapping({.texture = texture(), .rate = 0.0F, .lifetime = {10.0F, 10.0F}, .speed = {100.0F, 100.0F}, .direction = 0.0F, .spread = 0.0F, .bounds = math::Rect2D{-50.0F, -50.0F, 100.0F, 100.0F}, .boundsMode = EmitterConfig2D::BoundsMode::Wrap, .particleOrder = EmitterConfig2D::ParticleOrder::NewestFirst});
    wrapping.burst(1);
    wrapping.update(0.6F);
    EXPECT_NEAR(wrapping.getPositions().front().x, -40.0F, 1e-3F);
    EXPECT_EQ(drawFrame({&wrapping}).sprites, 1U);
    EXPECT_THROW(ParticleEmitter2D({.texture = texture(), .bounds = math::Rect2D{0.0F, 0.0F, 0.0F, 10.0F}}), std::invalid_argument);
}

TEST_F(Particles2DTest, ShapesAndDirectionModesPlaceParticles) {
    using Shape = EmitterConfig2D::Shape;
    ParticleEmitter2D ellipse({.texture = texture(), .rate = 0.0F, .shape = Shape::Ellipse, .shapeSize = {40.0F, 10.0F}}, 1);
    ellipse.burst(50);

    for (const math::Vec2 point : ellipse.getPositions()) {
        EXPECT_LE((point.x / 40.0F) * (point.x / 40.0F) + (point.y / 10.0F) * (point.y / 10.0F), 1.0001F);
    }

    ParticleEmitter2D edge({.texture = texture(), .rate = 0.0F, .shape = Shape::RectangleEdge, .shapeSize = {30.0F, 20.0F}}, 2);
    edge.burst(50);

    for (const math::Vec2 point : edge.getPositions()) {
        EXPECT_TRUE(std::fabs(std::fabs(point.x) - 30.0F) < 1e-3F || std::fabs(std::fabs(point.y) - 20.0F) < 1e-3F);
    }

    // Arcs stay inside their angles, and outward particles leave away from the center.
    ParticleEmitter2D arc({.texture = texture(), .rate = 0.0F, .speed = {10.0F, 10.0F}, .directionMode = EmitterConfig2D::DirectionMode::Outward, .spread = 0.0F, .shape = Shape::Arc, .shapeSize = {50.0F, 0.0F}, .shapeArc = {0.0F, 1.0F}}, 3);
    arc.burst(30);

    for (std::size_t index = 0; index < 30; ++index) {
        const ParticleEmitter2D::Particle particle = arc.getParticle(index);
        EXPECT_NEAR(particle.position.getLength(), 50.0F, 1e-3F);
        EXPECT_GE(particle.position.getAngle(), -1e-4F);
        EXPECT_LE(particle.position.getAngle(), 1.0001F);
        EXPECT_NEAR(math::Vec2::dot(particle.velocity.getNormalized(), particle.position.getNormalized()), 1.0F, 1e-4F);
    }

    ParticleEmitter2D inward({.texture = texture(), .rate = 0.0F, .speed = {10.0F, 10.0F}, .directionMode = EmitterConfig2D::DirectionMode::Inward, .spread = 0.0F, .shape = Shape::Ring, .shapeSize = {50.0F, 0.0F}}, 4);
    ParticleEmitter2D tangent({.texture = texture(), .rate = 0.0F, .speed = {10.0F, 10.0F}, .directionMode = EmitterConfig2D::DirectionMode::Tangent, .spread = 0.0F, .shape = Shape::Ring, .shapeSize = {50.0F, 0.0F}}, 4);
    inward.burst(1);
    tangent.burst(1);
    EXPECT_NEAR(math::Vec2::dot(inward.getParticle(0).velocity.getNormalized(), inward.getParticle(0).position.getNormalized()), -1.0F, 1e-4F);
    EXPECT_NEAR(math::Vec2::dot(tangent.getParticle(0).velocity.getNormalized(), tangent.getParticle(0).position.getNormalized()), 0.0F, 1e-4F);

    // Polygons spawn inside their outline and polylines along it, and the app can replace their points.
    ParticleEmitter2D polygon({.texture = texture(), .rate = 0.0F, .shape = Shape::Polygon, .shapePoints = {{0.0F, 0.0F}, {100.0F, 0.0F}, {0.0F, 100.0F}}}, 5);
    polygon.burst(50);

    for (const math::Vec2 point : polygon.getPositions()) {
        EXPECT_GE(point.x, -1e-3F);
        EXPECT_GE(point.y, -1e-3F);
        EXPECT_LE(point.x + point.y, 100.001F);
    }

    ParticleEmitter2D polyline({.texture = texture(), .rate = 0.0F, .shape = Shape::Polyline, .shapePoints = {{0.0F, 0.0F}, {100.0F, 0.0F}}}, 6);
    polyline.setShapePoints({{0.0F, 10.0F}, {0.0F, 60.0F}});
    polyline.burst(20);

    for (const math::Vec2 point : polyline.getPositions()) {
        EXPECT_NEAR(point.x, 0.0F, 1e-4F);
        EXPECT_GE(point.y, 10.0F - 1e-3F);
        EXPECT_LE(point.y, 60.0F + 1e-3F);
    }

    // A segment of no length has no side, so its particles start on its point.
    ParticleEmitter2D repeated({.texture = texture(), .rate = 0.0F, .shape = Shape::Polyline, .shapePoints = {{5.0F, 5.0F}, {5.0F, 5.0F}}, .shapeThickness = 8.0F}, 7);
    repeated.burst(10);
    for (const math::Vec2 point : repeated.getPositions()) {
        EXPECT_EQ(point, (math::Vec2{5.0F, 5.0F}));
    }

    // The shape angle and the emitter rotation turn the spawn area, and the scale grows it.
    ParticleEmitter2D turned({.texture = texture(), .rate = 0.0F, .shape = Shape::Rectangle, .shapeSize = {50.0F, 0.0F}, .shapeAngle = 1.5707964F}, 7);
    turned.scale = 2.0F;
    turned.burst(20);

    for (const math::Vec2 point : turned.getPositions()) {
        EXPECT_NEAR(point.x, 0.0F, 1e-3F);
        EXPECT_LE(std::fabs(point.y), 100.001F);
    }

    EXPECT_THROW(ParticleEmitter2D({.texture = texture(), .shape = Shape::Polygon, .shapePoints = {{0.0F, 0.0F}, {1.0F, 0.0F}}}), std::invalid_argument);
    EXPECT_THROW(ParticleEmitter2D({.texture = texture(), .shape = Shape::Polygon, .shapePoints = {{0.0F, 0.0F}, {1.0F, 0.0F}, {2.0F, 0.0F}}}), std::invalid_argument);
    // A bow tie crosses itself into two halves that wind both ways, so it encloses no area, while a triangle with a repeated point still spawns in its area.
    EXPECT_THROW(polygon.setShapePoints({{0.0F, 0.0F}, {2.0F, 2.0F}, {2.0F, 0.0F}, {0.0F, 2.0F}}), std::invalid_argument);
    EXPECT_NO_THROW(ParticleEmitter2D({.texture = texture(), .shape = Shape::Polygon, .shapePoints = {{4.0F, 0.0F}, {2.0F, 0.0F}, {3.0F, 3.0F}, {3.0F, 3.0F}}}));
    EXPECT_THROW(polyline.setShapePoints({{0.0F, 0.0F}}), std::invalid_argument);
    EXPECT_THROW(ParticleEmitter2D({.texture = texture(), .shape = Shape::Image}), std::invalid_argument);
}

TEST_F(Particles2DTest, ImageShapesSpawnOnVisiblePixelsInTheirColors) {
    graphics::Image image(4, 2);
    image.setPixel(0, 0, math::Color{1.0F, 0.0F, 0.0F, 1.0F});
    image.setPixel(3, 1, math::Color{0.0F, 0.0F, 1.0F, 1.0F});
    image.setPixel(1, 1, math::Color{0.0F, 1.0F, 0.0F, 0.2F});
    const auto shape = std::make_shared<ImageShape2D>(image, ImageShape2D::Options{});
    ASSERT_EQ(shape->getPoints().size(), 2U);
    EXPECT_EQ(shape->getPoints().front(), math::Vec2(-1.5F, -0.5F));
    EXPECT_EQ(shape->getSize(), math::Vec2(4.0F, 2.0F));
    EXPECT_EQ(ImageShape2D(image, {.source = {2.0F, 0.0F, 2.0F, 2.0F}}).getPoints().size(), 1U);
    EXPECT_EQ(ImageShape2D(image, {.alphaThreshold = 0.1F}).getPoints().size(), 3U);
    EXPECT_THROW(ImageShape2D(image, {.source = {2.0F, 0.0F, 4.0F, 2.0F}}), std::invalid_argument);
    EXPECT_THROW(ImageShape2D(graphics::Image(2, 2), {}), std::invalid_argument);

    ParticleEmitter2D burning({.texture = texture(), .rate = 0.0F, .speed = {0.0F, 0.0F}, .shape = EmitterConfig2D::Shape::Image, .shapeSize = {40.0F, 20.0F}, .shapeImage = shape, .colorFromImage = true}, 3);
    burning.burst(20);

    for (std::size_t index = 0; index < 20; ++index) {
        const ParticleEmitter2D::Particle particle = burning.getParticle(index);
        const bool left = particle.position.x < 0.0F;
        EXPECT_EQ(particle.sprite.color, left ? math::Color(1.0F, 0.0F, 0.0F, 1.0F) : math::Color(0.0F, 0.0F, 1.0F, 1.0F));
        EXPECT_NEAR(std::fabs(particle.position.x), 15.0F, 5.0001F);
    }
}

TEST_F(Particles2DTest, MovingEmittersInheritVelocityAndEmitOverDistance) {
    ParticleEmitter2D exhaust({.texture = texture(), .rate = 0.0F, .lifetime = {10.0F, 10.0F}, .speed = {0.0F, 0.0F}, .inheritVelocity = 0.5F});
    exhaust.update(0.1F);
    exhaust.position = {10.0F, 0.0F};
    exhaust.update(0.1F);
    exhaust.burst(1);
    EXPECT_NEAR(exhaust.getParticle(0).velocity.x, 50.0F, 1e-3F);

    // Distance emission spreads its particles along the move, so a fast trail leaves no gaps.
    ParticleEmitter2D trail({.texture = texture(), .rate = 0.0F, .rateOverDistance = 0.1F, .maxParticles = 100, .lifetime = {10.0F, 10.0F}, .speed = {0.0F, 0.0F}});
    trail.update(0.1F);
    trail.position = {100.0F, 0.0F};
    trail.update(0.1F);
    ASSERT_EQ(trail.getCount(), 10U);
    EXPECT_NEAR(trail.getPositions().front().x, 10.0F, 1e-3F);
    EXPECT_NEAR(trail.getPositions().back().x, 100.0F, 1e-3F);

    // The scale grows speeds and sizes, and the rotation turns the direction and the particles.
    ParticleEmitter2D turned({.texture = texture(), .rate = 0.0F, .speed = {10.0F, 10.0F}, .direction = 0.0F, .spread = 0.0F, .startSize = {4.0F, 4.0F}});
    turned.scale = 3.0F;
    turned.rotation = 1.5707964F;
    turned.burst(1);
    const ParticleEmitter2D::Particle particle = turned.getParticle(0);
    EXPECT_NEAR(particle.velocity.x, 0.0F, 1e-4F);
    EXPECT_NEAR(particle.velocity.y, 30.0F, 1e-4F);
    EXPECT_FLOAT_EQ(particle.sprite.size.x, 12.0F);
    EXPECT_NEAR(particle.sprite.rotation, 1.5707964F, 1e-5F);
}

// A mirrored emitter shows the picture of the same emitter in a mirror: every particle stands, moves, turns and draws on the other side.
TEST_F(Particles2DTest, MirrorsAnEmitter) {
    const EmitterConfig2D base{
        .texture = texture(),
        .rate = 0.0F,
        .lifetime = {10.0F, 10.0F},
        .speed = {20.0F, 60.0F},
        .direction = -1.1F,
        .spread = 0.8F,
        .gravity = {15.0F, 30.0F},
        .tangentialAcceleration = {10.0F, 20.0F},
        .attractors = {{.position = {30.0F, -40.0F}, .strength = 50.0F, .radius = 200.0F}},
        .bounds = math::Rect2D{-20.0F, -400.0F, 90.0F, 800.0F},
        .boundsMode = EmitterConfig2D::BoundsMode::Wrap,
        .rotation = {0.2F, 0.9F},
        .spin = {0.5F, 1.5F},
        .shape = EmitterConfig2D::Shape::Rectangle,
        .shapeSize = {30.0F, 10.0F},
        .shapeAngle = 0.4F,
        .localSpace = true,
    };
    using Mode = EmitterConfig2D::DirectionMode;
    for (const Mode mode : {Mode::Fixed, Mode::Outward, Mode::Inward, Mode::Tangent}) {
        for (const bool aligned : {false, true}) {
            SCOPED_TRACE(testing::Message() << "mode " << static_cast<int>(mode) << ", aligned " << aligned);
            EmitterConfig2D config = base;
            config.directionMode = mode;
            config.alignToVelocity = aligned;
            ParticleEmitter2D plain(config, 5);
            ParticleEmitter2D mirrored(config, 5);
            mirrored.mirrored = true;
            for (ParticleEmitter2D* emitter : {&plain, &mirrored}) {
                emitter->burst(8);
                for (int step = 0; step < 30; ++step) {
                    emitter->update(1.0F / 60.0F);
                }
            }

            ASSERT_EQ(plain.getCount(), 8U);
            ASSERT_EQ(mirrored.getCount(), 8U);
            for (std::size_t index = 0; index < plain.getCount(); ++index) {
                const ParticleEmitter2D::Particle left = plain.getParticle(index);
                const ParticleEmitter2D::Particle right = mirrored.getParticle(index);
                EXPECT_NEAR(right.position.x, -left.position.x, 1e-2F);
                EXPECT_NEAR(right.position.y, left.position.y, 1e-2F);

                // The right side of the picture, which its flip swaps, points to the other side.
                const float leftSide = left.sprite.flip.horizontal ? -1.0F : 1.0F;
                const float rightSide = right.sprite.flip.horizontal ? -1.0F : 1.0F;
                EXPECT_NEAR(std::cos(right.sprite.rotation) * rightSide, -std::cos(left.sprite.rotation) * leftSide, 1e-3F);
                EXPECT_NEAR(std::sin(right.sprite.rotation) * rightSide, std::sin(left.sprite.rotation) * leftSide, 1e-3F);
                EXPECT_NE(right.sprite.flip, left.sprite.flip);
            }
        }
    }
}

TEST_F(Particles2DTest, DelaysAndRicherBurstsTimeTheEmission) {
    ParticleEmitter2D delayed({.texture = texture(), .rate = 10.0F, .delay = 0.5F, .lifetime = {10.0F, 10.0F}});
    delayed.update(0.3F);
    EXPECT_EQ(delayed.getCount(), 0U);
    EXPECT_TRUE(delayed.isAlive());
    delayed.update(0.4F);
    EXPECT_EQ(delayed.getCount(), 2U);

    // A burst repeats over its cycles, picks counts in its range and fires with its probability.
    ParticleEmitter2D crackle({.texture = texture(), .rate = 0.0F, .bursts = {{.time = 0.1F, .count = {2, 4}, .cycles = 3, .interval = 0.1F}}, .cycle = EmitterConfig2D::Cycle::Once, .duration = 1.0F, .lifetime = {10.0F, 10.0F}}, 3);
    crackle.update(0.15F);
    const std::size_t first = crackle.getCount();
    EXPECT_GE(first, 2U);
    EXPECT_LE(first, 4U);
    crackle.update(0.2F);
    EXPECT_GE(crackle.getCount(), 6U);
    EXPECT_LE(crackle.getCount(), 12U);

    // New bursts in the middle of a cycle fire from that moment on: those whose time has passed wait for the next cycle, and those still to come fire once.
    ParticleEmitter2D renewed({.texture = texture(), .rate = 0.0F, .bursts = {{.time = 0.1F, .count = {1, 1}, .cycles = 3, .interval = 0.1F}}, .cycle = EmitterConfig2D::Cycle::Loop, .duration = 1.0F, .lifetime = {10.0F, 10.0F}});
    renewed.update(0.5F);
    ASSERT_EQ(renewed.getCount(), 3U);
    EmitterConfig2D changed = renewed.getConfig();
    changed.bursts = {{.time = 0.2F, .count = {10, 10}}, {.time = 0.7F, .count = {20, 20}}};
    renewed.setConfig(changed);
    renewed.update(0.1F);
    EXPECT_EQ(renewed.getCount(), 3U);
    renewed.update(0.2F);
    EXPECT_EQ(renewed.getCount(), 23U);
    changed.bursts = {{.time = 0.2F, .count = {10, 10}}, {.time = 0.5F, .count = {5, 5}}, {.time = 0.7F, .count = {20, 20}}};
    renewed.setConfig(changed);
    renewed.update(0.1F);
    EXPECT_EQ(renewed.getCount(), 23U);
    renewed.update(0.4F);
    EXPECT_EQ(renewed.getCount(), 33U);

    ParticleEmitter2D never({.texture = texture(), .rate = 0.0F, .bursts = {{.count = {5, 5}, .probability = 0.0F}}, .cycle = EmitterConfig2D::Cycle::Once, .duration = 1.0F});
    never.update(0.5F);
    EXPECT_EQ(never.getCount(), 0U);

    EXPECT_THROW(ParticleEmitter2D({.texture = texture(), .bursts = {{.time = 0.5F, .count = {1, 1}, .cycles = 3, .interval = 0.3F}}, .cycle = EmitterConfig2D::Cycle::Once, .duration = 1.0F}), std::invalid_argument);
    EXPECT_THROW(ParticleEmitter2D({.texture = texture(), .bursts = {{.count = {3, 1}}}}), std::invalid_argument);
    EXPECT_THROW(ParticleEmitter2D({.texture = texture(), .delay = -1.0F}), std::invalid_argument);
}

// A module that a plugin adds to `haylen.particles2d.Modules2D` changes the particles of the emitters that name it after they moved, without allocating, and an emitter that names a module that left fails with its name.
TEST_F(Particles2DTest, RunsTheModulesOfPluginsThatTheEmittersName) {
    const Modules2DClient modules = fixture.engine().getClient<Modules2DClient>();
    const core::LifetimesClient lifetimes = fixture.engine().getClient<core::LifetimesClient>();
    const Particles2DPlugin& plugin = fixture.engine().getService<Particles2DPlugin>();
    Wind wind;
    const HaylenOwner owner = lifetimes.create({.parent = 0, .next = nullptr});
    const HaylenHandle added = modules.add("test.wind", wind.getClient(), owner);
    EXPECT_EQ(modules.find("test.wind").getObject().self, wind.getClient().getObject().self);

    EXPECT_EQ(resultOf([&] { modules.add("test.wind", wind.getClient(), owner); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(resultOf([&] { modules.add("wind", wind.getClient(), owner); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(resultOf([&] { static_cast<void>(modules.find("test.calm")); }), HAYLEN_RESULT_NOT_FOUND);
    EXPECT_EQ(resultOf([&] { static_cast<void>(plugin.findModule("test.calm")); }), HAYLEN_RESULT_NOT_FOUND);

    ParticleEmitter2D emitter({.texture = texture(), .rate = 0.0F, .bursts = {{.time = 0.0F, .count = {4, 4}}}, .maxParticles = 8, .lifetime = {1.0F, 1.0F}, .speed = {0.0F, 0.0F}, .modules = {plugin.findModule("test.wind")}}, 3);
    emitter.update(0.1F);
    EXPECT_EQ(emitter.getCount(), 4U);
    {
        const test::AllocationTracker tracker;
        emitter.update(0.1F);
        EXPECT_EQ(tracker.getAllocations(), 0U);
    }

    EXPECT_EQ(wind.updates, 2);
    EXPECT_EQ(emitter.getCount(), 3U);
    EXPECT_FLOAT_EQ(emitter.getParticle(0).velocity.x, 50.0F);

    modules.remove(added);
    EXPECT_EQ(resultOf([&] { modules.remove(added); }), HAYLEN_RESULT_STALE);
    EXPECT_THROW(emitter.update(0.1F), std::logic_error);
    EXPECT_THROW(ParticleEmitter2D({.texture = texture(), .modules = {{.name = "test.wind"}}}), std::invalid_argument);

    // The end of the owner takes the module out of the registry as `remove` does.
    modules.add("test.wind", wind.getClient(), owner);
    lifetimes.end(owner);
    EXPECT_EQ(resultOf([&] { static_cast<void>(modules.find("test.wind")); }), HAYLEN_RESULT_NOT_FOUND);
}

// The `modules` of an effect file name the modules of plugins, which the effect finds as it loads.
TEST_F(Particles2DTest, EffectFilesNameTheModulesOfPlugins) {
    const core::LifetimesClient lifetimes = fixture.engine().getClient<core::LifetimesClient>();
    Wind wind;
    const HaylenOwner owner = lifetimes.create({.parent = 0, .next = nullptr});
    fixture.engine().getClient<Modules2DClient>().add("test.wind", wind.getClient(), owner);

    assets::Manager& assets = fixture.engine().getAssets();
    const auto effect = assets.load<std::shared_ptr<ParticleEffect2D>>("particles2d", "effects/windy.particles2d");
    ASSERT_EQ(effect->config.modules.size(), 1U);
    EXPECT_EQ(effect->config.modules.front().name, "test.wind");
    EXPECT_TRUE(effect->config.modules.front().client.isPresent());
    EXPECT_TRUE(effect->config.subEmitters.front().config->modules.front().client.isPresent());
    EXPECT_THROW(static_cast<void>(assets.load<std::shared_ptr<ParticleEffect2D>>("particles2d", "effects/lost.particles2d")), std::exception);
    lifetimes.end(owner);
}

TEST_F(Particles2DTest, SubEmittersSpawnOnEveryTrigger) {
    using Trigger = EmitterConfig2D::SubEmitter::Trigger;
    const auto spark = std::make_shared<EmitterConfig2D>(EmitterConfig2D{.texture = texture(), .rate = 50.0F, .lifetime = {10.0F, 10.0F}, .speed = {0.0F, 0.0F}, .colors = {math::Color{0.5F, 0.5F, 0.5F, 1.0F}}, .localSpace = true});
    const math::Color red{1.0F, 0.0F, 0.0F, 1.0F};

    // Death spawns where the particle died, with the color it had.
    ParticleEmitter2D dying({.texture = texture(), .rate = 0.0F, .lifetime = {0.1F, 0.1F}, .speed = {0.0F, 0.0F}, .colors = {red}, .subEmitters = {{.config = spark, .trigger = Trigger::Death, .count = {3, 3}, .inheritColor = true}}});
    dying.position = {40.0F, 20.0F};
    dying.burst(2);
    dying.update(0.2F);
    EXPECT_EQ(dying.getCount(), 0U);
    EXPECT_TRUE(dying.isAlive());
    // clang-format off
    EXPECT_EQ(drawFrame({&dying}).sprites, 6U);
    // clang-format on

    // Birth spawns with each new particle, and the sub-emitter never emits on its own.
    ParticleEmitter2D born({.texture = texture(), .rate = 0.0F, .lifetime = {10.0F, 10.0F}, .subEmitters = {{.config = spark, .trigger = Trigger::Birth, .count = {2, 2}}}});
    born.burst(4);
    born.update(1.0F);
    EXPECT_EQ(drawFrame({&born}).sprites, 12U);

    // Hits and living particles spawn too, at a rate per particle while they live.
    ParticleEmitter2D hitting({.texture = texture(), .rate = 0.0F, .lifetime = {10.0F, 10.0F}, .speed = {200.0F, 200.0F}, .direction = 1.5707964F, .spread = 0.0F, .collision = {.type = EmitterConfig2D::Collision::Type::Floor, .y = 5.0F, .result = EmitterConfig2D::Collision::Result::Stick}, .subEmitters = {{.config = spark, .trigger = Trigger::Collision, .count = {1, 1}}}});
    hitting.burst(3);
    hitting.update(0.1F);
    hitting.update(0.1F);
    EXPECT_EQ(drawFrame({&hitting}).sprites, 6U);

    // A particle that lands in the step of its birth hits too, all but the one that the end of the step gives birth to.
    ParticleEmitter2D falling({.texture = texture(), .rate = 10.0F, .lifetime = {10.0F, 10.0F}, .speed = {200.0F, 200.0F}, .direction = 1.5707964F, .spread = 0.0F, .collision = {.type = EmitterConfig2D::Collision::Type::Floor, .y = 5.0F, .result = EmitterConfig2D::Collision::Result::Stick}, .subEmitters = {{.config = spark, .trigger = Trigger::Collision}}});
    falling.update(1.0F);
    EXPECT_GE(drawFrame({&falling}).sprites, falling.getCount() + 8U);

    ParticleEmitter2D living({.texture = texture(), .rate = 0.0F, .lifetime = {10.0F, 10.0F}, .subEmitters = {{.config = spark, .trigger = Trigger::Alive, .rate = 20.0F}}}, 2);
    living.burst(1);

    for (int step = 0; step < 10; ++step) {
        living.update(0.1F);
    }

    EXPECT_NEAR(static_cast<double>(drawFrame({&living}).sprites), 21.0, 4.0);

    living.restart();
    EXPECT_EQ(drawFrame({&living}).sprites, 0U);
    EXPECT_THROW(ParticleEmitter2D({.texture = texture(), .subEmitters = {{.trigger = Trigger::Death}}}), std::invalid_argument);

    // A configuration whose sub-emitter does not simulate leaves the emitter as it was.
    EmitterConfig2D broken = born.getConfig();
    broken.subEmitters.assign(2, {.config = std::make_shared<EmitterConfig2D>(EmitterConfig2D{.texture = texture(), .rate = -1.0F}), .trigger = Trigger::Birth});
    EXPECT_THROW(born.setConfig(broken), std::invalid_argument);
    born.burst(1);
    EXPECT_EQ(drawFrame({&born}).sprites, 15U);
}

TEST_F(Particles2DTest, LivingParticlesSpreadTheBirthsOfTheirSubEmittersOverTheStep) {
    using Trigger = EmitterConfig2D::SubEmitter::Trigger;
    const auto smoke = std::make_shared<EmitterConfig2D>(EmitterConfig2D{.texture = texture(), .rate = 0.0F, .lifetime = {10.0F, 10.0F}, .speed = {0.0F, 0.0F}, .bounds = math::Rect2D{5.0F, -50.0F, 100.0F, 100.0F}});
    ParticleEmitter2D rocket({.texture = texture(), .rate = 0.0F, .lifetime = {10.0F, 10.0F}, .speed = {100.0F, 100.0F}, .direction = 0.0F, .spread = 0.0F, .subEmitters = {{.config = smoke, .trigger = Trigger::Alive, .rate = 100.0F}}});
    rocket.burst(1);
    rocket.update(0.1F);
    rocket.update(0.0F);

    // The ten puffs of the step lie along the way the rocket went from 0 to 10, so the four it left before 5 fall outside the bounds of the smoke.
    EXPECT_EQ(drawFrame({&rocket}).sprites, 7U);
}

// A rate that no step can fire as a whole number of births still fires no more than the sub-emitter holds.
TEST_F(Particles2DTest, LivingParticlesFireNoMoreThanTheirSubEmitterHolds) {
    using Trigger = EmitterConfig2D::SubEmitter::Trigger;
    const auto spark = std::make_shared<EmitterConfig2D>(EmitterConfig2D{.texture = texture(), .rate = 0.0F, .maxParticles = 4, .lifetime = {10.0F, 10.0F}});
    ParticleEmitter2D living({.texture = texture(), .rate = 0.0F, .lifetime = {10.0F, 10.0F}, .subEmitters = {{.config = spark, .trigger = Trigger::Alive, .rate = 1e30F}}});
    living.burst(1);
    living.update(0.1F);

    EXPECT_EQ(drawFrame({&living}).sprites, 5U);
}

// The noise that pushes the particles and the flame of a light move as far in ten seconds after a month as on the first day, and no frame jumps.
TEST_F(Particles2DTest, TheNoiseOfAnEndlessEmitterKeepsItsPaceAfterAMonth) {
    constexpr float kFrame = 1.0F / 60.0F;
    constexpr float kMonth = 2592000.0F;
    struct Pace {
        float turbulence = 0.0F;
        float flame = 0.0F;
        float largestPush = 0.0F;
        float largestFlame = 0.0F;
    };

    // clang-format off
    const auto measure = [this](float age) {
        ParticleEmitter2D emitter({.texture = texture(), .rate = 0.0F, .lifetime = {10.0F, 10.0F}, .speed = {0.0F, 0.0F}, .turbulence = {.strength = 1000.0F}});
        emitter.update(age);
        Pace pace;
        std::optional<math::Vec2> push;
        float flame = lighting2d::LightFlicker2D::intensity(age, 8.0F, 0.5F, 3);
        for (int frame = 1; frame <= 600; ++frame) {
            emitter.clear();
            emitter.burst(1);
            emitter.update(kFrame);
            const math::Vec2 pushed = emitter.getParticle(0).velocity;
            const float moved = push ? math::Vec2::distance(pushed, *push) : 0.0F;
            push = pushed;
            const float lit = lighting2d::LightFlicker2D::intensity(static_cast<double>(age) + frame / 60.0, 8.0F, 0.5F, 3);
            const float wavered = std::fabs(lit - std::exchange(flame, lit));
            pace.turbulence += moved;
            pace.flame += wavered;
            pace.largestPush = std::max(pace.largestPush, moved);
            pace.largestFlame = std::max(pace.largestFlame, wavered);
        }

        return pace;
    };
    // clang-format on
    const Pace first = measure(0.0F);
    const Pace later = measure(kMonth);
    ASSERT_GT(first.turbulence, 0.0F);
    EXPECT_NEAR(later.turbulence / first.turbulence, 1.0F, 0.3F);
    EXPECT_NEAR(later.flame / first.flame, 1.0F, 0.3F);
    EXPECT_LT(later.largestPush, first.largestPush * 1.5F);
    EXPECT_LT(later.largestFlame, first.largestFlame * 1.5F);
}

// The particle of the sub-emitter is born 20 units from its parent, inside the bounds only where they lie around the parent with its scale.
TEST_F(Particles2DTest, SubEmittersTakeThePlaceAndTheScaleOfTheirParent) {
    const auto spark = std::make_shared<EmitterConfig2D>(EmitterConfig2D{.texture = texture(), .rate = 0.0F, .lifetime = {10.0F, 10.0F}, .speed = {0.0F, 0.0F}, .bounds = math::Rect2D{-12.0F, -12.0F, 24.0F, 24.0F}});
    ParticleEmitter2D emitter({.texture = texture(), .rate = 0.0F, .lifetime = {10.0F, 10.0F}, .speed = {0.0F, 0.0F}, .shape = EmitterConfig2D::Shape::Ring, .shapeSize = {10.0F, 0.0F}, .subEmitters = {{.config = spark, .trigger = EmitterConfig2D::SubEmitter::Trigger::Birth}}});
    emitter.position = {400.0F, 300.0F};
    emitter.scale = 2.0F;
    emitter.burst(1);
    emitter.update(0.1F);
    EXPECT_EQ(drawFrame({&emitter}).sprites, 2U);
}

// The parent lies on a plane that halves its heights, so its particle draws 50 units under it. A spark on the same plane is born 100 units under it in its own space, inside its bounds, where it draws at the same place.
TEST_F(Particles2DTest, SubEmittersOnThePlaneOfTheirParentSpawnWhereItsParticlesDraw) {
    constexpr float kHalfHeight = 1.0471976F;
    const auto spark = std::make_shared<EmitterConfig2D>(EmitterConfig2D{.texture = texture(), .rate = 0.0F, .lifetime = {10.0F, 10.0F}, .speed = {0.0F, 0.0F}, .bounds = math::Rect2D{-10.0F, 90.0F, 20.0F, 20.0F}, .tilt = kHalfHeight});
    ParticleEmitter2D emitter({.texture = texture(), .rate = 0.0F, .lifetime = {10.0F, 10.0F}, .speed = {0.0F, 0.0F}, .tilt = kHalfHeight, .shape = EmitterConfig2D::Shape::Polyline, .shapePoints = {{-1.0F, 100.0F}, {1.0F, 100.0F}}, .subEmitters = {{.config = spark, .trigger = EmitterConfig2D::SubEmitter::Trigger::Birth}}});
    emitter.position = {400.0F, 300.0F};
    emitter.burst(1);
    emitter.update(0.1F);
    EXPECT_EQ(drawFrame({&emitter}).sprites, 2U);
}

// The spark flies up in its own effect, so it reaches the wall and dies only when it turns with its parent and hits the world of its parent.
TEST_F(Particles2DTest, SubEmittersTurnWithTheirParentAndHitItsWorld) {
    constexpr float kQuarterTurn = 1.5707964F;
    using Collision = EmitterConfig2D::Collision;
    auto world = std::make_shared<physics2d::PhysicsWorld2D>(physics2d::WorldSettings2D{}, backend);
    static_cast<void>(world->addBody({.type = physics2d::Body2D::Type::Static, .shape = physics2d::CollisionShape2D::make(physics2d::CollisionShape2D::Box{{20.0F, 400.0F}}), .position = {100.0F, 0.0F}}));
    const auto spark = std::make_shared<EmitterConfig2D>(EmitterConfig2D{.texture = texture(), .rate = 0.0F, .lifetime = {10.0F, 10.0F}, .speed = {400.0F, 400.0F}, .direction = -kQuarterTurn, .spread = 0.0F, .collision = {.type = Collision::Type::World, .result = Collision::Result::Die}});
    ParticleEmitter2D emitter({.texture = texture(), .rate = 0.0F, .lifetime = {10.0F, 10.0F}, .speed = {0.0F, 0.0F}, .subEmitters = {{.config = spark, .trigger = EmitterConfig2D::SubEmitter::Trigger::Birth}}});
    emitter.setCollisionWorld(world);
    emitter.rotation = kQuarterTurn;
    emitter.burst(1);
    emitter.update(0.05F);
    EXPECT_EQ(drawFrame({&emitter}).sprites, 2U);

    for (int step = 0; step < 10; ++step) {
        emitter.update(0.05F);
    }

    EXPECT_EQ(drawFrame({&emitter}).sprites, 1U);
}

TEST_F(Particles2DTest, BoundsTheCyclesOfABurstAndTheCellsOfAFrameGrid) {
    EXPECT_THROW(ParticleEmitter2D({.texture = texture(), .bursts = {{.time = 0.0F, .count = {1, 1}, .cycles = 65537}}}), std::invalid_argument);
    EXPECT_NO_THROW(ParticleEmitter2D({.texture = texture(), .bursts = {{.time = 0.0F, .count = {1, 1}, .cycles = 65536}}}));
    EXPECT_THROW(ParticleEmitter2D({.texture = texture(), .bursts = {{.count = {1, 1}, .cycles = 40000}, {.count = {1, 1}, .cycles = 40000}}}), std::invalid_argument);
    EXPECT_THROW(ParticleEmitter2D({.texture = texture(), .frameGrid = {.columns = 65536, .rows = 2}}), std::invalid_argument);
    EXPECT_THROW(ParticleEmitter2D({.texture = texture(), .frameGrid = {.columns = 65536, .rows = 65536, .count = 1}}), std::invalid_argument);
}

TEST_F(Particles2DTest, LightsDrawOnlyInLitCanvases) {
    ParticleEmitter2D fire({.texture = texture(), .rate = 0.0F, .lifetime = {1.0F, 1.0F}, .light = EmitterConfig2D::Light{.radius = 200.0F, .flicker = {.speed = 8.0F, .amount = 0.2F}}, .particleLights = EmitterConfig2D::ParticleLights{.max = 4}});
    fire.burst(10);
    fire.update(0.1F);
    EXPECT_EQ(drawFrame({&fire}).lights, 0U);
    EXPECT_EQ(drawFrame({&fire}, math::Color::black()).lights, 5U);

    // A light that fades with the count goes out with the last particle.
    ParticleEmitter2D flash({.texture = texture(), .rate = 0.0F, .lifetime = {0.2F, 0.2F}, .light = EmitterConfig2D::Light{.fade = EmitterConfig2D::Light::Fade::Count}});
    flash.burst(1);
    flash.update(0.1F);
    EXPECT_EQ(drawFrame({&flash}, math::Color::black()).lights, 1U);
    flash.update(0.2F);
    EXPECT_EQ(drawFrame({&flash}, math::Color::black()).lights, 0U);
    EXPECT_THROW(ParticleEmitter2D({.texture = texture(), .light = EmitterConfig2D::Light{.radius = 0.0F}}), std::invalid_argument);
}

// Distortion particles bend the image of composited canvases, and plain canvases skip them.
TEST_F(Particles2DTest, DistortionParticlesBendOnlyCompositedCanvases) {
    ParticleEmitter2D haze({.texture = texture(), .rate = 0.0F, .lifetime = {1.0F, 1.0F}, .order = {.distortion = 0.6F}});
    haze.burst(5);
    EXPECT_EQ(drawFrame({&haze}).sprites, 0U);
    EXPECT_EQ(drawFrame({&haze}, math::Color::white()).sprites, 5U);
}

// A curve swells the ribbon in the middle and never turns its width inside out, and the times hold the colors where the app wants them.
TEST_F(Particles2DTest, ARibbonFollowsItsWidthCurveAndTheTimesOfItsColors) {
    const math::EasingCurve swell = math::EasingCurve::points({{0.0F, 0.0F}, {0.5F, 1.0F}, {1.0F, 0.0F}});
    const Ribbon2D::Style style{.widthStart = 4.0F, .widthEnd = 20.0F, .widthCurve = &swell, .colors = {}};
    EXPECT_FLOAT_EQ(Ribbon2D::widthAt(style, 0.0F), 4.0F);
    EXPECT_FLOAT_EQ(Ribbon2D::widthAt(style, 0.5F), 20.0F);
    EXPECT_FLOAT_EQ(Ribbon2D::widthAt(style, 1.0F), 4.0F);
    const math::EasingCurve past = math::EasingCurve::points({{0.0F, 0.0F}, {0.5F, 3.0F}, {1.0F, 1.0F}});
    EXPECT_EQ(Ribbon2D::widthAt({.widthStart = 10.0F, .widthEnd = 0.0F, .widthCurve = &past, .colors = {}}, 0.5F), 0.0F);

    const std::vector<math::Color> colors{math::Color::white(), {1.0F, 0.0F, 0.0F, 1.0F}, math::Color::transparent()};
    const std::vector<float> times{0.0F, 0.1F, 1.0F};
    EXPECT_FLOAT_EQ(Ribbon2D::colorAt(colors, times, 0.05F).g, 0.5F);
    EXPECT_EQ(Ribbon2D::colorAt(colors, times, 0.1F), colors[1]);
    EXPECT_FLOAT_EQ(Ribbon2D::colorAt(colors, times, 0.55F).a, 0.5F);
    EXPECT_THROW(Trail2D({.colors = colors, .colorTimes = {0.0F, 1.0F}}), std::invalid_argument);
}

TEST_F(Particles2DTest, KeepsATrailForItsLifetimeAtEveryFrameRate) {
    // A particle that flies 100 units in a second leaves a trail of a quarter of a second, so its area reaches 25 units back, but for the way of one frame, whether a frame lasts longer or shorter than the time between two points.
    for (const int rate : {20, 30, 60, 144}) {
        const float step = 1.0F / static_cast<float>(rate);
        ParticleEmitter2D streak({.texture = texture(), .rate = 0.0F, .lifetime = {10.0F, 10.0F}, .speed = {100.0F, 100.0F}, .direction = 0.0F, .spread = 0.0F, .startSize = {0.0F, 0.0F}, .endSize = {0.0F, 0.0F}, .trail = {.length = 16, .lifetime = 0.25F, .widthStart = 0.0F, .widthEnd = 0.0F}});
        streak.burst(1);
        for (int frame = 0; frame < rate; ++frame) {
            streak.update(step);
        }

        const std::optional<math::Rect2D> area = streak.getDrawnArea();
        ASSERT_TRUE(area.has_value());
        EXPECT_NEAR(area->getRight(), 100.0F, 0.1F);
        EXPECT_NEAR(area->width, 25.0F, 100.0F * step + 1.6F) << rate << " frames in a second.";
    }
}

TEST_F(Particles2DTest, TrailsDrawRibbonsBehindParticlesAndPoints) {
    ParticleEmitter2D streaks({.texture = texture(), .rate = 0.0F, .lifetime = {10.0F, 10.0F}, .speed = {100.0F, 100.0F}, .trail = {.length = 4, .lifetime = 0.4F}});
    streaks.burst(2);

    for (int step = 0; step < 10; ++step) {
        streaks.update(0.1F);
    }

    // Every particle draws a ribbon of five points, whose fading edges and round ends take more vertices than a strip of two vertices for each point.
    EXPECT_GT(drawFrame({&streaks}).vertices, 20U);
    EXPECT_THROW(ParticleEmitter2D({.texture = texture(), .trail = {.length = 65}}), std::invalid_argument);

    Trail2D blade({.lifetime = 0.5F, .minDistance = 10.0F, .maxPoints = 4});
    blade.update(0.1F);
    blade.position = {5.0F, 0.0F};
    blade.update(0.1F);
    EXPECT_EQ(blade.getCount(), 1U);

    for (int step = 1; step <= 6; ++step) {
        blade.position = {static_cast<float>(step) * 20.0F, 0.0F};
        blade.update(0.05F);
    }

    EXPECT_EQ(blade.getCount(), 4U);
    blade.setEmitting(false);
    EXPECT_TRUE(blade.isAlive());
    blade.update(1.0F);
    EXPECT_EQ(blade.getCount(), 0U);
    EXPECT_FALSE(blade.isAlive());
    EXPECT_THROW(Trail2D({.lifetime = 0.0F}), std::invalid_argument);
    EXPECT_THROW(Trail2D({.maxPoints = 1}), std::invalid_argument);

    // A ribbon draws as a stroke with round ends and joins, whose widths and colors go from the head to the tail.
    const std::vector<math::Color> colors{math::Color::white(), math::Color::transparent()};
    const std::vector<math::Vec2> line{{0.0F, 0.0F}, {10.0F, 0.0F}, {20.0F, 5.0F}};
    const std::vector<float> places{0.0F, 0.5F, 1.0F};
    const std::vector<float> widths{8.0F, 4.0F, 0.0F};
    const std::vector<math::Color> tints{math::Color::white(), Ribbon2D::colorAt(colors, {}, 0.5F), math::Color::transparent()};
    EXPECT_FLOAT_EQ(tints[1].a, 0.5F);
    Ribbon2D ribbon;
    // clang-format off
    const auto drawn = [this](const std::function<void(graphics2d::Renderer2D&)>& paint) {
        fixture.engine().getService<core::SceneManager>().push(std::make_shared<test::DrawingScene>([&paint](core::Engine& engine) {
            engine.getService<haylen::graphics2d::Renderer2D>().beginWorld(graphics2d::Camera2D{});
            paint(engine.getService<haylen::graphics2d::Renderer2D>());
        }));
        fixture.frames(1);
        const graphics2d::Renderer2D::Stats stats = fixture.engine().getService<haylen::graphics2d::Renderer2D>().getStats();
        fixture.engine().getService<core::SceneManager>().pop();
        fixture.frames(1);
        return stats.vertices;
    };
    const std::size_t ribbonVertices = drawn([&](graphics2d::Renderer2D& renderer) {
        ribbon.draw(renderer, line, places, {.widthStart = 8.0F, .widthEnd = 0.0F, .colors = colors}, {}, {});
    });
    const std::size_t strokeVertices = drawn([&](graphics2d::Renderer2D& renderer) {
        renderer.drawStroke(line, {.widths = widths, .colors = tints, .join = graphics2d::Stroke2D::Join::Round, .cap = graphics2d::Stroke2D::Cap::Round});
    });
    // clang-format on
    EXPECT_GT(ribbonVertices, 6U);
    EXPECT_EQ(ribbonVertices, strokeVertices);

    // A point closer to the head than the ribbon is wide there gives the head its place, so the ribbon never turns on so short a segment, which would dent its edge.
    const std::vector<math::Vec2> crowded{{0.0F, 0.0F}, {2.0F, 3.0F}, {100.0F, 0.0F}, {200.0F, 0.0F}};
    const std::vector<float> crowdedPlaces{0.0F, 0.01F, 0.5F, 1.0F};
    const std::vector<math::Vec2> smooth{{0.0F, 0.0F}, {100.0F, 0.0F}, {200.0F, 0.0F}};
    const std::vector<float> smoothWidths{22.0F, 11.0F, 0.0F};
    const std::vector<math::Color> smoothTints{math::Color::white(), Ribbon2D::colorAt(colors, {}, 0.5F), math::Color::transparent()};
    // clang-format off
    const std::size_t crowdedVertices = drawn([&](graphics2d::Renderer2D& renderer) {
        ribbon.draw(renderer, crowded, crowdedPlaces, {.widthStart = 22.0F, .widthEnd = 0.0F, .colors = colors}, {}, {});
    });
    const std::size_t smoothVertices = drawn([&](graphics2d::Renderer2D& renderer) {
        renderer.drawStroke(smooth, {.widths = smoothWidths, .colors = smoothTints, .join = graphics2d::Stroke2D::Join::Round, .cap = graphics2d::Stroke2D::Cap::Round});
    });
    // clang-format on
    EXPECT_EQ(crowdedVertices, smoothVertices);

    // A trail that emits again somewhere else draws two ribbons with ends of their own, and none over the way between them.
    Trail2D near({.lifetime = 5.0F, .minDistance = 10.0F, .widthEnd = 12.0F});
    Trail2D far({.lifetime = 5.0F, .minDistance = 10.0F, .widthEnd = 12.0F});
    Trail2D jumping({.lifetime = 5.0F, .minDistance = 10.0F, .widthEnd = 12.0F});
    // clang-format off
    const auto run = [](Trail2D& trail, float from) {
        for (const float way : {0.0F, 40.0F, 80.0F}) {
            trail.position = {from + way, 0.0F};
            trail.update(0.05F);
        }
    };
    // clang-format on
    run(near, 0.0F);
    near.setEmitting(false);
    run(far, 500.0F);
    run(jumping, 0.0F);
    jumping.setEmitting(false);
    jumping.position = {500.0F, 0.0F};
    jumping.setEmitting(true);
    run(jumping, 500.0F);

    // clang-format off
    const std::size_t apart = drawn([&](graphics2d::Renderer2D& renderer) {
        near.draw(renderer);
        far.draw(renderer);
    });
    const std::size_t jumped = drawn([&](graphics2d::Renderer2D& renderer) {
        jumping.draw(renderer);
    });
    // clang-format on
    EXPECT_EQ(jumped, apart);
}

TEST_F(Particles2DTest, SystemsMoveScaleAndRestartTheirEmitters) {
    ParticleEffect2D effect;
    effect.parts.push_back({.name = "core", .config = {.texture = texture(), .rate = 0.0F, .bursts = {{.count = {2, 2}}}, .cycle = EmitterConfig2D::Cycle::Once, .duration = 0.1F, .speed = {0.0F, 0.0F}}});
    effect.parts.push_back({.name = "ring", .offset = {10.0F, 0.0F}, .scale = 2.0F, .config = {.texture = texture(), .rate = 0.0F, .bursts = {{.count = {3, 3}}}, .delay = 0.2F, .cycle = EmitterConfig2D::Cycle::Once, .duration = 0.1F, .speed = {0.0F, 0.0F}}});
    ParticleSystem2D system(effect, 5);
    system.setPosition({100.0F, 50.0F});
    system.setRotation(1.5707964F);
    system.update(0.05F);
    EXPECT_EQ(system.getCount(), 2U);
    const std::shared_ptr<ParticleEmitter2D> coreEmitter = system.findEmitter("core");
    ASSERT_NE(coreEmitter, nullptr);
    ASSERT_FALSE(coreEmitter->getPositions().empty());
    EXPECT_EQ(coreEmitter->getPositions().front(), math::Vec2(100.0F, 50.0F));
    system.update(0.3F);
    EXPECT_EQ(system.getCount(), 5U);
    const std::shared_ptr<ParticleEmitter2D> ring = system.findEmitter("ring");
    ASSERT_NE(ring, nullptr);
    ASSERT_FALSE(ring->getPositions().empty());
    EXPECT_NEAR(ring->getPositions().front().x, 100.0F, 1e-3F);
    EXPECT_NEAR(ring->getPositions().front().y, 60.0F, 1e-3F);
    EXPECT_FLOAT_EQ(ring->scale, 2.0F);
    EXPECT_EQ(system.getEmitterCount(), 2U);
    EXPECT_EQ(system.getName(1), "ring");
    EXPECT_EQ(system.findEmitter("smoke"), nullptr);
    EXPECT_THROW(static_cast<void>(system.getEmitter(2)), std::out_of_range);

    system.setEmitting(false);
    EXPECT_FALSE(system.isEmitting());
    system.restart();
    EXPECT_TRUE(system.isEmitting());
    EXPECT_EQ(system.getCount(), 0U);

    // A burst right after the system moved leaves from its new place, before any update.
    system.setX(0.0F);
    ring->burst(1);
    ASSERT_EQ(ring->getCount(), 1U);
    EXPECT_NEAR(ring->getPositions().front().x, 0.0F, 1e-3F);
    EXPECT_NEAR(ring->getPositions().front().y, 60.0F, 1e-3F);
    system.update(0.05F);
    system.clear();
    EXPECT_EQ(system.getCount(), 0U);
    EXPECT_TRUE(system.isAlive());
}

TEST(Effect2DTest, LoadsEffectFilesAsAssets) {
    const std::vector<std::uint8_t> png = test::TestFiles::pngImage(8, 8, 0xFFFFFFFFU);
    test::EngineFixture loaded({
        // clang-format off
        {"content/effects/sparks.particles2d", R"({
            "texture": "../images/spark.png", "frames": [[0, 0, 4, 4], [4, 0, 4, 4]], "rate": 0, "bursts": [{"time": 0, "count": 12}],
            "cycle": "loop", "duration": 0.5, "prewarm": 0, "maxParticles": 64, "lifetime": [0.4, 0.6], "speed": 80, "direction": -1.57, "spread": 1,
            "gravity": [0, 200], "radialAcceleration": 10, "tangentialAcceleration": [0, 5], "damping": 0.1, "startSize": [4, 6], "endSize": 0,
            "spin": [-2, 2], "colors": ["#FFFFE080", "#00FF4000"], "shape": "cone", "shapeSize": [6, 0], "localSpace": true, "layer": 4, "depth": 0.5, "blend": "additive"
        })"},
        // clang-format on
        // clang-format off
        {"content/effects/everything.particles2d", R"({
            "texture": "../images/spark.png", "filter": "linear", "wrap": "repeat", "frameGrid": {"columns": 2, "rows": 2, "count": 3}, "frameMode": "loopRandomStart", "frameRate": 12,
            "rateOverDistance": 0.5, "bursts": [{"time": 0.1, "count": [2, 5], "cycles": 3, "interval": 0.1, "probability": 0.5}], "delay": 0.25, "cycle": "once", "duration": 1,
            "speedCurve": "quadOut", "directionMode": "outward", "inheritVelocity": 0.3, "turbulence": {"strength": 30, "frequency": 0.02, "speed": 1},
            "attractors": [{"x": 0, "y": -50, "strength": 300, "radius": 100, "killRadius": 4, "space": "world"}],
            "collision": {"type": "floor", "y": 40, "bounce": 0.3, "friction": 0.2, "result": "bounce", "lifeLoss": 0.1, "sizeScale": 0.25}, "bounds": [-100, -100, 200, 200], "boundsMode": "wrap",
            "endSizeScale": [0.5, 1], "sizeCurve": {"curve": "backOut", "overshoot": 3}, "aspect": [1, 2], "stretch": 0.02, "rotation": [0, 6.2832], "rotationStep": 1.5708, "tilt": 1.2,
            "alignToVelocity": true, "spinCurve": {"steps": 4}, "colors": ["#FFFFFFFF", "#80FF8000", "#00FF0000"], "colorTimes": [0, 0.3, 1], "colorBlend": "steps",
            "tints": ["#FFFF0000", "#FF0000FF"], "tintMode": "cycle", "shape": "arc", "shapeSize": [30, 0], "shapeAngle": 0.5, "shapeArc": [0, 3.14], "shapeThickness": 4,
            "pixelSnap": 2, "particleOrder": "newestFirst", "trail": {"length": 6, "lifetime": 0.2, "widthStart": 4, "widthEnd": 0, "colors": ["#FFFFFFFF", "#00FFFFFF"], "texture": "../images/line.png"},
            "light": {"type": "point", "offset": [0, -10], "radius": 120, "color": "#FFFFB060", "intensity": 1.5, "flicker": {"speed": 8, "amount": 0.2}, "fade": "cycle"},
            "particleLights": {"radius": 20, "intensity": 0.4, "max": 8}, "sortOffset": 3, "visibility": 2, "emission": 1, "unshaded": true, "lightMask": 3, "distortion": 0.25,
            "subEmitters": [{"effect": "sparks.particles2d", "trigger": "collision", "count": [1, 2], "probability": 0.5, "inheritVelocity": 0.2, "inheritColor": true, "overrides": {"localSpace": false, "texture": "../images/line.png"}}]
        })"},
        // clang-format on
        {"content/effects/outline.particles2d", R"({"texture": "../images/spark.png", "shape": "image", "shapeImage": {"path": "../images/spark.png", "source": [0, 0, 4, 4]}, "colorFromImage": true, "shapePoints": [[0, 0], [1, 1]]})"},
        // clang-format off
        {"content/effects/explosion.particles2d", R"({"emitters": [
            {"name": "flash", "effect": "sparks.particles2d", "offset": [0, -10], "scale": 2, "delay": 0.1, "layerOffset": 2, "overrides": {"rate": 5}},
            {"name": "smoke", "texture": "../images/spark.png", "rate": 3, "delay": 0.2},
            {"name": "torch", "effect": "everything.particles2d", "overrides": {"turbulence": {"strength": 5}, "light": {"radius": 60, "flicker": {"speed": 2}}, "particleLights": {"max": 2}}}
        ]})"},
        // clang-format on
        {"content/effects/loop.particles2d", R"({"texture": "../images/spark.png", "subEmitters": [{"effect": "loop.particles2d"}]})"},
        {"content/effects/nested.particles2d", R"({"texture": "../images/spark.png", "subEmitters": [{"effect": "explosion.particles2d"}]})"},
        {"content/effects/broken.particles2d", R"({"texture": "../images/spark.png", "sped": 3})"},
        {"content/effects/negative.particles2d", R"({"texture": "../images/spark.png", "bursts": [{"time": 0, "count": -1}]})"},
        {"content/effects/unbounded.particles2d", R"({"texture": "../images/spark.png", "maxParticles": -1})"},
        {"content/effects/high.particles2d", R"({"texture": "../images/spark.png", "layer": 1e20})"},
        {"content/effects/half.particles2d", R"({"texture": "../images/spark.png", "layer": 2.5})"},
        {"content/effects/fast.particles2d", R"({"texture": "../images/spark.png", "speed": 1e39})"},
        {"content/effects/stacked.particles2d", R"({"emitters": [{"name": "top", "texture": "../images/spark.png", "layer": 2147483647, "layerOffset": 1}]})"},
        {"content/effects/mode.particles2d", R"({"texture": "../images/spark.png", "boundsMode": "bounce"})"},
        {"content/effects/overlay.particles2d", R"({"texture": "../images/spark.png", "blend": "overlay"})"},
        {"content/effects/curve.particles2d", R"({"texture": "../images/spark.png", "sizeCurve": "wobble"})"},
        {"content/effects/nested-key.particles2d", R"({"texture": "../images/spark.png", "turbulence": {"strenght": 3}})"},
        {"content/effects/textureless.particles2d", R"({"rate": 3})"},
        {"content/images/spark.png", std::string(png.begin(), png.end())},
        {"content/images/line.png", std::string(png.begin(), png.end())},
    });
    assets::Manager& assets = loaded.engine().getAssets();
    const auto effect = assets.load<std::shared_ptr<ParticleEffect2D>>("particles2d", "effects/sparks.particles2d");
    EXPECT_EQ(effect->files.texture, "images/spark.png");
    EXPECT_EQ(effect->config.texture, assets.load<graphics::Texture>("texture", "images/spark.png"));
    EXPECT_EQ(effect->config.bursts.front().count.max, 12U);
    EXPECT_EQ(effect->config.cycle, EmitterConfig2D::Cycle::Loop);
    EXPECT_EQ(effect->config.shape, EmitterConfig2D::Shape::Cone);
    EXPECT_EQ(effect->config.tangentialAcceleration.max, 5.0F);
    EXPECT_EQ(effect->config.colors.back(), math::Color::parse("#00FF4000"));
    EXPECT_EQ(effect->config.order.blend, graphics::BlendMode::Type::Additive);
    EXPECT_EQ(effect->config.order.layer, 4);
    EXPECT_EQ(assets.getTypeForPath("effects/sparks.particles2d"), "particles2d");

    // Every key of the format reads into the configuration, and the file filter applies unless the caller names another one.
    const auto everything = assets.load<std::shared_ptr<ParticleEffect2D>>("particles2d", "effects/everything.particles2d");
    const EmitterConfig2D& config = everything->config;
    EXPECT_EQ(config.texture, assets.load<graphics::Texture>("texture", "images/spark.png", graphics::TextureAssetOptions::write({.filter = graphics::Texture::Filter::Linear, .wrapU = graphics::Texture::Wrap::Repeat, .wrapV = graphics::Texture::Wrap::Repeat, .wrapW = graphics::Texture::Wrap::Repeat})));
    EXPECT_EQ(config.frameGrid.count, 3);
    EXPECT_EQ(config.frameMode, EmitterConfig2D::FrameMode::LoopRandomStart);
    EXPECT_EQ(config.bursts.front().cycles, 3);
    EXPECT_EQ(config.bursts.front().count.min, 2U);
    EXPECT_FLOAT_EQ(config.bursts.front().probability, 0.5F);
    EXPECT_FLOAT_EQ(config.delay, 0.25F);
    EXPECT_EQ(config.speedCurve->getType(), math::Easing::Type::QuadOut);
    EXPECT_EQ(config.directionMode, EmitterConfig2D::DirectionMode::Outward);
    EXPECT_FLOAT_EQ(config.turbulence.strength, 30.0F);
    EXPECT_EQ(config.attractors.front().space, EmitterConfig2D::Attractor::Space::World);
    EXPECT_EQ(config.collision.type, EmitterConfig2D::Collision::Type::Floor);
    EXPECT_FLOAT_EQ(config.collision.lifeLoss, 0.1F);
    EXPECT_FLOAT_EQ(config.collision.sizeScale, 0.25F);
    EXPECT_EQ(config.boundsMode, EmitterConfig2D::BoundsMode::Wrap);
    EXPECT_EQ(config.sizeCurve.getKind(), math::EasingCurve::Kind::Parametric);
    EXPECT_EQ(config.spinCurve->getKind(), math::EasingCurve::Kind::Steps);
    EXPECT_FLOAT_EQ(config.tilt, 1.2F);
    EXPECT_EQ(config.colorBlend, EmitterConfig2D::ColorBlend::Steps);
    EXPECT_EQ(config.tintMode, EmitterConfig2D::TintMode::Cycle);
    EXPECT_EQ(config.shape, EmitterConfig2D::Shape::Arc);
    EXPECT_FLOAT_EQ(config.shapeArc.max, 3.14F);
    EXPECT_EQ(config.particleOrder, EmitterConfig2D::ParticleOrder::NewestFirst);
    EXPECT_EQ(config.trail.texture, assets.load<graphics::Texture>("texture", "images/line.png", graphics::TextureAssetOptions::write({.filter = graphics::Texture::Filter::Linear, .wrapU = graphics::Texture::Wrap::Repeat, .wrapV = graphics::Texture::Wrap::Repeat, .wrapW = graphics::Texture::Wrap::Repeat})));
    ASSERT_TRUE(config.light.has_value());
    EXPECT_FLOAT_EQ(config.light->flicker.amount, 0.2F);
    EXPECT_EQ(config.light->fade, EmitterConfig2D::Light::Fade::Cycle);
    EXPECT_EQ(config.particleLights->max, 8U);
    EXPECT_TRUE(config.order.unshaded);
    EXPECT_EQ(config.order.lightMask, 3);
    EXPECT_FLOAT_EQ(config.order.distortion, 0.25F);
    ASSERT_EQ(config.subEmitters.size(), 1U);
    EXPECT_EQ(config.subEmitters.front().trigger, EmitterConfig2D::SubEmitter::Trigger::Collision);
    EXPECT_FALSE(config.subEmitters.front().config->localSpace);
    EXPECT_EQ(config.subEmitters.front().config->texture, assets.load<graphics::Texture>("texture", "images/line.png"));
    EXPECT_NO_THROW(ParticleEmitter2D(config, 1).update(0.5F));
    const auto nearest = assets.load<std::shared_ptr<ParticleEffect2D>>("particles2d", "effects/everything.particles2d", {{"filter", "nearest"}});
    EXPECT_EQ(nearest->config.texture, assets.load<graphics::Texture>("texture", "images/spark.png", graphics::TextureAssetOptions::write({.filter = graphics::Texture::Filter::Nearest, .wrapU = graphics::Texture::Wrap::Repeat, .wrapV = graphics::Texture::Wrap::Repeat, .wrapW = graphics::Texture::Wrap::Repeat})));

    const auto outline = assets.load<std::shared_ptr<ParticleEffect2D>>("particles2d", "effects/outline.particles2d");
    EXPECT_EQ(outline->config.shapeImage->getPoints().size(), 16U);

    // A composite effect lists its emitters, each another file with overrides or the options themselves.
    const auto explosion = assets.load<std::shared_ptr<ParticleEffect2D>>("particles2d", "effects/explosion.particles2d");
    ASSERT_TRUE(explosion->isComposite());
    ASSERT_EQ(explosion->parts.size(), 3U);
    EXPECT_EQ(explosion->parts[0].name, "flash");
    EXPECT_EQ(explosion->parts[0].offset, math::Vec2(0.0F, -10.0F));
    EXPECT_FLOAT_EQ(explosion->parts[0].scale, 2.0F);
    EXPECT_FLOAT_EQ(explosion->parts[0].config.rate, 5.0F);
    EXPECT_FLOAT_EQ(explosion->parts[0].config.delay, 0.1F);
    EXPECT_EQ(explosion->parts[0].config.order.layer, 6);
    EXPECT_EQ(explosion->parts[1].config.texture, assets.load<graphics::Texture>("texture", "images/spark.png"));
    EXPECT_EQ(ParticleSystem2D(*explosion).getEmitterCount(), 3U);

    // An object inside the overrides keeps the values it leaves out.
    const EmitterConfig2D& torch = explosion->parts[2].config;
    EXPECT_FLOAT_EQ(torch.turbulence.strength, 5.0F);
    EXPECT_FLOAT_EQ(torch.turbulence.frequency, 0.02F);
    EXPECT_FLOAT_EQ(torch.light->radius, 60.0F);
    EXPECT_EQ(torch.light->fade, EmitterConfig2D::Light::Fade::Cycle);
    EXPECT_FLOAT_EQ(torch.light->flicker.amount, 0.2F);
    EXPECT_FLOAT_EQ(torch.particleLights->radius, 20.0F);

    // clang-format off
    const auto failure = [&assets](const std::string& path) {
        try {
            static_cast<void>(assets.load<std::shared_ptr<haylen::particles2d::ParticleEffect2D>>("particles2d", path));
        } catch (const std::exception& error) {
            return std::string(error.what());
        }

        return std::string("no error");
    };
    // clang-format on
    EXPECT_EQ(failure("effects/broken.particles2d"), "The file \"effects/broken.particles2d\" has the unknown key \"sped\". Did you mean \"speed\"?");
    EXPECT_EQ(failure("effects/negative.particles2d"), "The key \"bursts[0].count\" of \"effects/negative.particles2d\" needs a whole number of at least 0, not -1.");
    EXPECT_EQ(failure("effects/unbounded.particles2d"), "The key \"maxParticles\" of \"effects/unbounded.particles2d\" needs a whole number of at least 0, not -1.");
    EXPECT_EQ(failure("effects/high.particles2d"), "The key \"layer\" of \"effects/high.particles2d\" needs a whole number, not 1e+20.");
    EXPECT_EQ(failure("effects/half.particles2d"), "The key \"layer\" of \"effects/half.particles2d\" needs a whole number, not 2.5.");
    EXPECT_EQ(failure("effects/fast.particles2d"), "The key \"speed\" of \"effects/fast.particles2d\" needs a number of the range of a float, not 1e+39.");
    EXPECT_EQ(failure("effects/stacked.particles2d"), "The emitter \"top\" of the composite particle effect \"effects/stacked.particles2d\" lands on a layer outside -2147483648 to 2147483647.");
    EXPECT_EQ(failure("effects/mode.particles2d"), "The key \"boundsMode\" of \"effects/mode.particles2d\" needs \"kill\" or \"wrap\", not \"bounce\".");
    EXPECT_EQ(failure("effects/overlay.particles2d"), "The key \"blend\" of \"effects/overlay.particles2d\" needs \"alpha\", \"additive\", \"multiply\", \"screen\", \"premultiplied\" or \"opaque\", not \"overlay\".");
    EXPECT_TRUE(failure("effects/curve.particles2d").starts_with("The key \"sizeCurve\" of \"effects/curve.particles2d\" needs \"linear\", \"sineIn\""));
    EXPECT_TRUE(failure("effects/curve.particles2d").ends_with(" or \"bounceInOut\", not \"wobble\"."));
    EXPECT_EQ(failure("effects/nested-key.particles2d"), "The key \"turbulence\" of \"effects/nested-key.particles2d\" has the unknown key \"strenght\". It takes \"strength\", \"frequency\" or \"speed\".");
    EXPECT_EQ(failure("effects/textureless.particles2d"), "The particle effect \"effects/textureless.particles2d\" needs a texture.");
    EXPECT_EQ(failure("effects/loop.particles2d"), "The particle effect \"effects/loop.particles2d\" refers to itself through \"effects/loop.particles2d\".");
    EXPECT_EQ(failure("effects/nested.particles2d"), "The particle effect \"effects/nested.particles2d\" refers to the composite effect \"effects/explosion.particles2d\", where it needs an effect of one emitter.");
}

} // namespace haylen::particles2d
