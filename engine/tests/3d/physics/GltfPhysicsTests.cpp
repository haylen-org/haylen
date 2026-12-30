#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <format>
#include <functional>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "3d/physics/jolt/Backend3D.hpp"
#include "haylen/3d/gltf/GltfReader3D.hpp"
#include "haylen/3d/physics/CollisionCategories3D.hpp"
#include "haylen/3d/physics/GltfPhysics3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/3d/physics/SensorEvent3D.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "support/GltfFiles.hpp"

namespace haylen::physics3d {

// Adds the physics of the test file `physics.gltf`, whose nodes are 0 the ground, 1 a ball, 2 a cart with 3 a wheel and 4 a trigger that rides it, 5 a door with 12 its edge, 6 the hinge of the door to the world, 7 a kinematic ghost, 8 a cone, 9 a trigger zone, 10 a crate of a mesh hull and 11 a plane under everything.
class PhysicsGltf3DTest : public ::testing::Test {
  protected:
    static constexpr float kStep = 1.0F / 60.0F;

    PhysicsGltf3DTest() {
        categories.readSection(core::JsonReader::fromSection(core::Json::parse(R"({"categories": ["props", "ghosts"]})"), "haylen.json", "physics3d"));
    }

    [[nodiscard]] static const std::string& source() {
        static const std::string text = io::Package::openFolder(test::GltfFiles::getFolder())->readAssetText("physics.gltf");
        return text;
    }

    // Reads the file after the change to its JSON.
    [[nodiscard]] static gltf::GltfDocument3D read(const std::function<void(core::Json&)>& change = {}) {
        core::Json document = core::Json::parse(source());
        if (change) {
            change(document);
        }

        const std::string text = document.dump();
        const std::vector<std::uint8_t> bytes(text.begin(), text.end());
        return gltf::GltfReader3D::read(bytes, "models/physics.gltf");
    }

    [[nodiscard]] static core::Json& physicsOf(core::Json& document, std::size_t node) {
        return document["nodes"][node]["extensions"]["KHR_physics_rigid_bodies"];
    }

    static void run(PhysicsWorld3D& world, int steps) {
        for (int step = 0; step < steps; ++step) {
            world.step(kStep);
        }
    }

    // Returns the message of the `std::invalid_argument` that adding the physics of the document throws, or an empty text when it throws none.
    [[nodiscard]] std::string refusal(PhysicsWorld3D& world, const gltf::GltfDocument3D& document) {
        try {
            GltfPhysics3D physics(world, document, {.categories = &categories});
        } catch (const std::invalid_argument& error) {
            return error.what();
        }

        return {};
    }

