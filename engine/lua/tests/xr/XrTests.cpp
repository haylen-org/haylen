#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/xr/Body.hpp"
#include "haylen/xr/ExtensionsClient.hpp"
#include "haylen/xr/Face.hpp"
#include "haylen/xr/RuntimesClient.hpp"
#include "haylen/xr/Session.hpp"
#include "haylen/xr/TrackingClient.hpp"
#include "support/LuaFixture.hpp"
#include "support/Owners.hpp"
#include "support/TestXrExtension.hpp"
#include "support/TestXrRuntime.hpp"

namespace haylen::lua::xr {

// The Lua face of XR: the support of a mode, the session that `requestSessionAsync` answers with its state, views, layers, sources of input, bounds, blend modes and what its runtime and extensions track, the rig that carries it through the world, the events of its states and the refusals of the runtimes.
class XrTest : public ::testing::Test {};

TEST_F(XrTest, OpensAnInlineSessionAndReadsItsViewInTheFrame) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        xr, async, events = require('haylen.xr'), require('async'), require('haylen.events')
        heard, owner = {}, {}
        events.on('xrSessionStateChanged', function(changed) heard[#heard + 1] = changed.state .. ' ' .. changed.mode end, {owner = owner})
        async.spawn(function()
            local answer = xr.sessionSupportAsync('inline'):await()
            support = answer.state
            session = xr.requestSessionAsync({mode = 'inline', owner = owner}):await()
        end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return session ~= nil and session.state == 'focused'") == "true"; }));
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return support .. ' ' .. session.mode .. ' ' .. session.space .. ' ' .. session.runtime .. ' ' .. tostring(session.running) .. ' ' .. tostring(session.shown)"), "granted inline viewer inline true true");
    EXPECT_EQ(fixture.lua("local views = session.views return #views .. ' ' .. tostring(views[1].fov.top > 0) .. ' ' .. tostring(views[1].width > 0) .. ' ' .. views[1].scale"), "1 true true 1.0");
    EXPECT_EQ(fixture.lua("local location = session:locate('local') return tostring(location.tracked) .. ' ' .. tostring(location.position)"), "true Vec3(0.0, 0.0, 0.0)");
    EXPECT_EQ(fixture.lua("return #xr.sessions() .. ' ' .. tostring(xr.sessions()[1] == session) .. ' ' .. #session.frameRates"), "1 true 0");
    EXPECT_NE(fixture.lua("session:locate('stage')").find("The runtime \"inline\" tracks nothing"), std::string::npos);
    EXPECT_EQ(fixture.lua("local stats = session:stats() return tostring(stats.frames > 0) .. ' ' .. stats.missedFrames .. ' ' .. session.foveation"), "true 0 0.0");
    EXPECT_NE(fixture.lua("session:requestViewScale(0.5)").find("The runtime \"inline\" draws its view at the size of the window."), std::string::npos);
    EXPECT_NE(fixture.lua("session:requestFrameRate(90)").find("The runtime \"inline\" takes no frame rate, since the window paces its sessions."), std::string::npos);
    EXPECT_NE(fixture.lua("session.foveation = 0.5").find("so it has no foveation."), std::string::npos);
    EXPECT_NE(fixture.lua("session:locate('orbit')").find("unknown value 'orbit'"), std::string::npos);
    EXPECT_NE(fixture.lua("xr.sessionSupportAsync('holographic')").find("unknown value 'holographic'"), std::string::npos);

    fixture.runLua("session:close()");
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return session.state .. ' ' .. #session.views .. ' ' .. #xr.sessions()"), "ended 0 0");
    EXPECT_EQ(fixture.lua("return table.concat(heard, ', ')"), "ready inline, focused inline, stopping inline, ended inline");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// The inline runtime composes no layers, so a layer draws into an image of the engine of the pixel size of its options, with its shape as properties, and it ends with its owner.
TEST_F(XrTest, AddsALayerWhoseImageTheAppDrawsInto) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        xr, async, m = require('haylen.xr'), require('async'), require('haylen.math')
        owner = {}
        async.spawn(function()
            session = xr.requestSessionAsync({mode = 'inline'}):await()
            panel = session:addLayer({kind = 'cylinder', position = m.vec3(0, 1.5, 0), radius = 1.5, pixelWidth = 640, pixelHeight = 320, owner = owner})
            sky = session:addLayer({kind = 'cube', pixelWidth = 256, pixelHeight = 256})
        end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return panel ~= nil") == "true"; }));
    EXPECT_EQ(fixture.lua("return panel.kind .. ' ' .. panel.layout .. ' ' .. panel.space .. ' ' .. tostring(panel.composed) .. ' ' .. panel.radius .. ' ' .. panel.target.width .. ' ' .. tostring(panel.position)"), "cylinder mono viewer false 1.5 640 Vec3(0.0, 1.5, 0.0)");
    EXPECT_EQ(fixture.lua("return sky:faceTarget(6).width .. ' ' .. #session.layers"), "256 2");
    fixture.runLua("panel.radius = 2 panel.position = m.vec3(0, 1.75, 0)");
    EXPECT_EQ(fixture.lua("return panel.radius .. ' ' .. tostring(panel.position)"), "2.0 Vec3(0.0, 1.75, 0.0)");
    EXPECT_NE(fixture.lua("return sky.target").find("A cube layer has an image for each of its six faces."), std::string::npos);
    EXPECT_NE(fixture.lua("panel.radius = -1").find("A cylinder layer needs a radius above 0 meters"), std::string::npos);
    EXPECT_NE(fixture.lua("session:addLayer({kind = 'cube', layout = 'sideBySide'})").find("A cube layer takes the layout \"mono\" and square faces."), std::string::npos);
    EXPECT_NE(fixture.lua("session:addLayer({depth = 2})").find("Unknown option \"depth\"."), std::string::npos);
    fixture.runLua("owner = nil collectgarbage()");
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return #session.layers") == "1"; }));
    EXPECT_EQ(fixture.lua("return tostring(panel.removed) .. ' ' .. tostring(panel.target)"), "true nil");
    fixture.runLua("sky:remove()");
    EXPECT_EQ(fixture.lua("return #session.layers .. ' ' .. tostring(sky.removed)"), "0 true");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// A mode that no runtime runs resolves its support as `unsupported` and rejects its request with the code, and the owner of a session ends it.
TEST_F(XrTest, RefusesAnImmersiveModeAndEndsASessionWithItsOwner) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        xr, async = require('haylen.xr'), require('async')
        owner = {}
        async.spawn(function()
            local answer = xr.sessionSupportAsync('immersiveVr'):await()
            support = answer.state
            local _, message, failure = xr.requestSessionAsync({mode = 'immersiveVr'}):await()
            refusal = failure.code .. ': ' .. message
            session = xr.requestSessionAsync({owner = owner}):await()
        end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return session ~= nil") == "true"; }));
    EXPECT_EQ(fixture.lua("return support"), "unsupported");
    EXPECT_NE(fixture.lua("return refusal").find("unsupported: No runtime of XR of this platform or of a plugin of the app runs \"immersiveVr\" sessions."), std::string::npos);

    fixture.runLua("owner = nil collectgarbage()");
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return #xr.sessions()") == "0"; }));
    EXPECT_EQ(fixture.lua("return session.state"), "ended");
    EXPECT_NE(fixture.lua("xr.requestSessionAsync({mode = 'mixed'})").find("mixed"), std::string::npos);
    EXPECT_NE(fixture.lua("xr.requestSessionAsync({timeout = 2})").find("Unknown option \"timeout\"."), std::string::npos);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// A controller reports its poses through the session and its buttons and sticks through the action map, rumbles as an input device and leaves both once the person puts it away.
TEST_F(XrTest, ReadsTheSourcesOfInputOfASession) {
    test::TestXrRuntime runtime;
    test::LuaFixture fixture;
    runtime.grant(haylen::xr::Session::Mode::ImmersiveVr);
    fixture.engine().getClient<haylen::xr::RuntimesClient>().add(runtime.getClient(), test::Owners::make(fixture.engine()));
    const haylen::xr::SessionClient::Location held{.tracked = true, .pose = {.position = {-0.25F, 1.0F, -0.5F}, .orientation = math::Quat::identity()}};
    runtime.inputs = {{.state = {.id = 3, .handedness = haylen::xr::Session::Handedness::Left, .targetRayMode = haylen::xr::Session::TargetRayMode::TrackedPointer, .aim = held, .hasGrip = true, .grip = held, .squeeze = 1.0F, .buttons = haylen::xr::Session::kSqueeze}, .profile = "generic-trigger-squeeze-thumbstick"}};
    // clang-format off
    fixture.runLua(R"(
        xr, async, input = require('haylen.xr'), require('async'), require('haylen.input')
        async.spawn(function() session = xr.requestSessionAsync({mode = 'immersiveVr'}):await() end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&runtime] { return runtime.getSession() != nullptr; }));
    test::TestXrRuntime::Session* provided = runtime.getSession();
    ASSERT_NE(provided, nullptr);
    provided->report(haylen::xr::Session::State::Focused);
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return session ~= nil and #session.inputSources") == "1"; }));
    EXPECT_EQ(fixture.lua("local source = session.inputSources[1] return source.id .. ' ' .. source.handedness .. ' ' .. source.targetRayMode .. ' ' .. source.profile .. ' ' .. tostring(source.grip.tracked) .. ' ' .. tostring(source.aim.position)"), "3 left trackedPointer generic-trigger-squeeze-thumbstick true Vec3(-0.25, 1.0, -0.5)");
    EXPECT_EQ(fixture.lua("return input.control('<xrLeftHand>/squeeze') .. ' ' .. tostring(input.controlDown('<xrLeftHand>/squeeze')) .. ' ' .. tostring(input.control('<xrRightHand>/trigger'))"), "1.0 true nil");
    fixture.runLua("input.rumbleDevice(session.inputSources[1].device, {low = 0.4, duration = 0.2})");
    ASSERT_EQ(runtime.pulses.size(), 1U);
    EXPECT_FLOAT_EQ(runtime.pulses[0].strength, 0.4F);

    runtime.inputs.clear();
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return #session.inputSources .. ' ' .. tostring(input.control('<xrLeftHand>/squeeze'))"), "0 nil");
    fixture.runLua("session:close()");
    provided->report(haylen::xr::Session::State::Ended);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// The models of the controllers of a runtime come only once the app asks for them, with the names and states of their nodes that move and their files, and the request with the same extensions again changes nothing.
TEST_F(XrTest, ReadsTheModelsOfTheControllersOfTheRuntime) {
    test::TestXrRuntime runtime;
    test::LuaFixture fixture;
    runtime.grant(haylen::xr::Session::Mode::ImmersiveVr);
    fixture.engine().getClient<haylen::xr::RuntimesClient>().add(runtime.getClient(), test::Owners::make(fixture.engine()));
    const haylen::xr::SessionClient::Location root{.tracked = true, .pose = {.position = {0.125F, 1.0F, -0.25F}, .orientation = math::Quat::identity()}};
    const haylen::xr::SessionClient::ModelNode trigger{.visible = false, .pose = {.position = {0.0F, 0.5F, 0.0F}, .orientation = math::Quat::identity()}};
    runtime.models = {{.state = {.id = 7, .handedness = haylen::xr::Session::Handedness::Right, .location = root, .nodeCount = 1}, .data = {std::byte{103}, std::byte{108}, std::byte{84}, std::byte{70}}, .nodes = {{"trigger", trigger}}}};
    // clang-format off
    fixture.runLua(R"(
        xr, async = require('haylen.xr'), require('async')
        async.spawn(function() session = xr.requestSessionAsync({mode = 'immersiveVr'}):await() end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&runtime] { return runtime.getSession() != nullptr; }));
    test::TestXrRuntime::Session* provided = runtime.getSession();
    ASSERT_NE(provided, nullptr);
    provided->report(haylen::xr::Session::State::Focused);
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return session ~= nil and session.running") == "true"; }));
    EXPECT_EQ(fixture.lua("return #session.models"), "0");

    fixture.runLua("session:requestModels({'KHR_texture_transform'})");
    ASSERT_TRUE(runtime.modelExtensions.has_value());
    EXPECT_EQ(*runtime.modelExtensions, std::vector<std::string>{"KHR_texture_transform"});
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("local model = session.models[1] local node = model.nodes[1] return model.id .. ' ' .. model.handedness .. ' ' .. tostring(model.location.position) .. ' ' .. node.name .. ' ' .. tostring(node.visible) .. ' ' .. tostring(node.position)"), "7 right Vec3(0.125, 1.0, -0.25) trigger false Vec3(0.0, 0.5, 0.0)");
    EXPECT_EQ(fixture.lua("return session:readModelData(7)"), "glTF");
    EXPECT_NE(fixture.lua("return select(2, pcall(session.readModelData, session, 8))").find("no such model"), std::string::npos);

    runtime.modelExtensions.reset();
    fixture.runLua("session:requestModels({'KHR_texture_transform'})");
    EXPECT_FALSE(runtime.modelExtensions.has_value());
    fixture.runLua("session:close()");
    provided->report(haylen::xr::Session::State::Ended);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// The controllers of a render world cast the ray of each source of input of the session up to their length, tell their listeners what the rays press, and their models and beams turn off while the app runs.
TEST_F(XrTest, ShowsTheControllersAndTheRaysOfASession) {
    test::TestXrRuntime runtime;
    test::LuaFixture fixture;
    runtime.grant(haylen::xr::Session::Mode::ImmersiveVr);
    fixture.engine().getClient<haylen::xr::RuntimesClient>().add(runtime.getClient(), test::Owners::make(fixture.engine()));
    const haylen::xr::SessionClient::Location held{.tracked = true, .pose = {.position = {0.2F, 1.4F, -0.3F}, .orientation = math::Quat::identity()}};
    runtime.inputs = {{.state = {.id = 5, .handedness = haylen::xr::Session::Handedness::Right, .targetRayMode = haylen::xr::Session::TargetRayMode::TrackedPointer, .aim = held, .hasGrip = true, .grip = held}, .profile = ""}};
    // clang-format off
    fixture.runLua(R"(
        xr, async, graphics3d = require('haylen.xr'), require('async'), require('haylen.graphics3d')
        nodesWorld = require('haylen.nodes').newWorld()
        world = graphics3d.renderWorld(nodesWorld)
        camera = graphics3d.newCamera()
        controllers = graphics3d.newXrControllers(world, {rayLength = 4, beams = false})
        async.spawn(function() session = xr.requestSessionAsync({mode = 'immersiveVr'}):await() end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&runtime] { return runtime.getSession() != nullptr; }));
    test::TestXrRuntime::Session* provided = runtime.getSession();
    ASSERT_NE(provided, nullptr);
    provided->report(haylen::xr::Session::State::Focused);
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return session ~= nil and #session.inputSources") == "1"; }));
    fixture.runLua("controllers:update(session, camera)");
    EXPECT_EQ(fixture.lua("local ray = controllers.rays[1] return ray.source .. ' ' .. ray.ray.length .. ' ' .. tostring(ray.hit) .. ' ' .. tostring(controllers.beams) .. ' ' .. world.size"), "5 4.0 nil false 10");
    // The listeners of the rays hear a press on the call that updates the controllers, whose caller hears their errors.
    fixture.runLua("heard = {} controllers:on('press', function(event) heard[#heard + 1] = event.type .. ' ' .. event.source .. ' ' .. event.button .. ' ' .. tostring(event.instance) end)");
    fixture.runLua("controllers:on('release', function() error('Released.') end)");
    runtime.inputs[0].state.buttons = haylen::xr::Session::kTrigger;
    fixture.frames(1);
    fixture.runLua("controllers:update(session, camera)");
    EXPECT_EQ(fixture.lua("return table.concat(heard, ',')"), "press 5 trigger nil");
    runtime.inputs[0].state.buttons = 0;
    fixture.frames(1);
    EXPECT_NE(fixture.lua("local ok, message = pcall(controllers.update, controllers, session, camera) return tostring(message)").find("Released."), std::string::npos);
    EXPECT_NE(fixture.lua("local ok, message = pcall(controllers.on, controllers, 'hover', function() end) return message"), "");
    fixture.runLua("controllers.models = false controllers.rayLength = 2 controllers:update(session, camera)");
    EXPECT_EQ(fixture.lua("return tostring(controllers.models) .. ' ' .. controllers.rays[1].ray.length"), "false 2.0");
    EXPECT_NE(fixture.lua("controllers.rayLength = 0").find("The rays of the controllers need a length in meters above 0."), std::string::npos);
    EXPECT_EQ(fixture.lua("controllers.beams = true return tostring(controllers.beams)"), "true");
    fixture.runLua("session:close()");
    provided->report(haylen::xr::Session::State::Ended);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// The options of the controllers and the hands change after they are made.
TEST_F(XrTest, ChangesTheOptionsOfTheControllersAndTheHands) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        local graphics3d, m = require('haylen.graphics3d'), require('haylen.math')
        local world = graphics3d.renderWorld(require('haylen.nodes').newWorld())
        local red, green = m.color(1, 0, 0, 0.5), m.color(0, 1, 0)
        local changes = {
            {graphics3d.newXrControllers(world), {rayLayers = 2, layers = 4, color = red, activeColor = green, beamColor = red}},
            {graphics3d.newXrHands(world), {layers = 4, color = red, activeColor = green}},
        }

        for _, change in ipairs(changes) do
            local target, values = change[1], change[2]
            for name, value in pairs(values) do
                target[name] = value
            end

            for name, value in pairs(values) do
                assert(target[name] == value, name)
            end
        end
    )");
    // clang-format on
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// The button of the UI that enters XR tells what the device runs and hears a press as any button.
TEST_F(XrTest, EntersThroughTheButtonOfTheUi) {
    test::TestXrRuntime runtime;
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        ui, heard = require('haylen.ui'), {}
        function hear(event) heard[#heard + 1] = event.name .. (event.code and ' ' .. event.code or '') end
        gui = ui.mount(ui.column{ui.xrButton{id = 'enter', mode = 'immersiveVr', optional = {'handTracking'}, width = 200, height = 50, onEnter = hear, onExit = hear, onFail = hear}})
    )");
    // clang-format on
    fixture.frames(3);
    EXPECT_EQ(fixture.lua("local button = gui:get('enter') return button.mode .. ' ' .. button.optional[1]"), "immersiveVr handTracking");
    EXPECT_NE(fixture.lua("ui.mount(ui.xrButton{mode = 'inline'})").find("mode"), std::string::npos);

    runtime.grant(haylen::xr::Session::Mode::ImmersiveVr);
    fixture.engine().getClient<haylen::xr::RuntimesClient>().add(runtime.getClient(), test::Owners::make(fixture.engine()));
    fixture.runLua("require('haylen.xr').requestSessionAsync({mode = 'immersiveVr'}):catch(function() end)");
    ASSERT_NE(runtime.getSession(), nullptr);
    runtime.getSession()->report(haylen::xr::Session::State::Focused);
    fixture.frames(2);
    runtime.getSession()->report(haylen::xr::Session::State::Ended);
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return table.concat(heard, ', ')"), "enter, exit");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// Every property of a rig that an app writes reads back as it was written.
TEST_F(XrTest, WritesThePropertiesOfARig) {
    test::LuaFixture fixture;
    // clang-format off
    EXPECT_EQ(fixture.lua(R"(
        local rig, kept, wrong = require('haylen.xr').newRig(), {}, {}
        local values = {turning = 'smooth', snapAngle = 0.5, turnSpeed = 1.25, moveSpeed = 3.5, eyeHeight = 1.75, position = require('haylen.math').vec3(1, 2, 3), yaw = 0.75, heightOffset = -0.5, reducedMotion = true}
        for name, value in pairs(values) do
            rig[name] = value
        end
        for name, value in pairs(values) do
            table.insert(rig[name] == value and kept or wrong, name)
        end
        return #kept .. ' ' .. table.concat(wrong, ' ')
    )"), "9 ");
    // clang-format on
}

// A rig carries the session through the world around the head that the session reads, and the bounds of the area arrive with their event and measure a point of the session.
TEST_F(XrTest, MovesARigAroundTheHeadAndMeasuresTheBoundsOfTheArea) {
    test::TestXrRuntime runtime;
    test::LuaFixture fixture;
    runtime.grant(haylen::xr::Session::Mode::ImmersiveVr);
    fixture.engine().getClient<haylen::xr::RuntimesClient>().add(runtime.getClient(), test::Owners::make(fixture.engine()));
    // clang-format off
    fixture.runLua(R"(
        xr, async, events, m = require('haylen.xr'), require('async'), require('haylen.events'), require('haylen.math')
        areas = {}
        events.on('xrBoundsChanged', function(changed) areas[#areas + 1] = changed.area end)
        rig = xr.newRig({eyeHeight = 1.2, turning = 'smooth', reducedMotion = false})
        async.spawn(function() session = xr.requestSessionAsync({mode = 'immersiveVr'}):await() end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&runtime] { return runtime.getSession() != nullptr; }));
    test::TestXrRuntime::Session* provided = runtime.getSession();
    ASSERT_NE(provided, nullptr);
    provided->report(haylen::xr::Session::State::Focused);
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return session ~= nil and session.viewer ~= nil") == "true"; }));
    // clang-format off
    fixture.runLua(R"(
        function describe(head)
            return string.format('%.2f %.2f %.2f', head.position.x, head.position.y, head.position.z)
        end
        rig:teleport(session, m.vec3(5, 2, 5), 0)
        teleported = describe(rig:viewer(session))
        rig:calibrateHeight(session)
        calibrated = describe(rig:viewer(session))
        rig:updateTurn(session, 1, 1)
        rig:update(0.1)
        turned = describe(rig:viewer(session)) .. string.format(' %.2f %.2f', rig.yaw, rig.vignette)
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return teleported"), "5.00 3.60 5.00");
    EXPECT_EQ(fixture.lua("return calibrated"), "5.00 3.20 5.00");
    EXPECT_EQ(fixture.lua("return turned"), "5.00 3.20 5.00 -1.57 0.40");
    EXPECT_EQ(fixture.lua("return string.format('%.2f %s %s', rig.heightOffset, rig.turning, tostring(rig.reducedMotion))"), "-0.40 smooth false");
    EXPECT_NE(fixture.lua("rig.vignetteStrength = 2").find("The \"vignetteStrength\" of a rig of XR is a strength from 0 to 1."), std::string::npos);

    runtime.bounds = {{-1.0F, -1.0F}, {1.0F, -1.0F}, {1.0F, 1.0F}, {-1.0F, 1.0F}};
    provided->reportBounds();
    EXPECT_EQ(fixture.lua("return #session.bounds .. ' ' .. areas[1] .. ' ' .. session:boundsDistance(m.vec3(0, 1.6, 0.5))"), "4 4.0 0.5");
    fixture.runLua("session:close()");
    provided->report(haylen::xr::Session::State::Ended);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// What an extension tracks reaches the session as hands with their joints by name, which a render world draws, planes, meshes whose indices count from 1 and anchors, each with its event, and an anchor of the app stays where the app put it on a runtime that tracks no anchors.
TEST_F(XrTest, ReadsWhatTheExtensionsTrackAndKeepsTheAnchorsOfTheApp) {
    test::TestXrRuntime runtime;
    test::TestXrExtension extension;
    test::LuaFixture fixture;
    runtime.grant(haylen::xr::Session::Mode::ImmersiveAr);
    fixture.engine().getClient<haylen::xr::RuntimesClient>().add(runtime.getClient(), test::Owners::make(fixture.engine()));
    fixture.engine().getClient<haylen::xr::ExtensionsClient>().add(extension.getClient(), test::Owners::make(fixture.engine()));
    // clang-format off
    fixture.runLua(R"(
        xr, async, events, m = require('haylen.xr'), require('async'), require('haylen.events'), require('haylen.math')
        heard, owner = {}, {}
        events.on('xrPlaneChanged', function(changed) heard[#heard + 1] = 'plane ' .. changed.change end)
        events.on('xrHandChanged', function(changed) heard[#heard + 1] = changed.handedness .. ' ' .. tostring(changed.tracked) end)
        events.on('xrAnchorChanged', function(changed) heard[#heard + 1] = 'anchor ' .. changed.change end)
        async.spawn(function() session = xr.requestSessionAsync({mode = 'immersiveAr'}):await() end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&runtime] { return runtime.getSession() != nullptr; }));
    test::TestXrRuntime::Session* provided = runtime.getSession();
    ASSERT_NE(provided, nullptr);
    provided->report(haylen::xr::Session::State::Focused);
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return session ~= nil and #session.planes") == "1"; }));
    EXPECT_EQ(fixture.lua("return table.concat(session.features, ' ') .. ', ' .. table.concat(session.blendModes, ' ') .. ', ' .. session.blendMode"), "planeDetection handTracking, opaque additive alphaBlend, opaque");
    fixture.runLua("session.blendMode = 'alphaBlend'");
    EXPECT_EQ(fixture.lua("return session.blendMode"), "alphaBlend");
    EXPECT_EQ(fixture.lua("local left, right = session.hands[1], session.hands[2] return left.handedness .. ' ' .. tostring(left.tracked) .. ' ' .. right.handedness .. ' ' .. right.pinch .. string.format(' %.2f %.2f', right.joints.littleTip.position.x, right.joints.littleTip.position.z) .. string.format(' %.3f', right.joints.wrist.radius)"), "left false right 0.5 0.25 -0.30 0.008");
    EXPECT_EQ(fixture.lua("local plane = session.planes[1] return plane.id .. ' ' .. plane.label .. ' ' .. plane.alignment .. ' ' .. #plane.polygon .. ' ' .. tostring(plane.polygon[3])"), "1 floor horizontal 4 Vec2(1.0, 1.0)");
    EXPECT_EQ(fixture.lua("local mesh = session.sceneMeshes[1] return mesh.label .. ' ' .. #mesh.positions .. ' ' .. mesh.positions[4] .. ' ' .. table.concat(mesh.indices, ' ')"), "wall 9 1.0 1 2 3");
    EXPECT_EQ(fixture.lua("local anchor = session.anchors[1] return #session.anchors .. ' ' .. anchor.persistentId .. ' ' .. tostring(anchor.addedByApp) .. ' ' .. tostring(anchor.position)"), "1 kitchen false Vec3(2.0, 0.0, -1.0)");
    EXPECT_NE(fixture.lua("session.anchors[1]:remove()").find("which takes it out itself."), std::string::npos);

    fixture.runLua("graphics3d = require('haylen.graphics3d') world = graphics3d.renderWorld(require('haylen.nodes').newWorld()) hands = graphics3d.newXrHands(world, {bones = false}) hands:update(session, graphics3d.newCamera())");
    EXPECT_EQ(fixture.lua("return world.size .. ' ' .. tostring(hands.joints) .. ' ' .. tostring(hands.bones)"), "100 true false");
    EXPECT_EQ(fixture.lua("hands.joints = false hands.bones = true return tostring(hands.joints) .. ' ' .. tostring(hands.bones)"), "false true");
    EXPECT_NE(fixture.lua("graphics3d.newXrHands(world, {rays = true})").find("Unknown option \"rays\"."), std::string::npos);

    fixture.runLua("placed = session:addAnchor({position = m.vec3(0, 1, -2), owner = owner})");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return #session.anchors .. ' ' .. tostring(placed.addedByApp) .. ' ' .. tostring(placed.tracked) .. ' ' .. tostring(placed.position)"), "2 true true Vec3(0.0, 1.0, -2.0)");
    EXPECT_NE(fixture.lua("session:addAnchor({scale = 2})").find("Unknown option \"scale\"."), std::string::npos);
    fixture.runLua("owner = nil collectgarbage()");
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return #session.anchors") == "1"; }));
    EXPECT_EQ(fixture.lua("return tostring(placed.removed) .. ', ' .. table.concat(heard, ', ')"), "true, right true, plane added, anchor added, anchor added, anchor removed");
    fixture.runLua("session:close()");
    provided->report(haylen::xr::Session::State::Ended);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// The body and the face that a runtime tracks reach a script by the names of their joints and expressions, with an event as each one is found.
TEST_F(XrTest, ReadsTheBodyAndTheFaceOfThePersonByName) {
    test::TestXrRuntime runtime;
    test::LuaFixture fixture;
    runtime.grant(haylen::xr::Session::Mode::ImmersiveVr);
    std::vector<HaylenXrTrackingBodyJoint> joints(haylen::xr::Body::kJoints, haylen::xr::TrackingClient::BodyJoint::toC({}));
    joints[static_cast<std::size_t>(haylen::xr::Body::Joint::LeftHand)] = haylen::xr::TrackingClient::BodyJoint::toC({.location = {.tracked = true, .pose = {.position = haylen::math::Vec3{-0.75F, 1.5F, 0.0F}, .orientation = haylen::math::Quat::identity()}}, .confidence = 0.5F});
    std::vector<float> weights(haylen::xr::Face::kExpressions, 0.0F);
    weights[static_cast<std::size_t>(haylen::xr::Face::Expression::MouthSmileLeft)] = 0.75F;
    // clang-format off
    runtime.track = [&](const haylen::xr::TrackingClient& tracking) {
        tracking.setBody(joints);
        tracking.setFace({.location = {.tracked = true, .pose = {.position = haylen::math::Vec3{0.0F, 1.5F, 0.0F}, .orientation = haylen::math::Quat::identity()}}, .upperConfidence = 1.0F, .lowerConfidence = 0.5F}, weights);
    };
    fixture.engine().getClient<haylen::xr::RuntimesClient>().add(runtime.getClient(), test::Owners::make(fixture.engine()));
    fixture.runLua(R"(
        xr, async, events = require('haylen.xr'), require('async'), require('haylen.events')
        heard = {}
        events.on('xrBodyChanged', function(changed) heard[#heard + 1] = 'body ' .. tostring(changed.tracked) end)
        events.on('xrFaceChanged', function(changed) heard[#heard + 1] = 'face ' .. tostring(changed.tracked) end)
        async.spawn(function() session = xr.requestSessionAsync({mode = 'immersiveVr'}):await() end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&runtime] { return runtime.getSession() != nullptr; }));
    test::TestXrRuntime::Session* provided = runtime.getSession();
    ASSERT_NE(provided, nullptr);
    provided->report(haylen::xr::Session::State::Focused);
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return session ~= nil and session.body.tracked and session.face.tracked") == "true"; }));
    EXPECT_EQ(fixture.lua("local hand = session.body.joints.leftHand return tostring(hand.tracked) .. ' ' .. tostring(hand.position) .. ' ' .. hand.confidence .. ' ' .. tostring(session.body.joints.hips.tracked)"), "true Vec3(-0.75, 1.5, 0.0) 0.5 false");
    EXPECT_EQ(fixture.lua("local face = session.face return tostring(face.location.position) .. ' ' .. face.upperConfidence .. ' ' .. face.lowerConfidence .. ' ' .. face.expressions.mouthSmileLeft .. ' ' .. face.expressions.jawOpen"), "Vec3(0.0, 1.5, 0.0) 1.0 0.5 0.75 0.0");
    EXPECT_EQ(fixture.lua("return table.concat(heard, ', ')"), "body true, face true");
    fixture.runLua("session:close()");
    provided->report(haylen::xr::Session::State::Ended);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// A runtime of augmented reality shows the app the image of its camera, the light around the person and the depth of the room, and the hit tests of the app look ahead from the head by default and hold where their ray meets a plane.
TEST_F(XrTest, CastsHitTestsAndReadsTheCameraLightAndDepthOfAPhone) {
    test::TestXrRuntime runtime;
    test::LuaFixture fixture;
    runtime.grant(haylen::xr::Session::Mode::ImmersiveAr);
    runtime.findsSurfaces = true;
    fixture.engine().getClient<haylen::xr::RuntimesClient>().add(runtime.getClient(), test::Owners::make(fixture.engine()));
    const std::vector<std::byte> pixels(8, std::byte{0x80});
    const std::vector<std::uint16_t> millimeters{1500, 0, 2000, 250};
    const std::vector<HaylenVec3> harmonics(9, HaylenVec3{.x = 0.5F, .y = 0.5F, .z = 0.5F});
    const haylen::xr::Session::Pose floor{.position = haylen::math::Vec3{0.0F, -1.5F, -1.0F}, .orientation = haylen::math::Quat::identity()};
    const std::vector<HaylenVec2> outline{{.x = -1.0F, .y = -1.0F}, {.x = 1.0F, .y = -1.0F}, {.x = 0.0F, .y = 1.0F}};
    // clang-format off
    runtime.track = [&](const haylen::xr::TrackingClient& tracking) {
        tracking.setPlane({.id = 5, .pose = floor, .alignment = haylen::xr::TrackingClient::PlaneAlignment::Horizontal, .label = "floor"}, outline);
        tracking.setCameraPixels({.view = 0, .u = haylen::math::Vec3{1.0F, 0.0F, 0.0F}, .v = haylen::math::Vec3{0.0F, 1.0F, 0.0F}}, {.pixels = pixels, .width = 2, .height = 1, .stride = 8});
        tracking.setLight({.ambientIntensity = 400.0F, .ambientColor = haylen::math::Color::white(), .mainIntensity = 20000.0F, .mainColor = haylen::math::Color::white(), .mainDirection = haylen::math::Vec3{0.0F, -2.0F, 0.0F}}, harmonics);
        tracking.setDepth({.view = 0, .pixels = std::as_bytes(std::span(millimeters)), .width = 2, .height = 2, .stride = 4, .unit = haylen::xr::TrackingClient::DepthUnit::Millimeters, .u = haylen::math::Vec3{1.0F, 0.0F, 0.0F}, .v = haylen::math::Vec3{0.0F, 1.0F, 0.0F}});
        const std::vector<HaylenXrTrackingHit> hits{haylen::xr::TrackingClient::Hit::toC({.pose = floor, .distance = 1.5F, .kind = haylen::xr::SessionClient::HitKind::Plane, .plane = 5})};
        for (const auto& [number, cast] : runtime.getSession()->getHitTests()) {
            tracking.setHits(number, hits);
        }
    };
    fixture.runLua(R"(
        xr, async, m = require('haylen.xr'), require('async'), require('haylen.math')
        owner = {}
        async.spawn(function() session = xr.requestSessionAsync({mode = 'immersiveAr'}):await() end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&runtime] { return runtime.getSession() != nullptr; }));
    test::TestXrRuntime::Session* provided = runtime.getSession();
    ASSERT_NE(provided, nullptr);
    provided->report(haylen::xr::Session::State::Focused);
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return session ~= nil and #session.cameras") == "1"; }));

    EXPECT_EQ(fixture.lua("local camera = session.cameras[1] return camera.view .. ' ' .. camera.texture.width .. 'x' .. camera.texture.height"), "1 2x1");
    EXPECT_EQ(fixture.lua("local light = session.light return light.ambientIntensity .. ' ' .. light.mainIntensity .. ' ' .. tostring(light.mainDirection) .. ' ' .. #light.harmonics"), "400.0 20000.0 Vec3(0.0, -1.0, 0.0) 9");
    EXPECT_EQ(fixture.lua("local depth = session.depths[1] return depth.view .. ' ' .. depth.width .. 'x' .. depth.height .. ' ' .. session:depthAt(0.25, 0.75) .. ' ' .. session:depthAt(0.75, 0.25) .. ' ' .. tostring(session:depthAt(0.5, 0.5, 2))"), "1 2x2 2.0 0.0 nil");

    fixture.runLua("ahead = session:addHitTest({owner = owner}) floorOnly = session:addHitTest({space = 'localFloor', origin = m.vec3(0, 1, 0), direction = m.vec3(0, -1, 0), kinds = {'plane'}})");
    EXPECT_EQ(fixture.lua("return ahead.space .. ' ' .. tostring(ahead.direction) .. ' ' .. table.concat(ahead.kinds, ' ') .. ', ' .. floorOnly.space .. ' ' .. table.concat(floorOnly.kinds, ' ') .. ' ' .. #session.hitTests"), "viewer Vec3(0.0, 0.0, -1.0) plane point mesh depth, localFloor plane 2");
    EXPECT_NE(fixture.lua("session:addHitTest({kinds = {}})").find("at least one of planes"), std::string::npos);
    EXPECT_NE(fixture.lua("session:addHitTest({kinds = {'surface'}})").find("at least one of planes"), std::string::npos);
    EXPECT_NE(fixture.lua("session:addHitTest({length = 2})").find("Unknown option \"length\"."), std::string::npos);
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("local hit = ahead.hits[1] return #ahead.hits .. ' ' .. hit.kind .. ' ' .. hit.distance .. ' ' .. tostring(hit.plane == session.planes[1].id) .. ' ' .. tostring(hit.position)"), "1 plane 1.5 true Vec3(0.0, -1.5, -1.0)");

    fixture.runLua("floorOnly:remove() owner = nil collectgarbage()");
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return #session.hitTests") == "0"; }));
    EXPECT_EQ(fixture.lua("return tostring(ahead.removed) .. ' ' .. #ahead.hits .. ' ' .. tostring(floorOnly.removed)"), "true 0 true");
    fixture.runLua("session:close()");
    provided->report(haylen::xr::Session::State::Ended);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

} // namespace haylen::lua::xr
