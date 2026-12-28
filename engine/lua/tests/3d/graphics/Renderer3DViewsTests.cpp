#include <gtest/gtest.h>

#include <chrono>
#include <string>

#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/core/Engine.hpp"
#include "support/GiveUpCheck.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::graphics3d {

// Draws the views of group cameras, mirrors, refractors, portals and panoramas, and prepares worlds, from Lua, on the headless engine.
class Renderer3DViewsTest : public ::testing::Test {
  protected:
    void SetUp() override {
        // clang-format off
        fixture.runLua(R"(
            m = require('haylen.math')
            graphics3d = require('haylen.graphics3d')
            mesh = graphics3d.newMesh({positions = {m.vec3(-1, -1, 0), m.vec3(1, -1, 0), m.vec3(0, 1, 0)}, indices = {1, 2, 3}})
            nodesWorld = require('haylen.nodes').newWorld()
            world = graphics3d.renderWorld(nodesWorld)
            world:add({mesh = mesh, materials = {graphics3d.newMaterial()}})
            camera = graphics3d.newCamera({position = m.vec3(0.5, 0, 3)})
            wall = {lowerLeft = m.vec3(-1, -1, 0), lowerRight = m.vec3(1, -1, 0), upperLeft = m.vec3(-1, 1, 0)}
            f = function(...) local parts = {} for _, value in ipairs({...}) do parts[#parts + 1] = string.format('%.2f', value) end return table.concat(parts, ' ') end
        )");
        // clang-format on
        ASSERT_TRUE(fixture.readShaders3D());
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    // Runs the Lua body inside the render hook of a scene for one frame and returns the first error, or `nil`.
    std::string render(const std::string& body) {
        lua("require('haylen.scene').clear() renderError = nil require('haylen.scene').push({render = function() local ok, message = pcall(function() " + body + " end) if not ok then renderError = message end end})");
        fixture.frames(1);
        return lua("return tostring(renderError)");
    }

    test::LuaFixture fixture;
};

// The subcameras of a group camera draw a view each through the sight of the group, and the group refuses what it cannot draw.
TEST_F(Renderer3DViewsTest, DrawsTheSubcamerasOfAGroupCamera) {
    // clang-format off
    fixture.runLua(R"(
        left = graphics3d.newCamera({position = m.vec3(0, 0, 5), viewport = {x = 0, y = 0, width = 0.5, height = 1}})
        right = graphics3d.newCamera({position = m.vec3(0, 0, 5), viewport = {x = 0.5, y = 0, width = 0.5, height = 1}})
        group = graphics3d.newCamera({position = m.vec3(0, 0, 5)})
    )");
    // clang-format on
    EXPECT_EQ(render("graphics3d.renderGroup(world, group, {left, right}, {order = 1})"), "nil");
    EXPECT_EQ(fixture.engine().getService<haylen::graphics3d::Renderer3D>().getStats().views, 2U);

    EXPECT_NE(render("graphics3d.renderGroup(world, group, {})").find("A group camera draws from 1 to 16 subcameras."), std::string::npos);
    EXPECT_NE(render("local many = {} for index = 1, 17 do many[index] = left end graphics3d.renderGroup(world, group, many)").find("A group camera draws from 1 to 16 subcameras."), std::string::npos);
    EXPECT_NE(render("graphics3d.renderGroup(world, group, {left, 'right'})").find("Every subcamera of a group camera must be a camera."), std::string::npos);
    EXPECT_NE(render("graphics3d.renderGroup(world, group, {left}, {orders = 1})").find("Unknown option \"orders\"."), std::string::npos);
}

// The views of an XR session draw through the camera that places the session in the world, the mirror draws the first view again into the window, and a stereo camera or an unknown option is refused.
TEST_F(Renderer3DViewsTest, DrawsTheViewsOfAnXrSession) {
    // clang-format off
    fixture.runLua(R"(
        xr, async = require('haylen.xr'), require('async')
        async.spawn(function() session = xr.requestSessionAsync({mode = 'inline'}):await() end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([this] { return lua("return session ~= nil and session.shown") == "true"; }));
    const haylen::graphics3d::Renderer3D& renderer = fixture.engine().getService<haylen::graphics3d::Renderer3D>();
    EXPECT_EQ(render("graphics3d.renderSession(world, session, camera)"), "nil");
    EXPECT_EQ(renderer.getStats().views, 1U);
    EXPECT_EQ(render("graphics3d.renderSession(world, session, camera, {order = 1, mirror = true})"), "nil");
    EXPECT_EQ(renderer.getStats().views, 2U);

    EXPECT_NE(render("graphics3d.renderSession(world, session, camera, {mirrored = true})").find("Unknown option \"mirrored\"."), std::string::npos);
    EXPECT_NE(render("camera.stereo = {eyeSeparation = 0.06} graphics3d.renderSession(world, session, camera)").find("so it takes no stereo."), std::string::npos);
    lua("session:close()");
}

// A mirror, a refractor and a portal each give a camera of the screen projection that looks through the surface, or nil for a camera behind it, and refuse what they cannot look through.
TEST_F(Renderer3DViewsTest, MakesTheCamerasOfMirrorsRefractorsAndPortals) {
    EXPECT_EQ(lua("local mirrored = graphics3d.reflect(camera, wall) return mirrored.projection .. ' ' .. f(mirrored.position.x, mirrored.position.z, mirrored.screen.lowerLeft.x) .. ' ' .. tostring(mirrored.obliquePlane ~= nil)"), "screen 0.50 -3.00 1.00 true");
    EXPECT_EQ(lua("local seen = graphics3d.refract(camera, wall, 1.5) return f(seen.position.z, seen.screen.lowerLeft.x)"), "4.50 -1.00");
    EXPECT_EQ(lua("local exit = {lowerLeft = m.vec3(10, -2, 2), lowerRight = m.vec3(10, -2, -2), upperLeft = m.vec3(10, 2, 2)} local out = graphics3d.throughPortal(camera, wall, exit) return f(out.position.x, out.position.y, out.position.z)"), "4.00 0.00 1.00");
    EXPECT_EQ(lua("local mirrored = graphics3d.reflect(camera, m.plane3d(m.vec3(0, 1, 0), -2)) return mirrored.projection .. ' ' .. f(mirrored.position.x, mirrored.position.y, mirrored.position.z)"), "perspective 0.50 -4.00 3.00");
    EXPECT_EQ(lua("camera.position = m.vec3(0, 0, -2) return tostring(graphics3d.reflect(camera, wall))"), "nil");

    EXPECT_NE(lua("graphics3d.reflect(camera, {lowerLeft = m.vec3(0, 0, 0), lowerRight = m.vec3(1, 0, 0)})").find("A surface needs the three corners \"lowerLeft\", \"lowerRight\" and \"upperLeft\"."), std::string::npos);
    EXPECT_NE(lua("graphics3d.reflect(camera, {lowerLeft = m.vec3(0, 0, 0), lowerRight = m.vec3(1, 0, 0), upperLeft = m.vec3(0, 1, 0), upperRight = m.vec3(1, 1, 0)})").find("Unknown option \"upperRight\"."), std::string::npos);
    EXPECT_NE(lua("graphics3d.refract(camera, wall, 0)").find("The index of refraction of a surface must be a finite number above 0."), std::string::npos);
    EXPECT_NE(lua("camera.projection = 'orthographic' graphics3d.reflect(camera, wall)").find("must have a perspective"), std::string::npos);
}

// A panorama draws every direction around the camera over the next frames and resolves with an image in its layout, while its options take their checks.
TEST_F(Renderer3DViewsTest, CapturesAPanoramaInItsLayout) {
    // clang-format off
    fixture.runLua(R"(
        async = require('async')
        async.spawn(function()
            local sphere = graphics3d.capturePanoramaAsync(world, camera, {size = 8}):await()
            local cube = graphics3d.capturePanoramaAsync(world, camera, {layout = 'cube', size = 4}):await()
            done = string.format('%dx%d %d %dx%d', sphere.image.width, sphere.image.height, sphere.tiles, cube.image.width, cube.image.height)
        end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([this] { return lua("return done") != "nil" || fixture.engine().getError() != nullptr; }, std::chrono::seconds(60)));
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    EXPECT_EQ(lua("return done"), "16x8 6 24x4");
    EXPECT_NE(lua("graphics3d.capturePanoramaAsync(world, camera, {layout = 'sphere'})").find("sphere"), std::string::npos);
    EXPECT_NE(lua("graphics3d.capturePanoramaAsync(world, camera, {size = 0})").find("The size of a panorama must be from 1 to 8192 pixels"), std::string::npos);
    EXPECT_NE(lua("graphics3d.capturePanoramaAsync(world, camera, {quality = 1})").find("Unknown option \"quality\"."), std::string::npos);
}

// A sky draws the faces of a cube in the next frame and resolves with the environment that holds them as a sky of faces, while its options take their checks.
TEST_F(Renderer3DViewsTest, CapturesASkyIntoAnEnvironment) {
    // clang-format off
    fixture.runLua(R"(
        async = require('async')
        lighting3d = require('haylen.lighting3d')
        garage = lighting3d.newEnvironment({sky = 'studio'})
        async.spawn(function()
            local captured = graphics3d.captureSkyAsync(world, camera, garage, {resolution = 4}):await()
            done = string.format('%s %s %d %dx%d', tostring(captured == garage), captured.sky, #captured.faces, captured.faces[1].width, captured.faces[6].height)
        end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([this] { return lua("return done") != "nil" || fixture.engine().getError() != nullptr; }, std::chrono::seconds(60)));
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    EXPECT_EQ(lua("return done"), "true faces 6 4x4");
    EXPECT_NE(lua("graphics3d.captureSkyAsync(world, camera, garage, {resolution = 0})").find("The resolution of a captured sky must be from 1 to 2048 pixels."), std::string::npos);
    EXPECT_NE(lua("graphics3d.captureSkyAsync(world, camera, garage, {size = 4})").find("Unknown option \"size\"."), std::string::npos);
}

// A bake resolves with the impostor of a mesh whose last level of detail it draws, rejects once it is cancelled, and says at the call what it cannot bake.
TEST_F(Renderer3DViewsTest, BakesTheImpostorOfAMeshAsItsLastLevel) {
    // clang-format off
    fixture.runLua(R"(
        haylen, async = require('haylen'), require('async')
        data, slot = graphics3d.meshTools.addImpostorLevel(graphics3d.primitives.box({size = m.vec3(1, 1, 1)}), {screenSize = 0.1})
        box = graphics3d.newMesh(data)
        paint = graphics3d.newMaterial()
        async.spawn(function()
            local impostor = graphics3d.bakeImpostorAsync(box, {paint}, {views = 4, viewSize = 16}):await()
            materials = {paint}
            materials[slot] = impostor.material
            world:add({mesh = box, materials = materials})
            done = string.format('%d %d %s', slot, #box.lods, tostring(impostor.mesh.sphere.radius > 0))
        end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([this] { return lua("return done") != "nil" || fixture.engine().getError() != nullptr; }, std::chrono::seconds(60)));
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    EXPECT_EQ(lua("return done"), "2 1 true");

    // clang-format off
    fixture.runLua(R"(
        cancellation = haylen.newCancellation()
        graphics3d.bakeImpostorAsync(box, {paint}, {cancel = cancellation}):catch(function(_, failure) cancelled = failure.code end)
        cancellation:cancel()
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([this] { return lua("return cancelled") != "nil"; }, std::chrono::seconds(60)));
    EXPECT_EQ(lua("return cancelled"), "cancelled");

    EXPECT_NE(lua("graphics3d.bakeImpostorAsync(box, {paint}, {viewSize = 100})").find("The size of a view of an impostor is a power of two from 16 to 512 pixels, but it is 100."), std::string::npos);
    EXPECT_NE(lua("graphics3d.bakeImpostorAsync(box, {graphics3d.newMaterial({alphaMode = 'blend'})})").find("so it takes no material that shows what lies behind it."), std::string::npos);
    EXPECT_NE(lua("graphics3d.meshTools.addImpostorLevel(data, {screenSize = 0.1})").find("The screen size of the level of an impostor"), std::string::npos);
}

// A bake of a lightmap resolves with the light that an image takes, for an instance as for the component of a node, tells its progress until then, rejects once it is cancelled, and takes the lights of its own world alone.
TEST_F(Renderer3DViewsTest, BakesTheLightmapOfAnInstance) {
    // clang-format off
    fixture.runLua(R"(
        haylen, async = require('haylen'), require('async')
        floor = graphics3d.newMesh(graphics3d.meshTools.unwrap(graphics3d.primitives.plane({size = m.vec2(4, 4)}), {resolution = 64}).mesh, {dynamic = true})
        paint = graphics3d.newMaterial()
        instance = world:add({mesh = floor, materials = {paint}})
        lamp = world:addLight({type = 'point', position = m.vec3(0, 1, 0)})
        tree = require('haylen.nodes3d').tree(nodesWorld)
        component = tree:add({name = 'Floor'}):addComponent('mesh3d')
        light = tree:add({name = 'Lamp'}):addComponent('light3d', {type = 'point'})
        graphics3d.setMesh(component, floor, {paint})
        share = -1
    )");
    // clang-format on
    fixture.frames(1);
    // clang-format off
    fixture.runLua(R"(
        async.spawn(function()
            local map = graphics3d.bakeLightmapAsync(instance, function(value) share = math.max(share, value) end, {width = 8, height = 4, samples = 16, baked = {lamp}, realTime = {light}}):await()
            local image = graphics3d.meshTools.encodeLightmap(map)
            local own = graphics3d.bakeLightmapAsync(component, nil, {width = 4, height = 4, samples = 16}):await()
            done = string.format('%dx%d %dx%d %d', map.width, map.height, image.width, image.height, #own.light)
        end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([this] { return lua("return done") != "nil" || fixture.engine().getError() != nullptr; }, std::chrono::seconds(60)));
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    EXPECT_EQ(lua("return done"), "8x4 8x4 64");
    EXPECT_EQ(lua("return tostring(share >= 0 and share <= 1)"), "true");

    // clang-format off
    fixture.runLua(R"(
        cancellation = haylen.newCancellation()
        graphics3d.bakeLightmapAsync(instance, nil, {width = 8, height = 8, cancel = cancellation}):catch(function(_, failure) cancelled = failure.code end)
        cancellation:cancel()
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([this] { return lua("return cancelled") != "nil"; }, std::chrono::seconds(60)));
    EXPECT_EQ(lua("return cancelled"), "cancelled");

    EXPECT_NE(lua("local other = graphics3d.renderWorld(require('haylen.nodes').newWorld()) graphics3d.bakeLightmapAsync(instance, nil, {width = 8, height = 8, baked = {other:addLight({})}})").find("This light belongs to another render world."), std::string::npos);
    EXPECT_NE(lua("graphics3d.bakeLightmapAsync(instance, nil, {width = 8, height = 8, realTime = {paint}})").find("must hold lights"), std::string::npos);
    EXPECT_NE(lua("graphics3d.bakeLightmapAsync(tree:add({}):addComponent('mesh3d'), nil, {width = 8, height = 8})").find("wait for the next frame."), std::string::npos);
}

// A preparation resolves once the pipelines of the world are ready, rejects once it is cancelled, and refuses an option it does not know.
TEST_F(Renderer3DViewsTest, PreparesAWorldAheadOfItsViews) {
    // clang-format off
    fixture.runLua(R"(
        haylen = require('haylen')
        async = require('async')
        async.spawn(function()
            graphics3d.prepareAsync(world, camera):await()
            done = 'ready ' .. tostring(graphics3d.capturing())
        end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([this] { return lua("return done") != "nil" || fixture.engine().getError() != nullptr; }, std::chrono::seconds(60)));
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    EXPECT_EQ(lua("return done"), "ready false");

    // clang-format off
    fixture.runLua(R"(
        cancellation = haylen.newCancellation()
        graphics3d.prepareAsync(world, camera, {cancel = cancellation}):catch(function(_, failure) code = failure.code end)
        cancellation:cancel()
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([this] { return lua("return code") != "nil"; }, std::chrono::seconds(60)));
    EXPECT_EQ(lua("return code"), "cancelled");
    EXPECT_NE(lua("graphics3d.prepareAsync(world, camera, {frames = 4})").find("Unknown option \"frames\"."), std::string::npos);
}

// The quality reads as a table that `setQualityAsync` takes back, a change resolves once the views draw with it, one that another takes the place of rejects, and new cameras start from its values. A light without values of its own reads nil and takes nil back.
TEST_F(Renderer3DViewsTest, ChangesTheQualityWhileTheAppRuns) {
    EXPECT_EQ(lua("local q = graphics3d.quality() return table.concat({q.shadows.mapSize, q.shadows.cascades, q.shadows.distance, q.shadows.filter, tostring(q.lights == graphics3d.maxViewLights()), q.reflectionProbes.facesPerFrame, q.lightProbes.raysPerFrame, q.voxels.resolution, q.voxels.blocksPerFrame, q.fog.resolution, q.fog.slices, q.antialiasing, q.samples, q.resolutionScale, q.clouds.resolution, q.clouds.steps, q.clouds.lightSteps}, ' ')"), "1024 4 50.0 pcf true 1 32768 96 32 0.0625 64  0 1.0 0.5 64 6");
    // clang-format off
    fixture.runLua(R"(
        graphics3d.setQualityAsync('low'):catch(function(_, failure) code = failure.code end)
        require('async').spawn(function()
            graphics3d.setQualityAsync({preset = 'medium', shadows = {distance = 30}}):await()
            local camera, quality = graphics3d.newCamera(), graphics3d.quality()
            done = table.concat({camera.antialiasing, tostring(camera.samples), graphics3d.defaultSamples(), quality.shadows.cascades, quality.shadows.distance}, ' ')
        end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([this] { return lua("return done") != "nil" || fixture.engine().getError() != nullptr; }));
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    EXPECT_EQ(lua("return done .. ' ' .. code"), "fxaa nil 1 3 30.0 cancelled");
    EXPECT_EQ(lua("return graphics3d.qualityPreset('low').resolutionScale"), "0.75");
    EXPECT_NE(lua("graphics3d.setQualityAsync({shadows = {cascade = 2}})").find("has the unknown key \"cascade\""), std::string::npos);
    fixture.runLua("sun = world:addLight({shadowCascades = 2, shadowMapSize = 2048})");
    EXPECT_EQ(lua("local own = sun.shadowCascades sun.shadowCascades = nil return own .. ' ' .. sun.shadowMapSize .. ' ' .. tostring(sun.shadowCascades) .. ' ' .. tostring(sun.shadowFilter)"), "2 2048 nil nil");
}

// The quality of an app adapts from the start. An adaptive quality reads back as it was given, a preset leaves it on, and the adaptation tells the step that the heat of a device without the time of the GPU takes.
TEST_F(Renderer3DViewsTest, AdaptsTheQualityToTheDevice) {
    EXPECT_EQ(lua("return string.format('%.1f %s', graphics3d.quality().adaptive.minimumScale, graphics3d.qualityAdaptation().step)"), "0.5 none");
    fixture.runLua("graphics3d.setQualityAsync({reflectionProbes = {facesPerFrame = 2}, adaptive = {budget = 0.25, minimumScale = 0.6, shadows = false}})");
    fixture.frames(1);
    fixture.runLua("graphics3d.setQualityAsync(graphics3d.quality())");
    fixture.frames(1);
    EXPECT_EQ(lua("local a = graphics3d.quality().adaptive return string.format('%.2f %.1f %s %s', a.budget, a.minimumScale, a.shadows, a.thermal)"), "0.25 0.6 false true");
    const std::string adaptation = "local a = graphics3d.qualityAdaptation() return string.format('%s %s %.1f %.1f %d %s', a.step, a.reason, a.resolutionScale, a.sunShadowScale, a.facesPerFrame, a.measured)";
    EXPECT_EQ(lua(adaptation), "none none 1.0 1.0 2 false");
    fixture.device().setThermalState(haylen::platform::ThermalState::Serious);
    fixture.frames(2);
    EXPECT_EQ(lua(adaptation), "reflectionProbes thermal 0.8 1.0 1 false");

    fixture.runLua("graphics3d.setQualityAsync('low')");
    fixture.frames(1);
    EXPECT_EQ(lua("return string.format('%.1f', graphics3d.quality().adaptive.minimumScale)"), "0.6");
    fixture.runLua("graphics3d.setQualityAsync({adaptive = false})");
    fixture.frames(1);
    EXPECT_EQ(lua("return graphics3d.qualityAdaptation()"), "nil");
    EXPECT_NE(lua("graphics3d.setQualityAsync({adaptive = 2})").find("needs true, false or an object with the options that change"), std::string::npos);
}

// A view writes into an SVG image of the storage, names the node whose mesh has no triangles to draw and gives up with its owner or its cancellation.
TEST_F(Renderer3DViewsTest, WritesAViewIntoAnSvgImage) {
    // clang-format off
    fixture.runLua(R"(
        async, storage = require('async'), require('haylen.storage')
        drawing = require('haylen.nodes').newWorld()
        crate = require('haylen.nodes3d').tree(drawing):add({name = 'Crate', position = m.vec3(0, 0, -2)})
        shape = function(keepData) return graphics3d.newMesh({positions = {m.vec3(-1, -1, 0), m.vec3(1, -1, 0), m.vec3(0, 1, 0)}, indices = {1, 2, 3}, keepData = keepData}) end
        part = crate:addComponent('mesh3d')
        graphics3d.setMesh(part, shape(true), {graphics3d.newMaterial()})
        view = graphics3d.renderWorld(drawing)
        async.spawn(function()
            graphics3d.writeSvgAsync(view, camera, 'drawings/crate.svg', {width = 320, height = 200, background = m.color('#FFFFFFFF')}):await()
            local image = graphics3d.encodeSvgAsync(view, camera, {width = 320, height = 200, background = m.color('#FFFFFFFF')}):await()
            done = tostring(image == storage.readText('drawings/crate.svg')) .. ' ' .. select(2, image:gsub('<path', ''))
        end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([this] { return lua("return done") != "nil" || fixture.engine().getError() != nullptr; }));
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    EXPECT_EQ(lua("return done"), "true 2");
    EXPECT_NE(lua("graphics3d.encodeSvgAsync(view, camera, {width = 0, height = 200})").find("takes a \"width\" and a \"height\" from 1 to"), std::string::npos);
    EXPECT_NE(lua("graphics3d.encodeSvgAsync(view, camera, {width = 320, height = 200, edgeColor = m.color(0, 0, 0, 0 / 0)})").find("The \"edgeColor\" of an SVG image of a 3D view must be a color of finite numbers."), std::string::npos);
    EXPECT_NE(lua("graphics3d.setMesh(part, shape(false), {graphics3d.newMaterial()}) graphics3d.encodeSvgAsync(view, camera, {width = 320, height = 200})").find("Crate\" keeps no triangles in memory, which an SVG image of the view draws."), std::string::npos);

    test::GiveUpCheck check(fixture);
    // clang-format off
    fixture.runLua(R"(
        graphics3d.setMesh(part, shape(true), {graphics3d.newMaterial()})
        giveUp('graphics3d.encodeSvgAsync', 'owner', graphics3d.encodeSvgAsync(view, camera, {width = 320, height = 200, owner = owner}))
        giveUp('graphics3d.writeSvgAsync', 'cancel', graphics3d.writeSvgAsync(view, camera, 'drawings/cancelled.svg', {width = 320, height = 200, cancel = cancellation}))
        owner = nil
        collectgarbage()
        cancellation:cancel()
    )");
    // clang-format on
    EXPECT_EQ(check.settle(), "");
}

} // namespace haylen::lua::graphics3d