    std::shared_ptr<jolt::Backend3D> backend = std::make_shared<jolt::Backend3D>();
    CollisionCategories3D categories;
};

TEST_F(PhysicsGltf3DTest, MakesTheBodiesOfTheNodesWithTheirShapesMaterialsAndFilters) {
    PhysicsWorld3D world({}, backend);
    const gltf::GltfDocument3D document = read();
    GltfPhysics3D physics(world, document, {.categories = &categories});
    std::vector<std::size_t> nodes;
    for (const GltfPhysics3D::NodeBody& each : physics.getBodies()) {
        nodes.push_back(each.node);
    }

    EXPECT_EQ(nodes, (std::vector<std::size_t>{0, 1, 2, 4, 5, 7, 8, 9, 10, 11}));
    ASSERT_TRUE(physics.findBody(1));
    const Body3D ball = *physics.findBody(1);
    EXPECT_EQ(ball.getType(), Body3D::Type::Dynamic);
    EXPECT_NEAR(ball.getMass(), 2.0F, 1.0e-4F);
    EXPECT_NEAR(ball.getLinearVelocity().x, 1.0F, 1.0e-4F);
    EXPECT_NEAR(ball.getFriction(), 0.1F, 1.0e-6F);
    EXPECT_EQ(ball.getFilter().category, 1U);
    EXPECT_EQ(ball.getFilter().mask, ~std::uint32_t{2});

    const Body3D ground = *physics.findBody(0);
    EXPECT_EQ(ground.getType(), Body3D::Type::Static);
    EXPECT_NEAR(ground.getRestitution(), 0.3F, 1.0e-6F);
    EXPECT_EQ(ground.getFrictionCombine(), Body3D::CombineRule::Maximum);
    EXPECT_EQ(physics.findBody(2)->getShape()->getKind(), CollisionShape3D::Kind::StaticCompound);
    EXPECT_EQ(physics.findBody(7)->getType(), Body3D::Type::Kinematic);
    EXPECT_EQ(physics.findBody(7)->getFilter().category, 2U);
    EXPECT_EQ(physics.findBody(8)->getShape()->getKind(), CollisionShape3D::Kind::TaperedCylinder);
    EXPECT_EQ(physics.findBody(10)->getShape()->getKind(), CollisionShape3D::Kind::ConvexHull);
    EXPECT_EQ(physics.findBody(11)->getShape()->getKind(), CollisionShape3D::Kind::Plane);
    EXPECT_NEAR(physics.findBody(5)->getShape()->getBounds().max.y, 1.0F, 1.0e-4F);
    EXPECT_NEAR(physics.findBody(5)->getShape()->getBounds().max.z, 0.1F, 1.0e-4F);
    EXPECT_TRUE(physics.findBody(9)->isSensor());
    EXPECT_EQ(physics.findBody(9)->getType(), Body3D::Type::Static);
    EXPECT_NEAR(physics.findBody(9)->getShape()->getBounds().max.x, 2.0F, 1.0e-4F);
    EXPECT_FALSE(physics.findBody(3));

    physics.remove();
    EXPECT_FALSE(physics.isValid());
    EXPECT_FALSE(ball.isValid());
    EXPECT_EQ(world.getStats().bodies, 0);
}

// A cone that a negative scale turns over stands on its tip as the model does, whatever axes the scale mirrors.
TEST_F(PhysicsGltf3DTest, MirrorsTheShapeOfANodeWithANegativeScale) {
    PhysicsWorld3D world({}, backend);
    const math::Quat turn{0.1F, 0.5F, 0.7F, 0.5F};
    const GltfPhysics3D upright(world, read(), {.categories = &categories});
    const math::Vec3 center = upright.findBody(8)->getShape()->getCenterOfMass();
    ASSERT_GT(std::abs(center.y), 0.01F);
    for (const math::Vec3 scale : {math::Vec3{-1.0F, 1.0F, 1.0F}, math::Vec3{1.0F, -1.0F, 1.0F}, math::Vec3{1.0F, 1.0F, -1.0F}, math::Vec3{-1.0F, -1.0F, -1.0F}}) {
        // clang-format off
        const GltfPhysics3D mirrored(world, read([&](core::Json& document) {
            document["nodes"][8]["rotation"] = {turn.x, turn.y, turn.z, turn.w};
            document["nodes"][8]["scale"] = {scale.x, scale.y, scale.z};
        }), {.categories = &categories});
        // clang-format on
        const Body3D body = *mirrored.findBody(8);
        const math::Vec3 shown = body.getTransform().rotation.rotate(body.getShape()->getCenterOfMass());
        EXPECT_TRUE(math::Vec3::approximately(shown, turn.rotate(scale * center), 1.0e-4F)) << scale.x << " " << scale.y << " " << scale.z;
    }
}

// A ball that flies and spins and a door that its drives slide and turn against their limits move as the mirror image of the same file without the mirror. The slide has no lower end, so its upper end of 0 does not hold it still.
TEST_F(PhysicsGltf3DTest, MovesTheBodiesOfAMirroredNodeAsTheirMirrorImage) {
    const math::Quat turn = math::Quat{0.1F, 0.5F, 0.7F, 0.5F}.getNormalized();
    // clang-format off
    const auto place = [&](math::Vec3 scale) {
        return read([&](core::Json& document) {
            core::Json& joint = document["extensions"]["KHR_physics_rigid_bodies"]["physicsJoints"][0];
            joint = core::Json::parse(R"({
                "limits": [{"linearAxes": [0], "max": 0}, {"linearAxes": [1, 2], "max": 0}, {"angularAxes": [0, 2], "max": 0}, {"angularAxes": [1], "min": -0.2, "max": 0.7}],
                "drives": [{"type": "linear", "mode": "force", "axis": 0, "velocityTarget": -1, "damping": 2000}, {"type": "angular", "mode": "force", "axis": 1, "velocityTarget": 2, "damping": 1000}]
            })");
            physicsOf(document, 1)["motion"]["linearVelocity"] = {1, 2, 3};
            physicsOf(document, 1)["motion"]["angularVelocity"] = {3, 2, 1};
            document["nodes"].push_back({{"children", {1, 5, 6}}, {"rotation", {turn.x, turn.y, turn.z, turn.w}}, {"scale", {scale.x, scale.y, scale.z}}});
            document["scenes"][0]["nodes"] = {13};
        });
    };
    // clang-format on

