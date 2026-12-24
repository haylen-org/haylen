#include <gtest/gtest.h>

#include <algorithm>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "3d/physics/jolt/Backend3D.hpp"
#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/Chain3D.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/3d/physics/Joint3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::physics3d {

class Chain3DTest : public ::testing::Test {
  protected:
    static constexpr float kStep = 1.0F / 60.0F;
    static constexpr math::Vec3 kTop{0.0F, 5.5F, 0.0F};
    static constexpr math::Vec3 kBottom{0.0F, 1.9F, 0.0F};
    static constexpr float kRadius = 0.25F;

    // What a run of a chain measured once the weight had a second to settle: the most it stretched and the mean change of the velocity of a link from one step to the next, which grows when the links tremble.
    struct Run {
        float stretch = 0.0F;
        float tremble = 0.0F;
    };

    // Twelve links of 0.2 kilograms hang from the world and hold a weight a hundred times heavier, which a force of forty times its weight pulls down along the chain from the second second on, as a hand that yanks it does.
    [[nodiscard]] Run hang(bool tethers, bool pull) {
        PhysicsWorld3D world({}, backend);
        Body3D weight = world.addBody({.shape = backend.createShape({.geometry = CollisionShape3D::Sphere{.radius = kRadius}}), .position = kBottom - math::Vec3{0.0F, kRadius, 0.0F}, .mass = 20.0F});
        Chain3D chain(world, {.start = kTop, .end = kBottom, .links = 12, .shape = backend.createShape({.geometry = CollisionShape3D::Box{.size = {0.06F, 0.3F, 0.06F}}}), .mass = 0.2F, .pinStart = true, .endBody = weight, .tethers = tethers});
        std::vector<math::Vec3> last(chain.getLinkCount());
        Run run;
        float change = 0.0F;
        int samples = 0;
        for (int step = 0; step < 360; ++step) {
            if (pull && step >= 60) {
                weight.applyForce({0.0F, -40.0F * 20.0F * math::Math::kStandardGravity, 0.0F});
            }

            world.step(kStep);
            if (step < 120) {
                continue;
            }

            run.stretch = std::max(run.stretch, chain.getStretch());
            for (std::size_t index = 0; index < chain.getLinkCount(); ++index) {
                const math::Vec3 velocity = chain.getLink(index).getLinearVelocity();
                if (step > 120) {
                    change += (velocity - last[index]).getLength();
                    ++samples;
                }

                last[index] = velocity;
            }
        }

        run.tremble = change / static_cast<float>(samples);
        return run;
    }

    // Returns the sentence that making a chain of the options throws, or an empty text when it makes one.
    static std::string refusal(PhysicsWorld3D& world, const Chain3D::Options& options) {
        try {
            const Chain3D chain(world, options);
        } catch (const std::invalid_argument& error) {
            return error.what();
        }

        return {};
    }

    jolt::Backend3D backend;
};

TEST_F(Chain3DTest, LightLinksThatHoldAHeavyWeightStretchAndTrembleWithoutTethers) {
    const Run resting = hang(false, false);
    EXPECT_GT(resting.stretch, 0.1F);

    const Run pulled = hang(false, true);
    EXPECT_GT(pulled.stretch, 1.0F);
    EXPECT_GT(pulled.tremble, 0.5F);
}

TEST_F(Chain3DTest, TethersHoldLightLinksAtTheirLengthUnderAHeavyWeightAndAHardPull) {
    const Run resting = hang(true, false);
    EXPECT_LT(resting.stretch, 0.05F);

    const Run pulled = hang(true, true);
    EXPECT_LT(pulled.stretch, 0.2F);
    EXPECT_LT(pulled.tremble, 0.1F);
}

