#include <gtest/gtest.h>

#include <memory>
#include <stdexcept>
#include <string>

#include "3d/physics/jolt/Backend3D.hpp"
#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/CollisionCategories3D.hpp"
#include "haylen/3d/physics/CollisionFilter3D.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/3d/physics/WorldSettings3D.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"

namespace haylen::physics3d {

class CollisionFilter3DTest : public ::testing::Test {
  protected:
    static constexpr float kStep = 1.0F / 60.0F;
    static constexpr std::uint32_t kGround = 1U << 0;
    static constexpr std::uint32_t kPlayer = 1U << 1;
    static constexpr std::uint32_t kGhost = 1U << 31;

    [[nodiscard]] std::shared_ptr<const CollisionShape3D> make(CollisionShape3D::Geometry geometry) const {
        return backend->createShape({.geometry = std::move(geometry)});
    }

    // A floor of the ground category whose top lies at zero.
    void addFloor(PhysicsWorld3D& world) const {
        world.addBody({.type = Body3D::Type::Static, .shape = make(CollisionShape3D::Box{.size = {40.0F, 1.0F, 40.0F}}), .position = {0.0F, -0.5F, 0.0F}, .filter = {.category = kGround}});
    }

    static void run(PhysicsWorld3D& world, int steps) {
        for (int step = 0; step < steps; ++step) {
            world.step(kStep);
        }
    }

    std::shared_ptr<jolt::Backend3D> backend = std::make_shared<jolt::Backend3D>();
    std::shared_ptr<const CollisionShape3D> crate = make(CollisionShape3D::Box{.size = {1.0F, 1.0F, 1.0F}});
};

TEST_F(CollisionFilter3DTest, CollidesWhenEachCategoryMeetsTheOtherMaskUnlessAGroupDecides) {
    const CollisionFilter3D ground{.category = kGround};
    const CollisionFilter3D player{.category = kPlayer, .mask = kGround};
    const CollisionFilter3D ghost{.category = kGhost, .mask = kPlayer};
    EXPECT_TRUE(ground.canCollide(player));
    EXPECT_FALSE(ghost.canCollide(ground));
    EXPECT_FALSE(player.canCollide(ghost));

    const CollisionFilter3D ragdoll{.category = kPlayer, .mask = kGround | kPlayer, .group = -3};
    const CollisionFilter3D magnet{.category = kGhost, .mask = 0, .group = 5};
    EXPECT_FALSE(ragdoll.canCollide(ragdoll));
    EXPECT_TRUE(magnet.canCollide(magnet));
    EXPECT_TRUE(player.canFind(ground));
    EXPECT_FALSE(CollisionFilter3D{.mask = kPlayer}.canFind(ground));
}

TEST_F(CollisionFilter3DTest, LetsOnlyTheBodiesWhoseFiltersMeetStandOnEachOther) {
    PhysicsWorld3D world({}, backend);
    addFloor(world);
    const Body3D standing = world.addBody({.shape = crate, .position = {-4.0F, 2.0F, 0.0F}, .filter = {.category = kPlayer, .mask = kGround}});
    const Body3D falling = world.addBody({.shape = crate, .position = {0.0F, 2.0F, 0.0F}, .filter = {.category = kGhost, .mask = kPlayer}});
    const Body3D lower = world.addBody({.shape = crate, .position = {4.0F, 0.5F, 0.0F}, .filter = {.category = kPlayer, .group = -1}});
    const Body3D upper = world.addBody({.shape = crate, .position = {4.0F, 2.0F, 0.0F}, .filter = {.category = kPlayer, .group = -1}});
    const Body3D held = world.addBody({.shape = crate, .position = {8.0F, 0.5F, 0.0F}, .filter = {.category = kPlayer, .mask = kGround, .group = 2}});
    const Body3D holder = world.addBody({.shape = crate, .position = {8.0F, 2.0F, 0.0F}, .filter = {.category = kGhost, .mask = 0, .group = 2}});
    run(world, 120);
    EXPECT_GT(standing.getPosition().y, 0.4F);
    EXPECT_LT(falling.getPosition().y, -2.0F);
    EXPECT_NEAR(upper.getPosition().y, lower.getPosition().y, 0.05F);
    EXPECT_GT(holder.getPosition().y, held.getPosition().y + 0.9F);
    EXPECT_EQ(holder.getFilter(), (CollisionFilter3D{.category = kGhost, .mask = 0, .group = 2}));
}

TEST_F(CollisionFilter3DTest, ChangesTheFilterOfABodyWhileItLives) {
    PhysicsWorld3D world({}, backend);
    addFloor(world);
    Body3D body = world.addBody({.shape = crate, .position = {0.0F, 0.5F, 0.0F}, .filter = {.category = kPlayer}});
    run(world, 60);
    EXPECT_GT(body.getPosition().y, 0.4F);

    body.setFilter({.category = kPlayer, .mask = kPlayer});
    run(world, 60);
    EXPECT_LT(body.getPosition().y, -1.0F);

    body.setType(Body3D::Type::Static);
    body.setSensor(true);
    EXPECT_EQ(body.getFilter(), (CollisionFilter3D{.category = kPlayer, .mask = kPlayer}));
}

TEST_F(CollisionFilter3DTest, NamesTheCategoriesOfHaylenJsonInTheOrderOfTheirBits) {
    CollisionCategories3D categories;
    categories.readSection(core::JsonReader::fromSection(core::Json::parse(R"({"categories": ["ground", "player", "enemy"], "velocitySteps": 8})"), "haylen.json", "physics3d"));
    EXPECT_EQ(categories.getBit("ground"), 1U);
    EXPECT_EQ(categories.getBit("enemy"), 4U);
    EXPECT_EQ(categories.getNames().size(), 3U);

    WorldSettings3D settings;
    settings.readSection(core::JsonReader::fromSection(core::Json::parse(R"({"categories": ["ground"], "velocitySteps": 8})"), "haylen.json", "physics3d"));
    EXPECT_EQ(settings.velocitySteps, 8);

    // clang-format off
    const auto refusal = [](const char* section) {
        try {
            CollisionCategories3D read;
            read.readSection(core::JsonReader::fromSection(core::Json::parse(section), "haylen.json", "physics3d"));
        } catch (const std::invalid_argument& error) {
            return std::string(error.what());
        }

        return std::string();
    };
    // clang-format on
    EXPECT_EQ(refusal(R"({"categories": ["a", "a"]})"), "The key \"physics3d.categories[1]\" of \"haylen.json\" repeats the category \"a\", which an earlier item names.");
    EXPECT_EQ(refusal(R"({"categories": [""]})"), "The key \"physics3d.categories[0]\" of \"haylen.json\" needs a name that is not empty, not \"\".");
    EXPECT_EQ(refusal(R"({"categories": "ground"})"), "The key \"physics3d.categories\" of \"haylen.json\" needs a list of up to 32 names, such as [\"ground\", \"player\"], not \"ground\".");
    try {
        static_cast<void>(categories.getBit("water"));
        FAIL() << "An unknown category had a bit.";
    } catch (const std::invalid_argument& error) {
        EXPECT_EQ(std::string(error.what()), "No 3D collision category is named \"water\". The categories of \"physics3d.categories\" in \"haylen.json\" are \"ground\", \"player\", \"enemy\".");
    }
}

} // namespace haylen::physics3d