    PhysicsWorld3D plainWorld({.gravity = {}}, backend);
    const GltfPhysics3D plain(plainWorld, place({1.0F, 1.0F, 1.0F}), {.categories = &categories});
    const math::Vec3 start = turn.getInverse().rotate(plain.findBody(5)->getPosition());
    run(plainWorld, 60);
    const math::Vec3 end = turn.getInverse().rotate(plain.findBody(5)->getPosition());
    EXPECT_LT(end.x, start.x - 0.5F);
    EXPECT_LT(end.z, start.z - 0.2F);

    for (const math::Vec3 scale : {math::Vec3{-1.0F, 1.0F, 1.0F}, math::Vec3{1.0F, -1.0F, 1.0F}, math::Vec3{1.0F, 1.0F, -1.0F}, math::Vec3{-1.0F, -1.0F, -1.0F}}) {
        SCOPED_TRACE(std::format("{} {} {}", scale.x, scale.y, scale.z));
        PhysicsWorld3D world({.gravity = {}}, backend);
        const GltfPhysics3D mirrored(world, place(scale), {.categories = &categories});
        run(world, 60);
        for (const std::size_t node : {std::size_t{1}, std::size_t{5}}) {
            const Body3D body = *mirrored.findBody(node);
            const Body3D twin = *plain.findBody(node);
            const math::Vec3 position = turn.rotate(scale * turn.getInverse().rotate(twin.getPosition()));
            const math::Vec3 velocity = turn.rotate(scale * turn.getInverse().rotate(twin.getLinearVelocity()));
            const math::Vec3 spin = turn.rotate(scale * turn.getInverse().rotate(twin.getAngularVelocity())) * (scale.x * scale.y * scale.z);
            EXPECT_TRUE(math::Vec3::approximately(body.getPosition(), position, 1.0e-2F)) << node;
            EXPECT_TRUE(math::Vec3::approximately(body.getLinearVelocity(), velocity, 1.0e-2F)) << node;
            EXPECT_TRUE(math::Vec3::approximately(body.getAngularVelocity(), spin, 1.0e-2F)) << node;
        }
    }
}

// The cart lands on the ground on its box and its wheel, and the trigger that rides it stays a meter above its middle.
TEST_F(PhysicsGltf3DTest, MovesATriggerWithTheBodyItRides) {
    PhysicsWorld3D world({}, backend);
    const gltf::GltfDocument3D document = read();
    GltfPhysics3D physics(world, document, {.categories = &categories});
    Body3D cart = *physics.findBody(2);
    const Body3D rider = *physics.findBody(4);
    EXPECT_TRUE(rider.isSensor());
    EXPECT_EQ(rider.getType(), Body3D::Type::Kinematic);

    cart.applyImpulse({6000.0F, 0.0F, 0.0F});
    run(world, 90);
    const Body3D::Transform carried = cart.getTransform();
    const math::Vec3 expected = carried.position + carried.rotation.rotate({0.0F, 1.0F, 0.0F});
    EXPECT_GT(carried.position.x, 3.5F);
    EXPECT_NEAR((rider.getPosition() - expected).getLength(), 0.0F, 1.0e-3F);
}

// The trigger around the cart shares its node, as the reach of an enemy does.
TEST_F(PhysicsGltf3DTest, ReportsWhatEntersTheTriggerOfABodyAndNeverThatBody) {
    PhysicsWorld3D world({}, backend);
    const gltf::GltfDocument3D document = read([](core::Json& changed) { physicsOf(changed, 2)["trigger"] = physicsOf(changed, 4)["trigger"]; });
    GltfPhysics3D physics(world, document, {.categories = &categories});
    ASSERT_TRUE(physics.findBody(2));
    const Body3D cart = *physics.findBody(2);
    EXPECT_FALSE(cart.isSensor());

    const Body3D visitor = world.addBody({.shape = backend->createShape({.geometry = CollisionShape3D::Sphere{.radius = 0.25F}}), .position = cart.getPosition()});
    bool visited = false;
    for (int step = 0; step < 3; ++step) {
        world.step(kStep);
        for (const SensorEvent3D& event : world.getSensorBegins()) {
            EXPECT_NE(event.visitor, cart);
            visited = visited || event.visitor == visitor;
        }
    }

    EXPECT_TRUE(visited);
}