TEST_F(Chain3DTest, LaysItsLinksFromStartToEndAndTurnsItsTethersOffAndOn) {
    PhysicsWorld3D world({}, backend);
    Chain3D chain(world, {.start = {0.0F, 4.0F, 0.0F}, .end = {2.0F, 4.0F, 0.0F}, .links = 4, .radius = 0.05F, .pinStart = true});
    ASSERT_EQ(chain.getLinkCount(), 4U);
    EXPECT_FLOAT_EQ(chain.getLinkLength(), 0.5F);
    EXPECT_FLOAT_EQ(chain.getLength(), 2.0F);
    EXPECT_NEAR(chain.getLink(0).getPosition().x, 0.25F, 1.0e-4F);
    EXPECT_NEAR(chain.getLink(3).getPosition().x, 1.75F, 1.0e-4F);
    EXPECT_NEAR(chain.getStretch(), 0.0F, 1.0e-4F);
    ASSERT_TRUE(chain.getJoint(0));
    EXPECT_FALSE(chain.getJoint(4));
    EXPECT_TRUE(chain.isTethered());

    chain.setTethered(false);
    EXPECT_FALSE(chain.isTethered());
    chain.setTethered(true);
    EXPECT_TRUE(chain.isTethered());
    EXPECT_THROW(static_cast<void>(chain.getLink(4)), std::out_of_range);

    chain.destroy();
    EXPECT_FALSE(chain.isValid());
    EXPECT_EQ(world.getStats().bodies, 0);
    EXPECT_THROW(static_cast<void>(chain.getStretch()), std::logic_error);
}

TEST_F(Chain3DTest, MeasuresItsStretchWithAMovedOriginAndPastAJointThatLeft) {
    PhysicsWorld3D world({}, backend);
    const Chain3D chain(world, {.start = kTop, .end = kBottom, .links = 6, .radius = 0.05F, .pinStart = true});
    world.shiftOrigin({1000.0F, 0.0F, 0.0F});
    EXPECT_NEAR(chain.getStretch(), 0.0F, 1.0e-3F);

    std::optional<Joint3D> middle = chain.getJoint(3);
    ASSERT_TRUE(middle);
    middle->destroy();
    for (int step = 0; step < 60; ++step) {
        world.step(kStep);
    }

    EXPECT_LT(chain.getLink(5).getPosition().y, kBottom.y - 2.0F);
    EXPECT_LT(chain.getStretch(), 0.1F);
}

TEST_F(Chain3DTest, LetsThePiecesPastAJointThatBreaksFallApart) {
    PhysicsWorld3D world({}, backend);
    const Body3D weight = world.addBody({.shape = backend.createShape({.geometry = CollisionShape3D::Sphere{.radius = kRadius}}), .position = kBottom - math::Vec3{0.0F, kRadius, 0.0F}, .mass = 20.0F});
    Chain3D chain(world, {.start = kTop, .end = kBottom, .links = 6, .radius = 0.05F, .mass = 1.0F, .pinStart = true, .endBody = weight});
    for (int step = 0; step < 30; ++step) {
        world.step(kStep);
    }

    std::optional<Joint3D> middle = chain.getJoint(3);
    ASSERT_TRUE(middle);
    middle->destroy();
    for (int step = 0; step < 90; ++step) {
        world.step(kStep);
    }

    EXPECT_LT(weight.getPosition().y, kBottom.y - 2.0F);
    EXPECT_GT(chain.getLink(2).getPosition().y, kBottom.y);
}

TEST_F(Chain3DTest, RefusesOptionsWithSentencesThatNameThem) {
    PhysicsWorld3D world({}, backend);
    EXPECT_EQ(refusal(world, {.links = 0}), "A 3D chain needs from 1 to 4096 \"links\", and it has 0.");
    EXPECT_EQ(refusal(world, {.start = {}, .end = {}}), "A 3D chain needs a \"start\" and an \"end\" of finite numbers in two different places.");
    EXPECT_EQ(refusal(world, {.radius = 0.0F}), "A 3D chain without a \"shape\" needs a \"radius\" above zero for the capsules of its links.");
    const Body3D anchor = world.addBody({.type = Body3D::Type::Static, .shape = backend.createShape({.geometry = CollisionShape3D::Box{}})});
    EXPECT_EQ(refusal(world, {.pinStart = true, .startBody = anchor}), "An end of a 3D chain hangs from a body or is pinned to the world, so give it \"startBody\" or \"pinStart\", and \"endBody\" or \"pinEnd\", but not both.");
    EXPECT_EQ(world.getStats().bodies, 1);
}

} // namespace haylen::physics3d
