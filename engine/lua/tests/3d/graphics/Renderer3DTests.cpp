#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/core/Engine.hpp"
#include "support/LuaFixture.hpp"
#include "support/MaterialShaders.hpp"
#include "support/TestFiles.hpp"

namespace haylen::lua::graphics3d {

// Draws render worlds through cameras from the render hook of a scene in Lua, on the headless engine.
class Renderer3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        // clang-format off
        fixture.runLua(R"(
            m = require('haylen.math')
            graphics3d = require('haylen.graphics3d')
            mesh = graphics3d.newMesh({positions = {m.vec3(-1, -1, 0), m.vec3(1, -1, 0), m.vec3(0, 1, 0)}, indices = {1, 2, 3}})
            nodesWorld = require('haylen.nodes').newWorld()
            world = graphics3d.renderWorld(nodesWorld)
            near = world:add({mesh = mesh, materials = {graphics3d.newMaterial()}})
            behind = world:add({mesh = mesh, materials = {graphics3d.newMaterial()}, transform = m.compose({0, 0, 20})})
            camera = graphics3d.newCamera({position = m.vec3(0, 0, 5)})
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

    [[nodiscard]] const haylen::graphics3d::Renderer3D::Stats& getStats() {
        return fixture.engine().getService<haylen::graphics3d::Renderer3D>().getStats();
    }

    // The package holds the soft tone mapping of the shaders of the tests and a material, which is no tone mapping.
    [[nodiscard]] static std::map<std::string, std::string> getFiles() {
        const std::vector<std::uint8_t>& soft = test::MaterialShaders::softTone();
        const std::vector<std::uint8_t>& tint = test::MaterialShaders::tint();
        return {{"content/shaders/soft.shader", std::string(soft.begin(), soft.end())}, {"content/shaders/tint.shader", std::string(tint.begin(), tint.end())}};
    }

    test::LuaFixture fixture{getFiles()};
};

// A view draws the depth of its world while something asks for it in every frame, with where its camera saw from, and lets go of it once nothing does.
TEST_F(Renderer3DTest, GivesTheDepthOfAWorldWhileSomethingAsksForIt) {
    EXPECT_EQ(render("depth = world:requestSceneDepth() graphics3d.render(world, camera)"), "nil");
    EXPECT_EQ(lua("return tostring(depth)"), "nil");
    fixture.frames(4);
    EXPECT_EQ(lua("return tostring(depth.texture.width > 0) .. ' ' .. depth.eye.z .. ' ' .. depth.right.x .. ' ' .. depth.up.y .. ' ' .. depth.back.z .. ' ' .. tostring(depth.projection.x > 0) .. ' ' .. depth.offsets.z"), "true 5.0 1.0 1.0 1.0 true -1.0");

    EXPECT_EQ(render("graphics3d.render(world, camera)"), "nil");
    EXPECT_EQ(lua("return tostring(world:requestSceneDepth())"), "nil");
}

TEST_F(Renderer3DTest, DrawsWorldsThroughCamerasInTheRenderHook) {
    EXPECT_EQ(render("graphics3d.render(world, camera) graphics3d.render(world, camera, {order = 2})"), "nil");
    EXPECT_EQ(getStats().views, 2U);
    EXPECT_EQ(getStats().instances, 2U);
    EXPECT_EQ(getStats().culled, 2U);
}

// The statistics of the module tell what the last frame drew, and the memory of a mesh comes and goes with it.
TEST_F(Renderer3DTest, ReturnsTheStatisticsOfTheLastFrame) {
    EXPECT_EQ(render("graphics3d.render(world, camera)"), "nil");
    EXPECT_EQ(lua("local stats = graphics3d.stats() return table.concat({stats.views, stats.instances, stats.culled, stats.triangles, stats.shadowCasters, tostring(stats.pipelines > 0), tostring(stats.gpuPasses)}, ' ')"), "1 1 1 1 0 true nil");

    fixture.runLua("before = graphics3d.stats().memory.meshes large = graphics3d.newMesh(graphics3d.primitives.sphere())");
    EXPECT_EQ(lua("return tostring(graphics3d.stats().memory.meshes > before)"), "true");
    EXPECT_EQ(lua("return tostring(graphics3d.stats().memory.meshes == require('haylen.debug').stats().memory.meshes)"), "true");
    fixture.runLua("large = nil collectgarbage() collectgarbage()");
    EXPECT_EQ(lua("return tostring(graphics3d.stats().memory.meshes == before)"), "true");
}

// The statistics list what the last frame drew with less than the app asked for, such as the shadows of a second sun, and nothing once the app asks for less.
TEST_F(Renderer3DTest, ListsWhatTheLastFrameDrewWithLess) {
    fixture.runLua("first = world:addLight({castsShadows = true}) second = world:addLight({castsShadows = true})");
    EXPECT_EQ(render("graphics3d.render(world, camera)"), "nil");
    EXPECT_EQ(lua("local degraded = graphics3d.stats().degraded return table.concat({#degraded, degraded[1].kind, tostring(degraded[1].name), degraded[1].count, #degraded[1].reason > 0 and 'told' or 'silent'}, ' ')"), "1 shadowsCut nil 1 told");
    fixture.runLua("second.castsShadows = false");
    fixture.frames(1);
    EXPECT_EQ(lua("return #graphics3d.stats().degraded"), "0");
}

// A camera names the effects of its view, the built-in ambient occlusion among them, an ambient occlusion with options of its own joins under a name of its own and leaves with its owner, and its options take their checks.
TEST_F(Renderer3DTest, RunsTheEffectsThatTheCameraNames) {
    fixture.runLua("world:addLight({type = 'ambient'}) camera.effects = {'ambientOcclusion'}");
    EXPECT_EQ(lua("return table.concat(camera.effects, ',')"), "ambientOcclusion");
    EXPECT_EQ(render("graphics3d.render(world, camera)"), "nil");
    EXPECT_EQ(getStats().effects, 1U);

    // clang-format off
    fixture.runLua(R"(
        owner = {}
        wide = graphics3d.newAmbientOcclusion({radius = 2, intensity = 0.5})
        connection = graphics3d.addEffect('wide', wide, {owner = owner})
        camera.effects = {'ambientOcclusion', 'wide'}
    )");
    // clang-format on
    EXPECT_EQ(lua("return string.format('%.2f %.2f %.2f', wide.radius, wide.intensity, wide.bias)"), "2.00 0.50 0.05");
    EXPECT_EQ(render("graphics3d.render(world, camera)"), "nil");
    EXPECT_EQ(getStats().effects, 2U);

    fixture.runLua("owner = nil collectgarbage() collectgarbage()");
    EXPECT_NE(render("graphics3d.render(world, camera)").find("No effect of 3D views has the name \"wide\"."), std::string::npos);
    EXPECT_NE(lua("wide.radius = 0").find("The radius of ambient occlusion must be a number of meters above 0."), std::string::npos);
    EXPECT_NE(lua("graphics3d.newAmbientOcclusion({radiuss = 1})").find("Unknown option \"radiuss\"."), std::string::npos);
    EXPECT_NE(lua("graphics3d.addEffect('ambientOcclusion', wide)").find("Another effect of 3D views already has the name \"ambientOcclusion\"."), std::string::npos);
}

// The capabilities hold the features by their kinds and the effects, the effects of the lens and the antialiasings by the names that cameras give them, with those that the app adds while they are connected.
TEST_F(Renderer3DTest, TellsHowEachFeatureAndEffectRunsOnTheDevice) {
    EXPECT_EQ(lua("local c = graphics3d.capabilities() return c.tier .. ' ' .. c.features.shadows.state .. ' ' .. c.effects.ambientOcclusion.state .. ' ' .. c.postEffects.bloom.state .. ' ' .. c.antialiasings.temporal.state"), "modern supported supported supported supported");
    fixture.runLua("added = graphics3d.addEffect('wide', graphics3d.newAmbientOcclusion())");
    EXPECT_EQ(lua("local wide = graphics3d.capabilities().effects.wide return wide.state .. '|' .. wide.reason .. '|'"), "supported||");
    fixture.runLua("added:disconnect()");
    EXPECT_EQ(lua("return tostring(graphics3d.capabilities().effects.wide)"), "nil");
}

// Every effect of the screen takes its options as properties and tells how it runs on the device, the renderer tells its tier, a light asks for contact shadows, and a camera runs the built-in effects by their names.
TEST_F(Renderer3DTest, MakesEveryEffectOfTheScreenWithItsOptions) {
    // clang-format off
    fixture.runLua(R"(
        horizons = graphics3d.newAmbientOcclusion({method = 'horizons', history = 0.8})
        contact = graphics3d.newContactShadows({length = 0.4, thickness = 0.05})
        mirror = graphics3d.newScreenReflections({distance = 20, maxRoughness = 0.4})
        bounce = graphics3d.newScreenGlobalIllumination({distance = 3, history = 0.9})
        sun = world:addLight({type = 'directional', contactShadows = true})
    )");
    // clang-format on
    EXPECT_EQ(lua("return horizons.method .. ' ' .. tostring(graphics3d.newAmbientOcclusion().method) .. ' ' .. string.format('%.2f', horizons.history)"), "horizons nil 0.80");
    EXPECT_EQ(lua("return string.format('%.2f %.2f %.2f', contact.length, contact.thickness, contact.history)"), "0.40 0.05 0.80");
    EXPECT_EQ(lua("return string.format('%.1f %.1f %.2f %.1f', mirror.distance, mirror.thickness, mirror.maxRoughness, mirror.history)"), "20.0 0.3 0.40 0.9");
    EXPECT_EQ(lua("return string.format('%.1f %.1f %.2f', bounce.distance, bounce.thickness, bounce.history)"), "3.0 0.3 0.90");
    EXPECT_EQ(lua("return graphics3d.tier() .. ' ' .. horizons:support().state .. ' ' .. bounce:support().state .. ' ' .. tostring(sun.contactShadows)"), "modern supported supported true");

    fixture.runLua("camera.effects = {'ambientOcclusion', 'contactShadows', 'screenReflections', 'screenGlobalIllumination'}");
    EXPECT_EQ(render("graphics3d.render(world, camera)"), "nil");
    EXPECT_EQ(getStats().effects, 4U);
    EXPECT_EQ(lua("return tostring(graphics3d.addEffect('mirror', mirror) ~= nil)"), "true");

    EXPECT_NE(lua("horizons.method = 'rays'").find("rays"), std::string::npos);
    EXPECT_NE(lua("contact.length = 0").find("The length of contact shadows must be a number of meters above 0."), std::string::npos);
    EXPECT_NE(lua("mirror.maxRoughness = 2").find("The most rough surface that the reflections of the screen reach must have a roughness from 0 to 1."), std::string::npos);
    EXPECT_NE(lua("bounce.history = 1").find("The history of a denoiser must be a share from 0 to 0.98 of the light that each frame keeps."), std::string::npos);
    EXPECT_NE(lua("graphics3d.addEffect('camera', camera)").find("an effect of 3D views"), std::string::npos);
}

// A capture draws a world through a camera into an image of its own over the next frames and resolves with the image, the count of its tiles and the sentences of what it changed, while its options take their checks.
TEST_F(Renderer3DTest, CapturesAWorldIntoAnImageInTiles) {
    // The first view of the renderer reads its shaders, which takes seconds under the sanitizers, so a view draws before the capture and the wait for the capture covers its own frames.
    EXPECT_EQ(render("graphics3d.render(world, camera)"), "nil");
    // clang-format off
    fixture.runLua(R"(
        async = require('async')
        bloomy = graphics3d.newCamera({position = m.vec3(0, 0, 5), post = {effects = {'lensFlares'}}})
        async.spawn(function()
            local shot = graphics3d.captureAsync(world, bloomy, {width = 300, height = 200, tileSize = 128}):await()
            done = string.format('%dx%d %d %s', shot.image.width, shot.image.height, shot.tiles, shot.changes[1])
        end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([this] { return lua("return done") != "nil" || fixture.engine().getError() != nullptr; }));
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    EXPECT_EQ(lua("return done"), "300x200 6 Lens flares fade by what a view of the whole image of at most 1024 pixels on a side sees of each light, the same in every tile.");
    EXPECT_NE(lua("graphics3d.captureAsync(world, camera, {width = 64, height = 64, quality = 1})").find("Unknown option \"quality\"."), std::string::npos);
    EXPECT_NE(lua("graphics3d.captureAsync(world, camera, {width = 64, height = 64, tileSize = 100})").find("The tile size of a capture must be a multiple of 64"), std::string::npos);
}

// A pick answers with nil where no surface shows, and at once where the interface covers the point unless it looks through it, and refuses what it cannot take. The device without a GPU draws nothing, so the pick through the interface finds nothing either, but only once it drew.
TEST_F(Renderer3DTest, PicksThroughAPointThatTheInterfaceLeavesFree) {
    EXPECT_EQ(render("graphics3d.render(world, camera)"), "nil");
    // clang-format off
    fixture.runLua(R"(
        async, ui = require('async'), require('haylen.ui')
        gui = ui.mount(ui.button({id = 'cover', text = 'Cover', width = 200, height = 100}))
    )");
    fixture.frames(3);
    fixture.runLua(R"(
        local cover = gui:bounds('cover'):center()
        answers = {}
        local function pick(name, options)
            local promise = graphics3d.pickAsync(world, camera, cover.x, cover.y, options)
            capturing = graphics3d.capturing()
            async.spawn(function()
                answers[#answers + 1] = name .. ' ' .. tostring((promise:await()))
            end)
            return capturing
        end
        covered = pick('covered')
        through = pick('through', {throughUi = true, layers = 1, minAlpha = 0.5})
    )");
    // clang-format on
    EXPECT_EQ(lua("return tostring(covered) .. ' ' .. tostring(through)"), "false true");
    ASSERT_TRUE(fixture.frameUntil([this] { return lua("return #answers") == "2" || fixture.engine().getError() != nullptr; }));
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    EXPECT_EQ(lua("return table.concat(answers, ', ')"), "covered nil, through nil");
    EXPECT_NE(lua("graphics3d.pickAsync(world, camera, 0, 0, {depth = 1})").find("Unknown option \"depth\"."), std::string::npos);
    EXPECT_NE(lua("graphics3d.pickAsync(world, camera, 0, 0, {minAlpha = 2, throughUi = true})").find("The least alpha of a pick must be a number from 0 to 1."), std::string::npos);
}

// A capture that its owner or its cancellation gives up always settles as cancelled, stops drawing its tiles and never stops the app.
TEST_F(Renderer3DTest, TheOwnerOrTheCancellationGivesUpACapture) {
    EXPECT_EQ(render("graphics3d.render(world, camera)"), "nil");
    // clang-format off
    fixture.runLua(R"(
        async, haylen = require('async'), require('haylen')
        failures = {}
        function watch(name, promise)
            async.spawn(function()
                local _, message, failure = promise:await()
                failures[name] = failure and (failure.code .. ' ' .. message) or 'settled'
            end)
        end
        owner, cancellation = {}, haylen.newCancellation()
        watch('shot', graphics3d.captureAsync(world, camera, {width = 300, height = 200, tileSize = 128, owner = owner}))
        watch('panorama', graphics3d.capturePanoramaAsync(world, camera, {size = 8, cancel = cancellation}))
        owner = nil
        collectgarbage()
        cancellation:cancel()
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([this] { return lua("return failures.shot ~= nil and failures.panorama ~= nil") == "true"; }));
    EXPECT_EQ(lua("return failures.shot"), "cancelled The call \"graphics3d.captureAsync\" was cancelled.");
    EXPECT_EQ(lua("return failures.panorama"), "cancelled The call \"graphics3d.capturePanoramaAsync\" was cancelled.");
    fixture.frames(4);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_NE(lua("graphics3d.captureAsync(world, camera, {width = 64, height = 64, timeout = 2})").find("Unknown option \"timeout\"."), std::string::npos);
}

// A camera traces the paths of its view by the options that the app gives, tells how far the image is, and draws surfaces again without them.
TEST_F(Renderer3DTest, TracesTheViewOfACameraAndTellsItsProgress) {
    EXPECT_EQ(lua("return tostring(camera.pathTracing) .. ' ' .. tostring(camera:pathTracingProgress())"), "nil nil");
    fixture.runLua("camera.pathTracing = {samples = 3, denoise = false}");
    EXPECT_EQ(lua("local paths = camera.pathTracing return string.format('%d %d %s %.4f', paths.samples, paths.bounces, paths.denoise, paths.frameTime)"), "3 8 false 0.0333");
    EXPECT_EQ(lua("return graphics3d.newCamera({pathTracing = {bounces = 2}}).pathTracing.bounces"), "2");
    EXPECT_EQ(render("graphics3d.render(world, camera)"), "nil");
    EXPECT_EQ(lua("local progress = camera:pathTracingProgress() return progress.state .. ' ' .. progress.samples .. ' ' .. progress.total .. ' ' .. tostring(progress.reason)"), "preparing 0 3 nil");
    EXPECT_TRUE(fixture.frameUntil([this] { return lua("return camera:pathTracingProgress().state") == "done"; }));

    EXPECT_NE(lua("camera.pathTracing = {samples = 0}").find("The samples of the path tracing of a camera must be a whole number from 1 to 65536."), std::string::npos);
    EXPECT_NE(lua("camera.pathTracing = {frameTime = 0}").find("The frame time of the path tracing of a camera must be a finite number of seconds above 0"), std::string::npos);
    EXPECT_NE(lua("camera.pathTracing = {passes = 1}").find("Unknown option \"passes\"."), std::string::npos);
    fixture.runLua("camera.pathTracing = nil");
    EXPECT_EQ(lua("return tostring(camera:pathTracingProgress())"), "nil");
}

// A camera names the antialiasing of its view, the built-in temporal, fast approximate and subpixel morphological ones or one with options of its own that joins under a name of its own and leaves with its owner, cuts its history, and an instance teleports without motion, while the options take their checks.
TEST_F(Renderer3DTest, SmoothsTheEdgesWithTheAntialiasingThatTheCameraNames) {
    // clang-format off
    fixture.runLua(R"(
        owner = {}
        steady = graphics3d.newTemporalAntialiasing({feedback = 0.95})
        soft = graphics3d.newFxaa({subpixel = 0.5})
        stairs = graphics3d.newSmaa({threshold = 0.05, localContrast = 3, searchSteps = 24, cornerRounding = 0.5, diagonalSteps = 12})
        connection = graphics3d.addAntialiasing('steady', steady, {owner = owner})
        camera.antialiasing = 'steady'
    )");
    // clang-format on
    EXPECT_EQ(lua("return string.format('%.2f %.2f %.3f %.4f %.2f', steady.feedback, steady.varianceClip, soft.edgeThreshold, soft.edgeThresholdMin, soft.subpixel)"), "0.95 1.25 0.125 0.0312 0.50");
    EXPECT_EQ(lua("return camera.antialiasing .. ' ' .. tostring(graphics3d.newCamera().antialiasing) .. ' ' .. steady:support().state .. ' ' .. soft:support().state"), "steady nil supported supported");
    EXPECT_EQ(render("graphics3d.render(world, camera) camera:cut() world:teleport(near, m.compose({0, 1, 0}))"), "nil");
    EXPECT_EQ(lua("return string.format('%.1f', near.transform:translation().y)"), "1.0");

    fixture.runLua("camera.antialiasing = 'fxaa'");
    EXPECT_EQ(render("graphics3d.render(world, camera)"), "nil");
    EXPECT_EQ(lua("return string.format('%.2f %.1f %d %.1f %d %s', stairs.threshold, stairs.localContrast, stairs.searchSteps, stairs.cornerRounding, stairs.diagonalSteps, stairs:support().state)"), "0.05 3.0 24 0.5 12 supported");
    fixture.runLua("camera.antialiasing = 'smaa'");
    EXPECT_EQ(render("graphics3d.render(world, camera)"), "nil");
    fixture.runLua("camera.resolutionScale = 2");
    EXPECT_EQ(lua("return string.format('%.1f %.1f', camera.resolutionScale, graphics3d.newCamera().resolutionScale)"), "2.0 1.0");
    EXPECT_EQ(render("graphics3d.render(world, camera)"), "nil");
    fixture.runLua("camera.renderHeight = 180 camera.upscaling = 'nearest' camera.sharpness = 0.25");
    EXPECT_EQ(lua("return string.format('%d %s %.2f %s', camera.renderHeight, camera.upscaling, camera.sharpness, graphics3d.newCamera({upscaling = 'sharp'}).upscaling)"), "180 nearest 0.25 sharp");
    EXPECT_EQ(render("graphics3d.render(world, camera)"), "nil");
    EXPECT_NE(lua("camera.renderHeight = 0").find("The render height of a camera must be a whole number of pixels of 1 or more."), std::string::npos);
    EXPECT_NE(lua("camera.sharpness = 2").find("The sharpness of a camera must be a number from 0 to 1."), std::string::npos);
    fixture.runLua("camera.renderHeight = nil");
    EXPECT_NE(lua("camera.resolutionScale = 8").find("The resolution scale of a camera must be a number from 0.25 to 4."), std::string::npos);
    EXPECT_EQ(lua("return tostring(graphics3d.dynamicResolution()) .. ' ' .. tostring(camera.dynamicResolution)"), "nil nil");
    fixture.runLua("camera.dynamicResolution = true graphics3d.setDynamicResolution({budget = 0.012, minimum = 0.6})");
    EXPECT_EQ(lua("local state = graphics3d.dynamicResolution() return string.format('%.3f %.1f %.1f %s %s', state.budget, state.minimum, state.scale, state.supported, camera.dynamicResolution)"), "0.012 0.6 1.0 false true");
    EXPECT_EQ(render("graphics3d.render(world, camera)"), "nil");
    EXPECT_NE(lua("graphics3d.setDynamicResolution({minimum = 2})").find("The smallest scale of the dynamic resolution must be a number from 0.25 to 1."), std::string::npos);
    fixture.runLua("camera.dynamicResolution = nil graphics3d.setDynamicResolution(nil)");
    EXPECT_EQ(lua("return tostring(graphics3d.dynamicResolution())"), "nil");
    fixture.runLua("camera.variableRateShading = true camera.shadingRateContrast = 0.1");
    EXPECT_EQ(lua("local plain = graphics3d.newCamera() return string.format('%s %.2f %s %.2f %s', camera.variableRateShading, camera.shadingRateContrast, plain.variableRateShading, plain.shadingRateContrast, graphics3d.capabilities().features.variableRateShading.state)"), "true 0.10 false 0.05 supported");
    EXPECT_EQ(render("graphics3d.render(world, camera)"), "nil");
    EXPECT_NE(lua("camera.shadingRateContrast = 2").find("The contrast of the shading rates of a camera must be a number from 0 to 1."), std::string::npos);
    fixture.runLua("camera.variableRateShading = false camera.antialiasing = nil");
    EXPECT_EQ(lua("return tostring(camera.antialiasing)"), "nil");

    fixture.runLua("camera.antialiasing = 'steady' owner = nil collectgarbage() collectgarbage()");
    EXPECT_NE(render("graphics3d.render(world, camera)").find("No antialiasing of 3D views has the name \"steady\"."), std::string::npos);
    EXPECT_NE(lua("steady.feedback = 1").find("The feedback of temporal antialiasing must be a number from 0 up to 1, without 1."), std::string::npos);
    EXPECT_NE(lua("soft.subpixel = 2").find("The subpixel share of fast approximate antialiasing must be a number from 0 to 1."), std::string::npos);
    EXPECT_NE(lua("graphics3d.newFxaa({quality = 1})").find("Unknown option \"quality\"."), std::string::npos);
    EXPECT_NE(lua("stairs.searchSteps = 0").find("The search steps of subpixel morphological antialiasing must be from 1 to 64."), std::string::npos);
    EXPECT_NE(lua("stairs.diagonalSteps = 21").find("The diagonal steps of subpixel morphological antialiasing must be from 0 to 20."), std::string::npos);
    EXPECT_NE(lua("stairs.localContrast = 0.5").find("The local contrast of subpixel morphological antialiasing must be a finite number of at least 1."), std::string::npos);
    EXPECT_NE(lua("graphics3d.newSmaa({threshold = 2})").find("The threshold and the corner rounding of subpixel morphological antialiasing must be numbers from 0 to 1."), std::string::npos);
    EXPECT_NE(lua("graphics3d.addAntialiasing('temporal', soft)").find("Another antialiasing of 3D views already has the name \"temporal\"."), std::string::npos);
    EXPECT_NE(lua("graphics3d.addAntialiasing('camera', camera)").find("an antialiasing of 3D views"), std::string::npos);
}

// A camera names the effects of its lens, the built-in bloom or one with options of its own that joins under a name of its own and leaves with its owner, while the options take their checks.
TEST_F(Renderer3DTest, RunsTheEffectsOfTheLensThatTheCameraNames) {
    // clang-format off
    fixture.runLua(R"(
        owner = {}
        glow = graphics3d.newBloom({intensity = 0.1, threshold = 1, levels = 4, dirt = require('haylen.graphics').newTexture(4, 4), dirtIntensity = 2})
        connection = graphics3d.addPostEffect('glow', glow, {owner = owner})
        camera.post = {effects = {'bloom', 'glow'}}
    )");
    // clang-format on
    EXPECT_EQ(lua("return string.format('%.2f %.1f %.1f %.1f %d %.1f %s', glow.intensity, glow.threshold, glow.knee, glow.radius, glow.levels, glow.dirtIntensity, tostring(glow.dirt ~= nil))"), "0.10 1.0 0.5 1.0 4 2.0 true");
    EXPECT_EQ(lua("return table.concat(camera.post.effects, ',') .. ' ' .. #graphics3d.newCamera().post.effects .. ' ' .. glow:support().state"), "bloom,glow 0 supported");
    EXPECT_EQ(render("graphics3d.render(world, camera)"), "nil");
    EXPECT_EQ(getStats().effects, 2U);

    fixture.runLua("glow.dirt = nil");
    EXPECT_EQ(lua("return tostring(glow.dirt)"), "nil");
    fixture.runLua("owner = nil collectgarbage() collectgarbage()");
    EXPECT_NE(render("graphics3d.render(world, camera)").find("No effect of the lens of 3D views has the name \"glow\"."), std::string::npos);
    EXPECT_NE(lua("glow.levels = 9").find("The levels of a bloom must be from 1 to 8."), std::string::npos);
    EXPECT_NE(lua("glow.knee = 2").find("The knee of a bloom must be a share from 0 to 1 of its threshold."), std::string::npos);
    EXPECT_NE(lua("graphics3d.newBloom({glare = 1})").find("Unknown option \"glare\"."), std::string::npos);
    EXPECT_NE(lua("graphics3d.addPostEffect('bloom', glow)").find("Another effect of the lens of 3D views already has the name \"bloom\"."), std::string::npos);
    EXPECT_NE(lua("graphics3d.addPostEffect('camera', camera)").find("an effect of the lens of 3D views"), std::string::npos);
}

// Lens flares take their intensity, the radius of their occlusion and their elements, which read back as tables, a light asks for its flare, a camera runs them by their name with the built-in ones, and elements without a size above 0 or beyond the most a flare takes are refused.
TEST_F(Renderer3DTest, RunsTheLensFlaresOfTheLightsThatAskForThem) {
    // clang-format off
    fixture.runLua(R"(
        flares = graphics3d.newLensFlares({intensity = 2, occlusionRadius = 6, elements = {{distance = 0, size = 0.2, color = m.color(1, 0.5, 0.25, 1)}, {distance = 1.5, size = 0.05}}})
        connection = graphics3d.addPostEffect('flares', flares)
        sun = world:addLight({type = 'point', intensity = 100, position = m.vec3(0, 0, -3), lensFlare = true})
        camera.post = {effects = {'lensFlares', 'flares'}}
    )");
    // clang-format on
    EXPECT_EQ(lua("local e = flares.elements return string.format('%.1f %.1f %d %.2f %.2f %.2f %s', flares.intensity, flares.occlusionRadius, #e, e[1].size, e[1].color.g, e[2].distance, tostring(sun.lensFlare))"), "2.0 6.0 2 0.20 0.50 1.50 true");
    EXPECT_EQ(lua("return flares:support().state"), "supported");
    EXPECT_EQ(render("graphics3d.render(world, camera)"), "nil");
    EXPECT_EQ(getStats().effects, 2U);

    fixture.runLua("flares.elements = {{distance = 2, size = 0.1}}");
    EXPECT_EQ(lua("return #flares.elements .. ' ' .. flares.elements[1].distance"), "1 2.0");
    EXPECT_NE(lua("flares.elements = {{size = 0}}").find("Each element of lens flares must have a finite distance and a finite size above 0."), std::string::npos);
    EXPECT_NE(lua("flares.elements = {}").find("Lens flares take from 1 to 16 elements."), std::string::npos);
    EXPECT_NE(lua("graphics3d.newLensFlares({elements = {{angle = 1}}})").find("Unknown option \"angle\"."), std::string::npos);
}

// Light shafts take their intensity, the radius of the glow of the sky and their length, a light asks for its shafts, a camera runs them by their name with the built-in ones, and options outside their ranges are refused.
TEST_F(Renderer3DTest, RunsTheLightShaftsOfTheLightsThatAskForThem) {
    // clang-format off
    fixture.runLua(R"(
        shafts = graphics3d.newLightShafts({intensity = 2, radius = 0.3, length = 0.5})
        connection = graphics3d.addPostEffect('shafts', shafts)
        sun = world:addLight({type = 'directional', intensity = 3, direction = m.vec3(0, -0.2, 1), lightShafts = true})
        camera.post = {effects = {'lightShafts', 'shafts'}}
    )");
    // clang-format on
    EXPECT_EQ(lua("return string.format('%.1f %.1f %.1f %s', shafts.intensity, shafts.radius, shafts.length, tostring(sun.lightShafts))"), "2.0 0.3 0.5 true");
    EXPECT_EQ(lua("return shafts:support().state"), "supported");
    EXPECT_EQ(render("graphics3d.render(world, camera)"), "nil");
    EXPECT_EQ(getStats().effects, 2U);

    fixture.runLua("shafts.length = 1 sun.lightShafts = false");
    EXPECT_EQ(lua("return shafts.length .. ' ' .. tostring(sun.lightShafts)"), "1.0 false");
    EXPECT_NE(lua("shafts.length = 1.5").find("The length of light shafts must be a share of the way to the light above 0 and of at most 1."), std::string::npos);
    EXPECT_NE(lua("shafts.radius = 0").find("The radius of light shafts must be a finite share of the height of the view above 0."), std::string::npos);
    EXPECT_NE(lua("graphics3d.newLightShafts({intensity = -1})").find("The intensity of light shafts must be a finite number of at least 0."), std::string::npos);
    EXPECT_NE(lua("graphics3d.newLightShafts({decay = 1})").find("Unknown option \"decay\"."), std::string::npos);
}

// A pass draws the instances of its layers once more with its material until its owner ends, and its options take their checks.
TEST_F(Renderer3DTest, DrawsTheInstancesOfThePassesOfTheViews) {
    EXPECT_EQ(render("graphics3d.render(world, camera)"), "nil");
    const std::size_t plain = getStats().drawCalls;

    // clang-format off
    fixture.runLua(R"(
        owner = {}
        connection = graphics3d.addPass('shell', {material = graphics3d.newMaterial({overlay = true}), point = 'overlay', layers = 1}, {owner = owner})
    )");
    // clang-format on
    EXPECT_EQ(render("graphics3d.render(world, camera)"), "nil");
    EXPECT_EQ(getStats().drawCalls, plain + 1);
    EXPECT_EQ(lua("return tostring(connection.connected)"), "true");

    fixture.runLua("owner = nil collectgarbage() collectgarbage()");
    EXPECT_EQ(render("graphics3d.render(world, camera)"), "nil");
    EXPECT_EQ(getStats().drawCalls, plain);
    EXPECT_NE(lua("graphics3d.addPass('shell', {material = graphics3d.newMaterial(), layers = 1, depth = 2})").find("Unknown option \"depth\"."), std::string::npos);
    EXPECT_NE(lua("graphics3d.addPass('shell', {material = graphics3d.newMaterial(), point = 'after', layers = 1})").find("after"), std::string::npos);
    EXPECT_NE(lua("graphics3d.addPass('shell', {material = mesh, layers = 1})").find("The option \"material\" of the pass \"shell\" is not a material."), std::string::npos);
    EXPECT_NE(lua("graphics3d.addPass('shell', {material = graphics3d.newMaterial()})").find("The pass of 3D views \"shell\" needs at least one layer of the mesh instances it draws."), std::string::npos);
}

// A material takes its render state as options and as properties by their names, and refuses a state that cannot draw, as a pass refuses an empty tag.
TEST_F(Renderer3DTest, TakesTheRenderStateOfAMaterial) {
    // clang-format off
    fixture.runLua(R"(
        glow = graphics3d.newMaterial({alphaMode = 'blend', blend = 'custom', blendEquation = {colorOperation = 'maximum', destinationColor = 'one'}, depthTest = 'always', depthBias = 2, colorWrite = {alpha = false}, renderOrder = -3, tags = {'water'}, flatShading = true, dither = true, reactive = false})
    )");
    // clang-format on
    EXPECT_EQ(lua("return glow.blend .. ' ' .. glow.depthTest .. ' ' .. glow.renderOrder .. ' ' .. glow.tags[1]"), "custom always -3 water");
    EXPECT_EQ(lua("return glow.blendEquation.colorOperation .. ' ' .. glow.blendEquation.destinationColor .. ' ' .. tostring(glow.colorWrite.alpha) .. ' ' .. tostring(glow.colorWrite.red) .. ' ' .. tostring(glow.reactive)"), "maximum one false true false");
    fixture.runLua("glow.blend = 'additive'");
    EXPECT_EQ(lua("return glow.blend"), "additive");
    EXPECT_EQ(render("graphics3d.render(world, camera)"), "nil");

    fixture.runLua("glow.stencil = {compare = 'notEqual', pass = 'replace', reference = 2, backFaces = {compare = 'never'}}");
    EXPECT_EQ(lua("return glow.stencil.compare .. ' ' .. glow.stencil.fail .. ' ' .. glow.stencil.pass .. ' ' .. glow.stencil.reference .. ' ' .. glow.stencil.readMask .. ' ' .. glow.stencil.backFaces.compare .. ' ' .. glow.stencil.backFaces.pass"), "notEqual keep replace 2 255 never keep");
    EXPECT_EQ(render("graphics3d.render(world, camera)"), "nil");
    fixture.runLua("glow.stencil = nil");
    EXPECT_EQ(lua("return tostring(glow.stencil)"), "nil");

    EXPECT_NE(lua("graphics3d.newMaterial({stencil = {reference = 256}})").find("reference"), std::string::npos);
    EXPECT_NE(lua("graphics3d.newMaterial({stencil = {backFaces = {reference = 1}}})").find("Unknown option \"reference\"."), std::string::npos);
    EXPECT_NE(lua("graphics3d.newMaterial({blend = 'additive'})").find("Only a blended surface lays its light over what lies behind it"), std::string::npos);
    EXPECT_NE(lua("graphics3d.newMaterial({renderOrder = 200})").find("The render order of a material must be a whole number from -128 to 127."), std::string::npos);
    EXPECT_NE(lua("graphics3d.newMaterial({blendEquation = {sourceColor = 'blendColor'}})").find("A material holds no blend color"), std::string::npos);
    EXPECT_NE(lua("graphics3d.newMaterial({colorWrite = {cyan = true}})").find("Unknown option \"cyan\"."), std::string::npos);
    EXPECT_NE(lua("graphics3d.addPass('foam', {material = glow, layers = 1, tags = {''}})").find("A tag of the pass of 3D views \"foam\" must hold a name"), std::string::npos);
}

// A `.material3d` file loads as the material that its options describe by their Lua names, and every load of the file shares it.
TEST_F(Renderer3DTest, LoadsAMaterialFileAsAnAsset) {
    fixture.package().setFile("content/materials/glass.material3d", test::TestFiles::bytes(R"({"transmission": 1, "caustics": true, "tags": ["glass"]})"));
    fixture.runLua("assets = require('haylen.assets') glass = assets.load('materials/glass.material3d')");
    EXPECT_EQ(lua("return tostring(glass.caustics) .. ' ' .. glass.transmission .. ' ' .. glass.tags[1] .. ' ' .. tostring(glass == assets.load('materials/glass.material3d'))"), "true 1.0 glass true");
    EXPECT_EQ(lua("return tostring(graphics3d.newMaterial({caustics = true}).caustics)"), "true");
}

// A debug drawer draws its shapes as lines of one draw while its drawing is on, until its owner ends, its drawing draws only during its call, and its options take their checks.
TEST_F(Renderer3DTest, DrawsTheShapesOfTheDebugDrawers) {
    EXPECT_EQ(render("graphics3d.render(world, camera)"), "nil");
    const std::size_t plain = getStats().drawCalls;

    // clang-format off
    fixture.runLua(R"(
        debugging = require('haylen.debug')
        owner = {}
        calls = 0
        connection = graphics3d.addDebugDrawer('shapes', function(draw)
            calls = calls + 1
            kept = draw
            draw:line(m.vec3(0, 0, 0), m.vec3(1, 0, 0), m.color(1, 0, 0, 1))
            sameWorld = draw.world == world
            draw:box(m.vec3(0, 0, 0), m.vec3(1, 1, 1), m.color(0, 1, 0, 1), {rotation = m.quat(), depthTest = false})
            draw:box(m.vec3(0, 0, 0), m.vec3(1, 1, 1), m.color(0, 1, 0, 1), {transform = m.mat4()})
            draw:sphere(m.vec3(0, 0, 0), 1, m.color(0, 0, 1, 1), {thickness = 3})
            draw:circle(m.vec3(0, 0, 0), m.vec3(0, 1, 0), 1, m.color(1, 1, 1, 1))
            draw:capsule(m.vec3(0, 0, 0), m.vec3(0, 2, 0), 0.5, m.color(1, 1, 1, 1))
            draw:cylinder(m.vec3(0, 0, 0), m.vec3(0, 2, 0), 0.5, m.color(1, 1, 1, 1))
            draw:arrow(m.vec3(0, 0, 0), m.vec3(0, 0, -2), m.color(1, 1, 1, 1))
            draw:text(m.vec3(0, 1, 0), 'Spawn', m.color(1, 1, 1, 1), {size = 12})
            _, duration = pcall(draw.line, draw, m.vec3(0, 0, 0), m.vec3(1, 0, 0), m.color(1, 0, 0, 1), {duration = 1})
        end, {owner = owner})
    )");
    // clang-format on
    EXPECT_EQ(render("graphics3d.render(world, camera)"), "nil");
    EXPECT_EQ(lua("return tostring(calls)"), "0");

    fixture.runLua("debugging.setDrawing('shapes', true)");
    EXPECT_EQ(render("graphics3d.render(world, camera)"), "nil");
    EXPECT_EQ(lua("return calls .. ' ' .. tostring(sameWorld)"), "1 true");
    EXPECT_NE(lua("return duration").find("The option \"duration\" belongs to \"graphics3d.debugDraw\"."), std::string::npos);

    // The lines draw at once, and those that test their depth draw the surface into a G-buffer too.
    EXPECT_EQ(getStats().drawCalls, plain + 2);
    EXPECT_NE(lua("kept:line(m.vec3(0, 0, 0), m.vec3(1, 0, 0), m.color(1, 1, 1, 1))").find("The debug drawing of a view draws only during the call of its drawer."), std::string::npos);

    fixture.runLua("owner = nil collectgarbage() collectgarbage()");
    EXPECT_EQ(render("graphics3d.render(world, camera)"), "nil");
    EXPECT_EQ(lua("return tostring(calls) .. ' ' .. tostring(connection.connected)"), "1 false");
    EXPECT_EQ(getStats().drawCalls, plain);

    // clang-format off
    fixture.runLua(R"(
        graphics3d.addDebugDrawer('options', function(draw)
            local _, rotation = pcall(draw.sphere, draw, m.vec3(0, 0, 0), 1, m.color(1, 1, 1, 1), {rotation = m.quat()})
            local _, thickness = pcall(draw.line, draw, m.vec3(0, 0, 0), m.vec3(1, 0, 0), m.color(1, 1, 1, 1), {thickness = 0})
            local _, size = pcall(draw.text, draw, m.vec3(0, 0, 0), 'Spawn', m.color(1, 1, 1, 1), {size = -1})
            local _, turns = pcall(draw.box, draw, m.vec3(0, 0, 0), m.vec3(1, 1, 1), m.color(1, 1, 1, 1), {rotation = m.quat(), transform = m.mat4()})
            optionErrors = rotation .. ' ' .. thickness .. ' ' .. size .. ' ' .. turns
        end)
        debugging.setDrawing('options', true)
    )");
    // clang-format on
    EXPECT_EQ(render("graphics3d.render(world, camera)"), "nil");
    const std::string errors = lua("return optionErrors");
    EXPECT_NE(errors.find("Unknown option \"rotation\"."), std::string::npos);
    EXPECT_NE(errors.find("The option \"thickness\" of a debug drawing of 3D must be a number of points above 0."), std::string::npos);
    EXPECT_NE(errors.find("The option \"size\" of a label of a debug drawing of 3D must be a number of points above 0."), std::string::npos);
    EXPECT_NE(errors.find("A box of a debug drawing of 3D takes the option \"rotation\" or the option \"transform\", not both."), std::string::npos);
}

// The drawing that the renderer keeps takes every shape and object at any moment, and shows it in the views until its duration is over, with no debug drawing on.
TEST_F(Renderer3DTest, DrawsTheObjectsOfADrawingThatCodeFills) {
    // clang-format off
    fixture.runLua(R"(
        animation3d = require('haylen.animation3d')
        spatial3d = require('haylen.spatial3d')
        draw = graphics3d.debugDraw
        white = m.color(1, 1, 1, 1)
        origin = m.vec3(0, 0, 0)
        up = m.vec3(0, 1, 0)
        kept = graphics3d.newMesh({positions = {m.vec3(-1, -1, 0), m.vec3(1, -1, 0), m.vec3(0, 1, 0)}, normals = {m.vec3(0, 0, 1), m.vec3(0, 0, 1), m.vec3(0, 0, 1)}, indices = {1, 2, 3}, keepData = true})
        skeleton = animation3d.newSkeleton({{name = 'root'}, {name = 'arm', parent = 1, position = m.vec3(0, 1, 0)}})
        pose = animation3d.newPose(skeleton)
        pose:computeModelMatrices()
        clip = animation3d.newClip({name = 'lift', tracks = {animation3d.newTrack({target = 'crate', property = 'position', type = 'vec3', times = {0, 1}, values = {0, 0, 0, 0, 2, 0}})}})
        tree = spatial3d.newOctree(m.box3d(m.vec3(-4, -4, -4), m.vec3(4, 4, 4)))
        crate = require('haylen.nodes3d').tree(nodesWorld):add({position = m.vec3(0, 3, 0)})
        empty = tostring(graphics3d.bounds(crate))
        graphics3d.setMesh(crate:addComponent('mesh3d'), mesh, {graphics3d.newMaterial()})
    )");
    // clang-format on
    const std::vector<std::string> shapes{"draw:axes(m.mat4(), 1)", "draw:grid(origin, up, 10, white, {divisions = 4})", "draw:polarGrid(origin, up, 5, white, {rings = 3, sectors = 8})", "draw:plane(origin, up, 2, white)", "draw:cone(origin, up, 0.5, 2, white)", "draw:polyline({origin, up, m.vec3(1, 1, 0)}, white, {closed = true})", "draw:light(world:addLight({type = 'point', range = 3}), white)", "draw:camera(camera, white, {aspect = 2, distance = 10})", "draw:bounds(near, white)", "draw:bounds(crate, white)", "draw:skeleton(pose, m.mat4(), white, {names = true})", "draw:path(clip, 'crate', white, {points = 8})", "draw:normals(kept, m.mat4(), 0.2, white)", "draw:tree(tree, white, {maxDepth = 2})"};
    for (const std::string& shape : shapes) {
        EXPECT_EQ(render("graphics3d.render(world, camera)"), "nil");
        const std::size_t plain = getStats().drawCalls;
        EXPECT_EQ(lua(shape + " return 'drawn'"), "drawn") << shape;
        EXPECT_EQ(render("graphics3d.render(world, camera)"), "nil");
        EXPECT_GT(getStats().drawCalls, plain) << shape;
    }

    EXPECT_EQ(render("graphics3d.render(world, camera)"), "nil");
    const std::size_t plain = getStats().drawCalls;
    fixture.runLua("draw:line(origin, up, white, {duration = 10})");
    fixture.frames(5);
    EXPECT_GT(getStats().drawCalls, plain);
    EXPECT_EQ(lua("local box = graphics3d.bounds(crate) return empty .. ' ' .. box.min.y .. ' ' .. box.max.y"), "nil 2.0 4.0");
    EXPECT_NE(lua("draw:tangents(kept, m.mat4(), 0.2, white)").find("The mesh has no tangents to draw."), std::string::npos);
    EXPECT_NE(lua("draw:grid(origin, up, 10, white, {divisions = 0})").find("The option \"divisions\" of a debug drawing of 3D must be a whole number from 1 to 10000."), std::string::npos);
}

// A camera names its tone mapping, which a shader of the app adds under a name of its own and which leaves with its owner, reads the settings of its tone mapping and writes its colors in its output color space, and a shader that is no tone mapping or a name that one holds are refused.
TEST_F(Renderer3DTest, TakesTheToneMappingThatTheCameraNames) {
    // clang-format off
    fixture.runLua(R"(
        assets = require('haylen.assets')
        owner = {}
        connection = graphics3d.addToneMapping('soft', assets.shader('shaders/soft.shader'), {owner = owner})
        camera.post = {toneMapping = 'soft', toneSettings = m.vec4(2, 0, 0, 0)}
        camera.outputColorSpace = 'displayP3'
    )");
    // clang-format on
    EXPECT_EQ(lua("return camera.post.toneMapping .. ' ' .. camera.post.toneSettings.x .. ' ' .. camera.outputColorSpace .. ' ' .. graphics3d.newCamera().post.toneMapping .. ' ' .. graphics3d.newCamera().outputColorSpace"), "soft 2.0 displayP3 agx srgb");
    EXPECT_EQ(render("graphics3d.render(world, camera)"), "nil");

    fixture.runLua("owner = nil collectgarbage() collectgarbage()");
    EXPECT_NE(render("graphics3d.render(world, camera)").find("No tone mapping of 3D views has the name \"soft\". Add the tone mapping with \"addToneMapping\" before a camera names it."), std::string::npos);
    EXPECT_NE(lua("graphics3d.addToneMapping('agx', assets.shader('shaders/soft.shader'))").find("Another tone mapping of 3D views already has the name \"agx\"."), std::string::npos);
    EXPECT_NE(lua("graphics3d.addToneMapping('tint', assets.shader('shaders/tint.shader'))").find("The shader of the tone mapping of 3D views \"tint\" holds no variant of one program with the features of a color table, an automatic exposure, added light, a layer of a pair of eyes and the light of surfaces without tone mapping."), std::string::npos);
    EXPECT_NE(lua("camera.outputColorSpace = 'adobeRgb'").find("adobeRgb"), std::string::npos);
}

TEST_F(Renderer3DTest, AnswersWithClearSentencesForWrongCalls) {
    EXPECT_NE(render("graphics3d.render(world, camera, {orderr = 1})").find("Unknown option \"orderr\"."), std::string::npos);
    EXPECT_NE(render("graphics3d.render(camera, world)").find("haylen.RenderWorld3D"), std::string::npos);
    EXPECT_NE(render("camera.fieldOfView = 0 graphics3d.render(world, camera)").find("field of view"), std::string::npos);
    EXPECT_NE(lua("graphics3d.render(world, camera)").find("A 3D view draws only while the frame draws, such as in the render hook of a scene."), std::string::npos);
}

// A landscape app laid out on a wide phone draws a pane over the stage that its GUI laid out the frame before, so the frame in which the window turns to portrait places the pane past the edges of the new visible area, which the view clips instead of refusing.
TEST(Renderer3DTurnTest, DrawsAPaneLaidOutBeforeTheWindowTurned) {
    // clang-format off
    test::LuaFixture fixture{{{"haylen.json", R"({"orientation": "landscape", "design": {"width": 1920, "height": 1080, "scaling": "expand"}})"}, {"source/main.lua", R"(
        local m = require('haylen.math')
        local graphics3d = require('haylen.graphics3d')
        local viewport = require('haylen.viewport')
        local scene = require('haylen.scene')
        local camera = graphics3d.newCamera({position = m.vec3(0, 0, 5)})
        local stage
        scene.push({render = function(self)
            local visible = viewport.visibleRect()
            local view = stage or visible
            local ok, message = pcall(function()
                camera.viewport = {x = (view.x - visible.x) / visible.width, y = (view.y - visible.y) / visible.height, width = view.width / visible.width, height = view.height / visible.height}
                graphics3d.render(graphics3d.renderWorld(scene.world(self)), camera)
            end)
            left = camera.viewport.x
            renderError = renderError or (not ok and message or nil)
            stage = visible
        end})
    )"}}};
    // clang-format on

    ASSERT_TRUE(fixture.readShaders3D());
    fixture.device().resize({2340.0F, 1080.0F});
    fixture.frames(2);
    fixture.device().resize({1080.0F, 2340.0F});
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return tostring(renderError)"), "nil");
    EXPECT_EQ(fixture.engine().getService<haylen::graphics3d::Renderer3D>().getStats().views, 1U);
    EXPECT_EQ(fixture.lua("return tostring(left < 0)"), "true") << "The pane starts left of the visible area of the turned window.";
}

} // namespace haylen::lua::graphics3d