// The hinge holds the edge of the door where the hinge is, lets the door turn around the vertical axis alone and stops it at one radian. The damping of its drive brings the 400 kilograms of the door toward two radians a second with at most 1000 newton meters, as the formula of the extension says.
TEST_F(PhysicsGltf3DTest, HangsTheDoorOnItsHingeWithItsLimitsAndItsDrive) {
    PhysicsWorld3D world({}, backend);
    const gltf::GltfDocument3D document = read();
    GltfPhysics3D physics(world, document, {.categories = &categories});
    ASSERT_TRUE(physics.findJoint(6));
    EXPECT_EQ(physics.findJoint(6)->getType(), Joint3D::Type::SixDof);
    EXPECT_FALSE(physics.findJoint(6)->getSecond());
    const Body3D door = *physics.findBody(5);

    constexpr int kParts = 2000;
    constexpr float kPart = 20.0F * kStep / static_cast<float>(kParts);
    const float inertia = door.getInertia().y + door.getMass() * 0.25F;
    float speed = 0.0F;
    for (int part = 0; part < kParts; ++part) {
        speed += (std::min(1000.0F * (2.0F - speed), 1000.0F) / inertia - door.getAngularDamping() * speed) * kPart;
    }

    run(world, 20);
    EXPECT_NEAR(door.getAngularVelocity().y, speed, 0.05F);
    run(world, 100);
    const math::Quat turn = door.getRotation();
    const float angle = 2.0F * std::acos(std::min(1.0F, std::abs(turn.w)));
    const math::Vec3 up = turn.rotate({0.0F, 1.0F, 0.0F});
    const math::Vec3 edge = door.getPosition() + turn.rotate({-0.5F, 0.0F, 0.0F});
    EXPECT_NEAR(angle, 1.0F, 0.05F);
    EXPECT_GT(up.y, 0.999F);
    EXPECT_NEAR((edge - math::Vec3{5.5F, 1.5F, 0.0F}).getLength(), 0.0F, 0.01F);
}

