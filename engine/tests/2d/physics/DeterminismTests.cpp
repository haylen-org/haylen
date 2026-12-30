#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <optional>

#include "2d/physics/box2d/Backend2D.hpp"
#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/2d/physics/ForceField2D.hpp"
#include "haylen/2d/physics/Joint2D.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/2d/physics/Vehicle2D.hpp"

namespace haylen::physics2d {

// One scene of stacks, a swinging chain, a car, crates that float in water and a body that drops through a platform steps to one state hash on every platform and compiler, the hash that this test holds. The GPU tests build this file too, so the web and Android check it as well. A platform that reaches another hash breaks the rollback of games between its players and the others, so a mismatch is a defect of the engine.
class PhysicsDeterminism2DTest : public ::testing::Test {
  protected:
    static constexpr float kStep = 1.0F / 60.0F;
    static constexpr int kSteps = 300;
    static constexpr std::uint64_t kGoldenHash = 0x7060B85394B53292ULL;

    [[nodiscard]] static std::shared_ptr<const CollisionShape2D> box(math::Vec2 size) {
        return CollisionShape2D::make(CollisionShape2D::Box{size});
    }

    // Three stacks of crates, a little turned, which the car drives into, and a heap of balls that falls on them.
    static void addStacks(PhysicsWorld2D& world) {
        const std::shared_ptr<const CollisionShape2D> crate = box({32.0F, 32.0F});
        for (int stack = 0; stack < 3; ++stack) {
            for (int level = 0; level < 6; ++level) {
                const float x = 600.0F + 120.0F * static_cast<float>(stack);
                const float y = 384.0F - 32.0F * static_cast<float>(level);
                static_cast<void>(world.addBody({.shape = crate, .material = {.friction = 0.6F}, .position = {x, y}, .rotation = 0.05F * static_cast<float>(level)}));
            }
        }

        const std::shared_ptr<const CollisionShape2D> ball = CollisionShape2D::make(CollisionShape2D::Circle{12.0F});
        for (int index = 0; index < 12; ++index) {
            const float x = 590.0F + 22.0F * static_cast<float>(index);
            static_cast<void>(world.addBody({.shape = ball, .material = {.restitution = 0.3F}, .position = {x, -100.0F - 30.0F * static_cast<float>(index % 3)}}));
        }
    }

    // A chain of links on hinges that hangs from a point of the world and swings from where it starts level.
    static void addChain(PhysicsWorld2D& world) {
        const std::shared_ptr<const CollisionShape2D> link = box({24.0F, 8.0F});
        std::optional<Body2D> previous;
        for (int index = 0; index < 10; ++index) {
            const float x = 1200.0F + 24.0F * static_cast<float>(index);
            const Body2D body = world.addBody({.shape = link, .position = {x, 0.0F}});
            static_cast<void>(world.addJoint(Joint2D::Type::Hinge, body, previous, {.point = {x - 12.0F, 0.0F}}));
            previous = body;
        }
    }

    // A pool of water to the left of the ground with crates of several densities dropped into it.
    static void addPool(PhysicsWorld2D& world) {
        for (int index = 0; index < 4; ++index) {
            const float x = -1700.0F + 120.0F * static_cast<float>(index);
            static_cast<void>(world.addBody({.shape = box({40.0F, 30.0F}), .material = {.density = 0.4F + 0.3F * static_cast<float>(index)}, .position = {x, 100.0F}, .rotation = 0.2F * static_cast<float>(index)}));
        }
    }

    // Builds the scene, drives the car with a fixed input, drops the body through its platform and returns the state hash after the last step.
    [[nodiscard]] std::uint64_t run() {
        PhysicsWorld2D world({}, backend);
        static_cast<void>(world.addBody({.type = Body2D::Type::Static, .shape = box({3000.0F, 40.0F}), .material = {.friction = 1.0F}, .position = {400.0F, 420.0F}}));
        addStacks(world);
        addChain(world);
        Vehicle2D car(world, {.position = {200.0F, 340.0F}, .drive = Vehicle2D::Drive::All});
        ForceField2D water(world, {.kind = ForceField2D::Kind::Buoyancy, .position = {-1550.0F, 300.0F}, .size = {600.0F, 400.0F}, .density = 1.0F, .linearDrag = 2.0F, .angularDrag = 2.0F});
        addPool(world);

        const std::shared_ptr<const CollisionShape2D> platform = box({200.0F, 8.0F});
        for (const float y : {200.0F, 300.0F}) {
            static_cast<void>(world.addBody({.type = Body2D::Type::Static, .shape = platform, .material = {.oneWay = math::Vec2{0.0F, -1.0F}}, .position = {-800.0F, y}}));
        }

        Body2D hero = world.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Capsule{{0.0F, -10.0F}, {0.0F, 10.0F}, 8.0F}), .position = {-800.0F, 160.0F}, .locks = {.rotation = true}});
        for (int step = 0; step < kSteps; ++step) {
            car.setForward(step < 30 ? 0.0F : 1.0F);
            if (step == 120) {
                hero.dropThrough(0.2F);
            }

            world.step(kStep);
        }

        return world.computeStateHash();
    }

    std::shared_ptr<box2d::Backend2D> backend = std::make_shared<box2d::Backend2D>();
};

TEST_F(PhysicsDeterminism2DTest, StepsAFixedSceneToTheSameHashOnEveryPlatform) {
    const std::uint64_t hash = run();
    EXPECT_EQ(hash, run());
    EXPECT_EQ(hash, kGoldenHash) << std::hex << hash;
}

} // namespace haylen::physics2d
