#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string_view>
#include <vector>

#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/3d/physics/Joint3D.hpp"
#include "haylen/3d/physics/Physics3DPlugin.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/3d/physics/WorldSettings3D.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/PropertyTrack.hpp"
#include "haylen/core/PropertyTween.hpp"
#include "haylen/core/TweenManager.hpp"
#include "haylen/core/TweenProperty.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/debug/DebugPlugin.hpp"
#include "haylen/debug/Inspector.hpp"
#include "haylen/debug/TypeInspector.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/World.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::physics3d {

// The 3D physics plugin registers its types, so tools read, write, tween and inspect bodies, joints and worlds by the names of their properties.
class PhysicsTypes3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        WorldSettings3D settings = physics().getDefaultSettings();
        settings.gravity = {};
        world = physics().createWorld(*nodesWorld, settings);
        crate = world->addBody({.type = Body3D::Type::Dynamic, .shape = world->getBackend().createShape({.geometry = CollisionShape3D::Box{.size = {1.0F, 1.0F, 1.0F}}})});
    }

    [[nodiscard]] physics3d::Physics3DPlugin& physics() {
        return app.engine().getService<physics3d::Physics3DPlugin>();
    }

    [[nodiscard]] const core::TypeDescriptor& bodyType() {
        return app.engine().getTypes().get<Body3D>();
    }

    [[nodiscard]] core::Variant read(std::string_view name) {
        const core::TypeDescriptor::Property* property = bodyType().findProperty(name);
        EXPECT_NE(property, nullptr) << name;
        return property != nullptr ? bodyType().read(&crate, *property) : core::Variant();
    }

    void write(std::string_view name, const core::Variant& value) {
        const core::TypeDescriptor::Property* property = bodyType().findProperty(name);
        ASSERT_NE(property, nullptr) << name;
        bodyType().write(&crate, *property, value);
    }

    [[nodiscard]] const debug::Inspector::Entry* findEntry(std::string_view key) const {
        for (const debug::Inspector::Entry& entry : listing.entries) {
            if (entry.key == key) {
                return &entry;
            }
        }

        return nullptr;
    }

    test::EngineFixture app;
    std::shared_ptr<nodes::World> nodesWorld = app.engine().getService<nodes::NodesPlugin>().createWorld();
    std::shared_ptr<PhysicsWorld3D> world;
    Body3D crate;
    core::LifetimeSource lifetime;
    debug::Inspector::Listing listing;
};

TEST_F(PhysicsTypes3DTest, NamesItsTypesAsLuaDoes) {
    const core::TypeRegistry& types = app.engine().getTypes();
    for (const std::string_view name : {"Body3D", "PhysicsWorld3D", "Joint3D", "SoftBody3D", "CollisionShape3D", "Character3D", "WheeledVehicle3D"}) {
        EXPECT_NE(types.find(name), nullptr) << name;
    }

    const core::TypeDescriptor::Property* position = bodyType().findProperty("position");
    ASSERT_NE(position, nullptr);
    EXPECT_EQ(position->getKind(), core::Variant::Kind::Vec3);
    EXPECT_EQ(position->getUnit(), "meters");
    EXPECT_TRUE(position->getFlags().serialize && position->getFlags().animate && position->getFlags().inspect);

    const core::TypeDescriptor::Property* center = bodyType().findProperty("worldCenter");
    ASSERT_NE(center, nullptr);
    EXPECT_TRUE(center->isReadOnly());

    const core::TypeDescriptor::Property* breakForce = types.get<Joint3D>().findProperty("breakForce");
    ASSERT_NE(breakForce, nullptr);
    EXPECT_TRUE(breakForce->isNullable());
    EXPECT_EQ(breakForce->getUnit(), "newtons");
}

TEST_F(PhysicsTypes3DTest, ReadsAndWritesBodiesByTheirProperties) {
    write("position", core::Variant::fromVec3({1.0F, 2.0F, 3.0F}));
    write("mass", core::Variant::fromNumber(2.0));
    write("type", core::Variant::fromString("kinematic"));
    EXPECT_EQ(crate.getPosition(), math::Vec3(1.0F, 2.0F, 3.0F));
    EXPECT_FLOAT_EQ(crate.getMass(), 2.0F);
    EXPECT_EQ(crate.getType(), Body3D::Type::Kinematic);
    EXPECT_EQ(read("type").getInteger(), static_cast<std::int64_t>(Body3D::Type::Kinematic));
    EXPECT_EQ(read("position").getVec3(), math::Vec3(1.0F, 2.0F, 3.0F));

    EXPECT_THROW(write("mass", core::Variant::fromNumber(-1.0)), std::invalid_argument);
    EXPECT_THROW(write("type", core::Variant::fromString("floating")), std::invalid_argument);

    crate.destroy();
    EXPECT_FALSE(bodyType().isValid(&crate));
}

TEST_F(PhysicsTypes3DTest, TweensABodyPropertyByItsName) {
    auto tween = std::make_shared<core::PropertyTween>(1.0F);
    tween->addTrack(core::PropertyTrack::forProperty(bodyType(), &crate, "position", lifetime.getLifetime(), core::TweenProperty::to(core::Variant::fromVec3({2.0F, 0.0F, 0.0F}))));
    app.engine().getService<core::TweenManager>().add(tween);

    app.frames(30);
    EXPECT_GT(crate.getPosition().x, 0.0F);
    EXPECT_LT(crate.getPosition().x, 2.0F);

    app.frames(40);
    EXPECT_NEAR(crate.getPosition().x, 2.0F, 1e-5F);
}

TEST_F(PhysicsTypes3DTest, ShowsAWatchedBodyInTheInspector) {
    crate.setMass(2.0F);
    debug::DebugPlugin& debug = app.engine().getService<debug::DebugPlugin>();
    debug.watch("crate", crate, lifetime.getLifetime());

    debug.getInspector().list(debug::Inspector::splitPath("objects"), listing);
    const debug::Inspector::Entry* watched = findEntry("crate");
    ASSERT_NE(watched, nullptr);
    EXPECT_EQ(watched->type, "Body3D");

    debug.getInspector().list(debug::Inspector::splitPath("objects.crate"), listing);
    const debug::Inspector::Entry* mass = findEntry("mass");
    const debug::Inspector::Entry* type = findEntry("type");
    const debug::Inspector::Entry* center = findEntry("worldCenter");
    ASSERT_NE(mass, nullptr);
    ASSERT_NE(type, nullptr);
    ASSERT_NE(center, nullptr);
    EXPECT_EQ(mass->value, "2");
    EXPECT_TRUE(mass->editable);
    EXPECT_EQ(type->value, "dynamic");
    EXPECT_FALSE(center->editable);

    debug.getInspector().set(debug::Inspector::splitPath("objects.crate.mass"), "3");
    EXPECT_FLOAT_EQ(crate.getMass(), 3.0F);
}

} // namespace haylen::physics3d