// The door slides along one axis alone, where each drive pushes it as the formula of the extension says: the stiffness times the way left to the position target plus the damping times the speed that the velocity target lacks, which a drive of accelerations multiplies by the mass of the door, 2 kilograms. The drive moves the connected node against the node of the joint, so a joint in the door that is connected to the world pushes the door the other way.
TEST_F(PhysicsGltf3DTest, DrivesByTheStiffnessAndTheDampingOfTheFile) {
    struct Case {
        std::string_view drive;
        float stiffness = 0.0F;
        float damping = 0.0F;
        float place = 0.0F;
        float speed = 0.0F;
        float start = 0.0F;
    };

    const auto cases = std::to_array<Case>({
        {.drive = R"({"mode": "force", "damping": 4, "velocityTarget": 3})", .damping = 2.0F, .speed = 3.0F},
        {.drive = R"({"mode": "acceleration", "damping": 2, "velocityTarget": 3})", .damping = 2.0F, .speed = 3.0F},
        {.drive = R"({"mode": "force", "damping": 4})", .damping = 2.0F, .start = 3.0F},
        {.drive = R"({"mode": "force", "positionTarget": 1, "velocityTarget": 1})", .start = 3.0F},
        {.drive = R"({"mode": "force", "stiffness": 8, "damping": 4, "positionTarget": 1, "velocityTarget": 1})", .stiffness = 4.0F, .damping = 2.0F, .place = 1.0F, .speed = 1.0F},
        {.drive = R"({"mode": "acceleration", "stiffness": 4, "damping": 2, "positionTarget": 1, "velocityTarget": 1})", .stiffness = 4.0F, .damping = 2.0F, .place = 1.0F, .speed = 1.0F},
    });

    for (std::size_t index = 0; index < 2 * cases.size(); ++index) {
        const Case& each = cases[index / 2];
        const bool inDoor = index % 2 == 1;
        const float way = inDoor ? -1.0F : 1.0F;
        SCOPED_TRACE(std::format("{} {}", each.drive, inDoor ? "in the door" : "in the world"));
        PhysicsWorld3D world({}, backend);
        // clang-format off
        const gltf::GltfDocument3D document = read([&each, inDoor, way](core::Json& file) {
            // The cart stands aside, since a door that no drive brakes slides into the place that the file gives it.
            file["nodes"][2]["translation"] = {3, 1, 5};

            core::Json drive = core::Json::parse(each.drive);
            drive["type"] = "linear";
            drive["axis"] = 0;
            core::Json& joint = file["extensions"]["KHR_physics_rigid_bodies"]["physicsJoints"][0];
            joint["limits"] = core::Json::parse(R"([{"linearAxes": [1, 2], "max": 0}, {"angularAxes": [0, 1, 2], "max": 0}])");
            joint["drives"] = core::Json::array({drive});
            core::Json& motion = physicsOf(file, 5)["motion"];
            motion["mass"] = 2;
            motion["linearVelocity"] = {way * each.start, 0, 0};
            if (inDoor) {
                file["nodes"][12]["extensions"] = file["nodes"][6]["extensions"];
                file["nodes"][6].erase("extensions");
                physicsOf(file, 12)["joint"]["connectedNode"] = 6;
            }
        });
        // clang-format on
        GltfPhysics3D physics(world, document, {.categories = &categories});
        const Body3D door = *physics.findBody(5);
        const float from = door.getPosition().x;
        run(world, 60);

        constexpr int kParts = 6000;
        constexpr float kPart = 1.0F / static_cast<float>(kParts);
        float moved = 0.0F;
        float speed = each.start;
        for (int part = 0; part < kParts; ++part) {
            speed += (each.stiffness * (each.place - moved) + each.damping * (each.speed - speed) - door.getLinearDamping() * speed) * kPart;
            moved += speed * kPart;
        }

        EXPECT_NEAR(door.getPosition().x - from, way * moved, 0.05F);
        EXPECT_NEAR(door.getLinearVelocity().x, way * speed, 0.05F);
    }
}

TEST_F(PhysicsGltf3DTest, RefusesWhatABodyCannotHoldWithSentencesThatNameTheNodeAndLeavesNothing) {
    PhysicsWorld3D world({}, backend);
    EXPECT_EQ(refusal(world, read([](core::Json& document) { physicsOf(document, 7).erase("collider"); })), "The node 7 of the glTF file \"models/physics.gltf\" moves as a body without a collider in it or in the children that move with it, which a body needs. Give it a collider.");
    EXPECT_EQ(refusal(world, read([](core::Json& document) { document["nodes"][1]["scale"] = {1, 2, 1}; })), "The node 1 of the glTF file \"models/physics.gltf\" scales its sphere unevenly, which a sphere does not take. Give the node the same scale on every axis.");
    EXPECT_EQ(refusal(world, read([](core::Json& document) { physicsOf(document, 10)["collider"]["geometry"]["convexHull"] = false; })), "The node 10 of the glTF file \"models/physics.gltf\" is a triangle mesh in a body that moves, which only static and kinematic bodies take. Set \"convexHull\" on its geometry, or make the body kinematic.");
    EXPECT_EQ(refusal(world, read([](core::Json& document) { physicsOf(document, 1)["motion"]["mass"] = -1; })), "The key \"mass\" of the motion of node 1 of the glTF file \"models/physics.gltf\" must be a number above zero.");
    EXPECT_EQ(refusal(world, read([](core::Json& document) { document["extensions"]["KHR_implicit_shapes"]["shapes"][0]["type"] = "torus"; })), "The shape 0 of the glTF file \"models/physics.gltf\" is a \"torus\", which Haylen does not know. Give the collider a sphere, a box, a capsule, a cylinder, a plane or a mesh.");
    EXPECT_EQ(world.getStats().bodies, 0);

    categories.readSection(core::JsonReader::fromSection(core::Json::parse(R"({"categories": ["props"]})"), "haylen.json", "physics3d"));
    EXPECT_EQ(refusal(world, read()), "The collision filter 0 of the glTF file \"models/physics.gltf\" names the collision system \"ghosts\", which no category of \"physics3d.categories\" in \"haylen.json\" has. Add it there.");
    EXPECT_EQ(world.getStats().bodies, 0);
}

} // namespace haylen::physics3d
