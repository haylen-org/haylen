#include <gtest/gtest.h>

#include <map>
#include <string>

#include "support/GltfFiles.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::physics3d {

class PhysicsHelperLifetime3DTest : public ::testing::Test {
  protected:
    // Every kind of helper, each in a world of its own with what it acts on, kept by the weak table `kept` alone, so the garbage collector takes a helper whose world lets go of it.
    void SetUp() override {
        // clang-format off
        fixture.runLua(R"(
            physics3d = require('haylen.physics3d')
            nodes = require('haylen.nodes')
            animation3d = require('haylen.animation3d')
            gltf = require('haylen.gltf')
            m = require('haylen.math')
            kept = setmetatable({}, {__mode = 'v'})
            worlds = {}
            places = {}
            local function world(name, floor)
                places[name] = nodes.newWorld()
                local made = physics3d.world(places[name])
                if floor ~= false then
                    made:addBody({type = 'static', shape = physics3d.newBox({200, 1, 200}), position = {0, -0.5, 0}, friction = 1})
                end
                worlds[name] = made
                return made
            end
            local function wheels(x, z)
                local list = {}
                for _, side in ipairs({-x, x}) do
                    for _, along in ipairs(z) do
                        list[#list + 1] = {position = {side, -0.3, along}}
                    end
                end
                return list
            end

            local water = world('field')
            crate = water:addBody({shape = physics3d.newBox({1, 1, 1}, {density = 400}), position = {0, 3, 0}, sleepEnabled = false})
            kept.field = water:addForceField({kind = 'buoyancy', position = {0, 1, 0}, size = {20, 2, 20}, linearDrag = 0.5})

            kept.raycast = world('raycast'):addRaycast({origin = {0, 5, 0}, direction = {0, -1, 0}, length = 10})
            kept.shapeCast = world('shapeCast'):addShapeCast({shape = physics3d.newSphere(0.3), position = {0, 5, 0}, motion = {0, -10, 0}})

            local held = world('grabber')
            box = held:addBody({shape = physics3d.newBox({1, 1, 1}), position = {0, 0.5, 0}})
            kept.grabber = held:addGrabber({spring = {frequency = 4}})
            kept.grabber:grab(m.ray3d({0, 10, 0}, {0, -1, 0}))
            kept.grabber:moveTo({0, 3, 0})

            local body = physics3d.newCompound({{shape = physics3d.newCapsule(1.8, 0.3), position = {0, 0.9, 0}}})
            kept.character = world('character'):addCharacter({shape = body, position = {0, 0.1, 0}})
            kept.character.velocity = {2, 0, 0}
            kept.rigidCharacter = world('rigidCharacter'):addRigidCharacter({shape = body, position = {0, 2, 0}, mass = 80})

            kept.wheeledVehicle = world('wheeledVehicle'):addWheeledVehicle({shape = physics3d.newBox({1.8, 0.6, 4}), position = {0, 1, 0}, wheels = wheels(0.9, {-1.4, 1.4}), differentials = {{leftWheel = 1, rightWheel = 3}}})
            kept.wheeledVehicle.forward = 1
            car = kept.wheeledVehicle.body
            kept.trackedVehicle = world('trackedVehicle'):addTrackedVehicle({shape = physics3d.newBox({3.4, 1, 6.4}), position = {0, 1.2, 0}, wheels = wheels(1.7, {-2.4, 0, 2.4}), leftTrack = {wheels = {1, 2, 3}, drivenWheel = 3}, rightTrack = {wheels = {4, 5, 6}, drivenWheel = 6}})
            kept.trackedVehicle.forward = 1
            tank = kept.trackedVehicle.body

            local lake = world('boat', false)
            pond = lake:addForceField({kind = 'buoyancy', position = {0, -5, 0}, size = {400, 10, 400}, linearDrag = 0.5, angularDrag = 0.05})
            hull = lake:addBody({shape = physics3d.newBox({2, 1, 5}, {density = 300}), position = {0, 0.5, 30}})
            kept.boat = lake:addBoat({body = hull, water = pond, thrustPoint = {0, -0.4, 2.4}, maxThrust = 12000})
            kept.boat.forward = 1

            kept.gltf = world('gltf'):addGltf(gltf.read('physics.gltf'), {position = {0, 10, 0}})
            ball = kept.gltf:body(kept.gltf.bodies[2].node)

            local skeleton = animation3d.newSkeleton({{name = 'hips', position = {0, 1, 0}}, {name = 'spine', parent = 1, position = {0, 0.3, 0}}})
            local block = physics3d.newBox({0.3, 0.25, 0.2})
            kept.ragdoll = world('ragdoll'):addRagdoll({skeleton = skeleton, parts = {{bone = 'hips', shape = block}, {bone = 'spine', shape = block}}, position = {0, 2, 0}})
            hips = kept.ragdoll:body(1)

            local hanging = world('chain', false)
            weight = hanging:addBody({shape = physics3d.newSphere(0.25), position = {0, 1.65, 0}, mass = 20})
            kept.chain = hanging:addChain({start = {0, 5.5, 0}, ['end'] = {0, 1.9, 0}, links = 12, shape = physics3d.newBox({0.06, 0.3, 0.06}), mass = 0.2, pinStart = true, endBody = weight})

            local breaking = world('fracture')
            vase = breaking:addBody({shape = physics3d.newBox({0.6, 0.6, 0.6}), position = {0, 6, 0}})
            kept.fracture = breaking:addFracture({maxPieces = 64, pieceLifetime = 30, seed = 5})
            kept.fracture:add(vase, {energy = 50, cuts = 3})

            kinds = {'field', 'raycast', 'shapeCast', 'grabber', 'character', 'rigidCharacter', 'wheeledVehicle', 'trackedVehicle', 'boat', 'gltf', 'ragdoll', 'chain', 'fracture'}
            collectgarbage()
            collectgarbage()
            function steps(count)
                for _ = 1, count do
                    for _, each in pairs(worlds) do
                        each:step(1 / 60)
                    end
                end
            end
            function hold()
                local strong = {}
                for _, kind in ipairs(kinds) do
                    strong[kind] = kept[kind]
                end
                return strong
            end
            function validity()
                local states = {}
                for _, kind in ipairs(kinds) do
                    states[#states + 1] = tostring(holding[kind].valid)
                end
                return table.concat(states, ' ')
            end
            function alive()
                local names = {}
                for _, kind in ipairs(kinds) do
                    if kept[kind] and kept[kind].valid then
                        names[#names + 1] = kind
                    end
                end
                return table.concat(names, ' ')
            end
        )");
        // clang-format on
    }

    // The glTF test files with the collision categories that the filters of `physics.gltf` name.
    [[nodiscard]] static std::map<std::string, std::string> files() {
        std::map<std::string, std::string> package = test::GltfFiles::getPackageFiles();
        package["haylen.json"] = R"({"name": "Helpers", "identifier": "com.haylen.app.helpers", "physics3d": {"categories": ["props", "ghosts"]}})";
        return package;
    }

    // The validity of every kind of helper once each one ended.
    static constexpr const char* kAllEnded = "false false false false false false false false false false false false false";

    test::LuaFixture fixture{files()};
};

TEST_F(PhysicsHelperLifetime3DTest, KeepsEveryHelperActingWhileTheAppHoldsNoHandle) {
    fixture.runLua("steps(180) collectgarbage() collectgarbage()");

    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    EXPECT_EQ(fixture.lua("return alive()"), "field raycast shapeCast grabber character rigidCharacter wheeledVehicle trackedVehicle boat gltf ragdoll chain fracture");
    EXPECT_EQ(fixture.lua("return string.format('%s %s %s', tostring(crate.y > 0.5), tostring(kept.raycast.hit ~= nil), tostring(kept.shapeCast.hit ~= nil))"), "true true true");
    EXPECT_EQ(fixture.lua("return string.format('%s %s %s', tostring(box.y > 2), tostring(kept.character.position.x > 4), tostring(kept.rigidCharacter.onGround))"), "true true true");
    EXPECT_EQ(fixture.lua("return string.format('%s %s %s', tostring(-car.linearVelocity.z > 1), tostring(-tank.linearVelocity.z > 0.5), tostring(-hull.linearVelocity.z > 1))"), "true true true");
    EXPECT_EQ(fixture.lua("return string.format('%s %s %s', tostring(ball.valid and ball.y < 13), tostring(hips.valid and hips.y < 2), tostring(worlds.gltf.bodyCount > 1))"), "true true true");
    EXPECT_EQ(fixture.lua("return string.format('%s %s %s', tostring(weight.y > 1), tostring(vase.valid), tostring(worlds.fracture.bodyCount > 2))"), "true false true");
}

TEST_F(PhysicsHelperLifetime3DTest, EndsEveryHelperWithItsDestroy) {
    fixture.runLua("holding = hold() for _, kind in ipairs(kinds) do holding[kind]:destroy() end");

    EXPECT_EQ(fixture.lua("return validity()"), kAllEnded);
    EXPECT_EQ(fixture.lua("local names = {} for name, each in pairs(worlds) do if each.destroyed then names[#names + 1] = name end end return table.concat(names, ' ')"), "");
    EXPECT_EQ(fixture.lua("holding = nil collectgarbage() collectgarbage() return tostring(next(kept) == nil)"), "true");
}

TEST_F(PhysicsHelperLifetime3DTest, EndsEveryHelperWithTheEndOfItsWorld) {
    fixture.runLua("holding = hold() for _, each in pairs(worlds) do each:destroy() end");

    EXPECT_EQ(fixture.lua("return validity()"), kAllEnded);
    EXPECT_EQ(fixture.lua("holding = nil collectgarbage() collectgarbage() return tostring(next(kept) == nil)"), "true");
}

} // namespace haylen::lua::physics3d
