#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"
#include "support/TestFiles.hpp"

namespace haylen::lua::graphics3d {

// Makes 3D cameras from Lua on the headless engine and places points through them in the screen and in destinations of their own.
class Camera3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        // clang-format off
        fixture.runLua(R"(
            m = require('haylen.math')
            graphics3d = require('haylen.graphics3d')
            function f(...)
                local texts = {}
                for index, value in ipairs({...}) do
                    texts[index] = string.format('%.2f', value + 0)
                end
                return table.concat(texts, ' ')
            end
        )");
        // clang-format on
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    test::LuaFixture fixture;
};

TEST_F(Camera3DTest, TakesItsOptionsAsProperties) {
    // clang-format off
    fixture.runLua(R"(
        camera = graphics3d.newCamera({position = m.vec3(0, 2, 5), target = m.vec3(0, 0, 0), fieldOfView = 1, nearPlane = 0.5, farPlane = 50,
            viewport = {x = 0, y = 0, width = 0.5, height = 1}, layers = 3, clear = 'depth', clearColor = {r = 0.2, g = 0.3, b = 0.4, a = 1}})
    )");
    // clang-format on

    EXPECT_EQ(lua("return camera.fieldOfView .. ' ' .. camera.nearPlane .. ' ' .. camera.farPlane .. ' ' .. camera.layers .. ' ' .. camera.clear .. ' ' .. camera.projection .. ' ' .. camera.fovAxis"), "1.0 0.5 50.0 3 depth perspective vertical");
    EXPECT_EQ(lua("return f(camera.forward.x, camera.forward.y, camera.forward.z)"), "0.00 -0.37 -0.93");
    EXPECT_EQ(lua("return camera.viewport.width .. ' ' .. tostring(camera.scissor) .. ' ' .. tostring(camera.physical) .. ' ' .. tostring(camera.obliquePlane)"), "0.5 nil nil nil");

    fixture.runLua("camera.edges = {left = -0.2} camera.physical = {focalLength = 35} camera.scissor = {x = 0, y = 0, width = 0.25, height = 0.5}");
    EXPECT_EQ(lua("return f(camera.edges.left, camera.edges.right, camera.physical.focalLength, camera.physical.sensor.y, camera.scissor.width)"), "-0.20 0.79 35.00 24.00 0.25");
    EXPECT_EQ(lua("return f(camera:verticalFieldOfView(1.5))"), "0.66");
}

// A list of clip planes that a script reads is a copy, so a camera takes a changed one once it is set again, and a refused one leaves the camera as it was.
TEST_F(Camera3DTest, CutsItsViewByAListOfClipPlanes) {
    fixture.runLua("camera = graphics3d.newCamera({clipPlanes = {m.plane3d(m.vec3(1, 0, 0), 2)}, clipMode = 'intersection'})");
    EXPECT_EQ(lua("return #graphics3d.newCamera().clipPlanes .. ' ' .. graphics3d.newCamera().clipMode .. ' ' .. camera.clipMode .. ' ' .. f(camera.clipPlanes[1].distance)"), "0 union intersection 2.00");

    EXPECT_EQ(lua("local planes = camera.clipPlanes planes[2] = m.plane3d(m.vec3(0, 1, 0), 0) local held = #camera.clipPlanes camera.clipPlanes = planes return held .. ' ' .. #camera.clipPlanes"), "1 2");
    EXPECT_NE(lua("local planes = {} for index = 1, 9 do planes[index] = m.plane3d(m.vec3(0, 1, 0), index) end camera.clipPlanes = planes").find("At most 8 clip planes cut a surface, not 9."), std::string::npos);
    EXPECT_EQ(lua("return #camera.clipPlanes"), "2");
}

// A camera holds the parameters of its views by the name of their collection, where a set keeps the uniforms it leaves out, while the scene holds its own.
TEST_F(Camera3DTest, HoldsTheParametersOfItsViewsNextToThoseOfTheScene) {
    // clang-format off
    EXPECT_EQ(lua(R"(
        local camera = graphics3d.newCamera({parameters = {reveal = {center = m.vec3(1, 2, 3), radius = 4}}})
        camera:updateParameters('reveal', {radius = 5})
        camera:updateParameters('lens', {tint = m.color(1, 0.5, 0.25, 1), rows = {1, 2, 3, 4, 5}})
        local reveal, lens = camera.parameters.reveal, camera.parameters.lens
        local texts = {f(reveal.center[1], reveal.center[3], reveal.radius, lens.tint.g, #lens.rows)}
        texts[2] = tostring(camera:removeParameters('lens')) .. ' ' .. tostring(camera.parameters.lens)
        graphics3d.setParameters('wind', {push = m.vec2(1, 2), time = 0})
        graphics3d.setParameters('wind', {time = 1.5})
        local wind = graphics3d.parameters('wind')
        texts[3] = f(wind.push[2], wind.time) .. ' ' .. tostring(graphics3d.parameters('reveal'))
        texts[4] = tostring(graphics3d.removeParameters('wind')) .. ' ' .. tostring(graphics3d.removeParameters('wind'))
        return table.concat(texts, ' | ')
    )"), "1.00 3.00 5.00 0.50 5.00 | true nil | 2.00 1.50 nil | true false");
    // clang-format on
    EXPECT_NE(lua("graphics3d.setParameters('strong wind', {time = 1})").find("The name of a collection of parameters is made of letters, digits and underscores"), std::string::npos);
    EXPECT_NE(lua("graphics3d.setParameters('wind', {1})").find("Tables of parameters only accept string keys."), std::string::npos);
    EXPECT_NE(lua("graphics3d.newCamera({parameters = {reveal = 1}})").find("The parameters \"reveal\" of a camera take a table of values"), std::string::npos);
}

// A camera takes the light of its view to the screen through AgX in the colors of sRGB unless its post chain names another tone mapping or it names another output color space, with the four settings of its tone mapping.
TEST_F(Camera3DTest, TakesTheToneMappingOfItsView) {
    fixture.runLua("camera = graphics3d.newCamera({post = {toneMapping = 'aces', toneSettings = m.vec4(1, 2, 3, 4)}, outputColorSpace = 'linear'})");
    EXPECT_EQ(lua("local post = camera.post return graphics3d.newCamera().post.toneMapping .. ' ' .. post.toneMapping .. ' ' .. camera.outputColorSpace .. ' ' .. f(post.toneSettings.x, post.toneSettings.w)"), "agx aces linear 1.00 4.00");

    fixture.runLua("camera.post = {toneMapping = 'none'} camera.outputColorSpace = 'displayP3'");
    EXPECT_EQ(lua("return camera.post.toneMapping .. ' ' .. camera.post.toneSettings.x .. ' ' .. camera.outputColorSpace"), "none 0.0 displayP3");
    EXPECT_NE(lua("camera.outputColorSpace = 'rec2020'").find("unknown value 'rec2020'"), std::string::npos);
}

// The post chain of a camera takes the look of AgX, the white point of Reinhard and a grading of its colors, whose defaults change nothing, and refuses values it cannot use.
TEST_F(Camera3DTest, GradesTheColorsOfItsView) {
    fixture.runLua("camera = graphics3d.newCamera({post = {toneMapping = 'reinhard', whitePoint = 6, agxLook = 'punchy'}})");
    EXPECT_EQ(lua("local post = camera.post return post.toneMapping .. ' ' .. post.whitePoint .. ' ' .. post.agxLook"), "reinhard 6.0 punchy");
    EXPECT_EQ(lua("local g = camera.post.grading return f(g.temperature, g.tint, g.saturation, g.contrast, g.brightness, g.gamma.y, g.gain.z)"), "6504.00 0.00 1.00 1.00 1.00 1.00 1.00");

    fixture.runLua("camera.post = {grading = {temperature = 3200, saturation = 0.5, lift = m.vec3(0.1, 0, 0)}}");
    EXPECT_EQ(lua("local g = camera.post.grading return f(g.temperature, g.saturation, g.lift.x, g.contrast)"), "3200.00 0.50 0.10 1.00");

    fixture.runLua("camera.post = nil");
    EXPECT_EQ(lua("local post = camera.post return post.toneMapping .. ' ' .. #post.effects .. ' ' .. f(post.grading.temperature, post.grading.saturation)"), "agx 0 6504.00 1.00");
    EXPECT_NE(lua("camera.post = {grading = {temperature = 900}}").find("The temperature of the grading of a camera must be from 1667 to 25000 kelvin."), std::string::npos);
    EXPECT_NE(lua("camera.post = {grading = {vibrance = 1}}").find("Unknown option \"vibrance\"."), std::string::npos);
    EXPECT_NE(lua("camera.post = {whitePoint = 0.5}").find("The white point of a camera must be a finite number of 1 or more."), std::string::npos);
    EXPECT_NE(lua("camera.post = {agxLook = 'sepia'}").find("unknown value 'sepia'"), std::string::npos);
}

// The post chain of a camera gives each effect that it names the settings of the table under the name of the effect, which the class of the effect reads and checks, keeps the own options of an effect without one, and refuses keys and settings that belong to no effect it names.
TEST_F(Camera3DTest, GivesTheEffectsOfItsPostChainSettingsOfTheirOwn) {
    fixture.runLua("camera = graphics3d.newCamera({post = {effects = {'bloom', 'lens'}, bloom = {intensity = 0.5, levels = 3}}})");
    EXPECT_EQ(lua("local post = camera.post return table.concat(post.effects, ',') .. ' ' .. f(post.bloom.intensity, post.bloom.threshold) .. ' ' .. post.bloom.levels .. ' ' .. tostring(post.lens)"), "bloom,lens 0.50 0.00 3 nil");

    fixture.runLua("camera.post = {effects = {'lens'}, lens = {vignette = 0.4}}");
    EXPECT_EQ(lua("local post = camera.post return table.concat(post.effects, ',') .. ' ' .. f(post.lens.vignette, post.lens.grain) .. ' ' .. tostring(post.bloom)"), "lens 0.40 0.00 nil");

    EXPECT_NE(lua("camera.post = {effects = {'bloom'}, bloom = {glow = 1}}").find("Unknown option \"glow\"."), std::string::npos);
    EXPECT_NE(lua("camera.post = {effects = {'bloom'}, bloom = {intensity = -1}}").find("The settings of the effect \"bloom\" in \"post\" are refused."), std::string::npos);
    EXPECT_NE(lua("camera.post = {lens = {vignette = 0.4}}").find("The settings \"lens\" of \"post\" are for an effect that \"effects\" does not name."), std::string::npos);
    EXPECT_NE(lua("camera.post = {tone = 'agx'}").find("Unknown option \"tone\"."), std::string::npos);
    EXPECT_NE(lua("camera.post = {effects = {'missing'}, missing = {}}").find("No effect of the lens of 3D views has the name \"missing\"."), std::string::npos);
    EXPECT_NE(lua("camera.post = {effects = {'grading'}}").find("The effect \"grading\" has the name of a key of \"post\"."), std::string::npos);
    EXPECT_EQ(lua("return table.concat(camera.post.effects, ',') .. ' ' .. f(camera.post.lens.vignette)"), "lens 0.40");
}

// The table of an effect in the post chain of a camera takes a mask of the pixels it changes next to its settings, and a table with a mask alone leaves the effect with its own options.
TEST_F(Camera3DTest, MasksTheEffectsOfItsPostChain) {
    fixture.runLua("camera = graphics3d.newCamera({post = {effects = {'bloom', 'lens'}, bloom = {intensity = 0.5, mask = {layers = 2, stencil = 3}}, lens = {mask = {invert = true}}}})");
    EXPECT_EQ(lua("local bloom = camera.post.bloom return f(bloom.intensity) .. ' ' .. bloom.mask.layers .. ' ' .. bloom.mask.stencil .. ' ' .. tostring(bloom.mask.invert)"), "0.50 2 3 false");
    EXPECT_EQ(lua("local lens = camera.post.lens return tostring(lens.vignette) .. ' ' .. lens.mask.layers .. ' ' .. tostring(lens.mask.stencil) .. ' ' .. tostring(lens.mask.invert)"), "nil 4294967295 nil true");

    EXPECT_NE(lua("camera.post = {effects = {'bloom'}, bloom = {mask = {layer = 1}}}").find("Unknown option \"layer\"."), std::string::npos);
    EXPECT_NE(lua("camera.post = {effects = {'bloom'}, bloom = {mask = {stencil = 300}}}").find("out of range"), std::string::npos);
    EXPECT_NE(lua("camera.post = {effects = {'bloom'}, bloom = {mask = 2}}").find("The mask of the effect \"bloom\" in \"post\" must be a table with \"layers\", \"stencil\" and \"invert\"."), std::string::npos);
    EXPECT_NE(lua("camera.post = {effects = {'missing'}, missing = {mask = {}}}").find("No effect of the lens of 3D views has the name \"missing\"."), std::string::npos);
    EXPECT_EQ(lua("return camera.post.bloom.mask.stencil"), "3");
}

// A camera adapts its exposure with the defaults of an automatic exposure for what its table leaves out, keeps the exposure of its camera without one, and refuses speeds and stops it cannot use.
TEST_F(Camera3DTest, AdaptsItsExposureWhenItAsksForIt) {
    EXPECT_EQ(lua("return tostring(graphics3d.newCamera().autoExposure)"), "nil");
    fixture.runLua("camera = graphics3d.newCamera({autoExposure = {compensation = 0.5, speedDown = 2}})");
    EXPECT_EQ(lua("local a = camera.autoExposure return f(a.minStops, a.maxStops, a.compensation, a.speedUp, a.speedDown)"), "-4.00 4.00 0.50 3.00 2.00");

    fixture.runLua("camera.autoExposure = nil");
    EXPECT_EQ(lua("return tostring(camera.autoExposure)"), "nil");
    EXPECT_NE(lua("camera.autoExposure = {speedUp = 0}").find("The speeds of the automatic exposure of a camera must be finite numbers of stops each second above 0."), std::string::npos);
    EXPECT_NE(lua("camera.autoExposure = {key = 1}").find("Unknown option \"key\"."), std::string::npos);
}

// A color table of the asset type `colorLut` is a volume texture that the grading takes with its strength, while a flat texture or a strength outside 0 to 1 raises its sentence.
TEST_F(Camera3DTest, GradesThroughAColorTable) {
    fixture.package().setFile("content/looks/invert.cube", test::TestFiles::bytes("LUT_3D_SIZE 2\n1 1 1\n0 1 1\n1 0 1\n0 0 1\n1 1 0\n0 1 0\n1 0 0\n0 0 0\n"));
    fixture.runLua("assets = require('haylen.assets') look = assets.load('looks/invert.cube') camera = graphics3d.newCamera({post = {grading = {lut = look, lutStrength = 0.5}}})");
    EXPECT_EQ(lua("return look.kind .. ' ' .. look.width .. ' ' .. look.depth .. ' ' .. look.format .. ' ' .. camera.post.grading.lutStrength .. ' ' .. tostring(camera.post.grading.lut ~= nil)"), "volume 2 2 rgba16Float 0.5 true");
    EXPECT_NE(lua("camera.post = {grading = {lut = require('haylen.graphics').newTexture(2, 2)}}").find("The color table of the grading of a camera must be a volume texture"), std::string::npos);
    EXPECT_NE(lua("camera.post = {grading = {lut = look, lutStrength = 2}}").find("The strength of the color table of the grading of a camera must be from 0 to 1."), std::string::npos);
}

// A camera clears to a background image with the defaults of a background for what its table leaves out, a transform of its texture coordinates and a depth with its own transform, takes every default back with `nil`, draws the depth of its opaque surfaces first only when it asks for it, and refuses a background it cannot draw.
TEST_F(Camera3DTest, ClearsToABackgroundImageAndDrawsADepthPrepassWhenItAsksForThem) {
    fixture.runLua("image = require('haylen.graphics').newTexture(4, 2) camera = graphics3d.newCamera({clear = 'image', background = {image = image, fit = 'contain'}, depthPrepass = true})");
    EXPECT_EQ(lua("local b = camera.background return camera.clear .. ' ' .. b.fit .. ' ' .. b.intensity .. ' ' .. tostring(b.image == image) .. ' ' .. tostring(camera.depthPrepass)"), "image contain 1.0 true true");

    fixture.runLua("camera.background = {image = image, intensity = 2, transform = require('haylen.math').mat3(0, 1, 0, 1, 0, 0, 0, 0, 1)}");
    EXPECT_EQ(lua("return camera.background.fit .. ' ' .. camera.background.intensity .. ' ' .. camera.background.transform:get(1, 2) .. ' ' .. camera.background.transform:get(1, 1)"), "cover 2.0 1.0 0.0");

    fixture.runLua("depth = require('haylen.graphics').newTexture(2, 2) camera.background = {depth = depth, depthTransform = require('haylen.math').mat3(0, 1, 0, 1, 0, 0, 0, 0, 1)}");
    EXPECT_EQ(lua("return tostring(camera.background.depth == depth) .. ' ' .. camera.background.depthTransform:get(1, 2) .. ' ' .. tostring(camera.background.image)"), "true 1.0 nil");

    fixture.runLua("camera.background = nil");
    EXPECT_EQ(lua("return tostring(camera.background.depth) .. ' ' .. tostring(camera.background.image) .. ' ' .. tostring(graphics3d.newCamera().depthPrepass)"), "nil nil false");
    EXPECT_EQ(lua("camera.transparency = 'weighted' return camera.transparency .. ' ' .. graphics3d.newCamera().transparency .. ' ' .. graphics3d.newCamera({transparency = 'weighted'}).transparency"), "weighted sorted weighted");
    EXPECT_NE(lua("camera.background = {intensity = -1}").find("The intensity of the background of a camera must be a finite number of at least 0."), std::string::npos);
    EXPECT_NE(lua("camera.background = {transform = require('haylen.math').mat3(1, 0, 0.5, 0, 1, 0, 0, 0, 1)}").find("The transforms of the background of a camera must be 2D affine transforms of finite numbers, whose last row is 0, 0, 1."), std::string::npos);
    EXPECT_NE(lua("camera.background = {depthTransform = require('haylen.math').mat3(1, 0, 0, 0, 1, 2, 0, 0, 1)}").find("The transforms of the background of a camera must be 2D affine transforms of finite numbers, whose last row is 0, 0, 1."), std::string::npos);
    EXPECT_NE(lua("camera.background = {fit = 'fill'}").find("unknown value 'fill'"), std::string::npos);
    EXPECT_NE(lua("camera.background = {picture = image}").find("Unknown option \"picture\"."), std::string::npos);
}

// A camera shows a panorama of its background around the view, of the whole turn or of the half turn in front, with a stereo layout whose half the eye of the camera reads, turned around the up axis, and refuses a panorama with a depth.
TEST_F(Camera3DTest, ShowsAPanoramaBackgroundForTheEyeItSeesFor) {
    fixture.runLua("image = require('haylen.graphics').newTexture(4, 4) camera = graphics3d.newCamera({clear = 'image', background = {image = image, projection = 'equirect360', layout = 'topAndBottom', rotation = 1.5}})");
    EXPECT_EQ(lua("local b = camera.background return b.projection .. ' ' .. b.layout .. ' ' .. b.rotation .. ' ' .. camera.stereoEye"), "equirect360 topAndBottom 1.5 left");
    EXPECT_EQ(lua("camera.stereoEye = 'right' camera.background = {image = image} local b = camera.background return b.projection .. ' ' .. b.layout .. ' ' .. b.rotation .. ' ' .. camera.stereoEye"), "flat mono 0.0 right");
    EXPECT_EQ(lua("return graphics3d.newCamera({stereoEye = 'right'}).stereoEye"), "right");
    EXPECT_NE(lua("camera.background = {image = image, projection = 'equirect180', depth = image}").find("A panorama in the background of a camera takes no depth, which only a flat image of the view takes. Take the depth away, or make the background flat."), std::string::npos);
    EXPECT_NE(lua("camera.background = {rotation = 0 / 0}").find("The rotation of the background of a camera must be a finite number of radians."), std::string::npos);
    EXPECT_NE(lua("camera.background = {layout = 'overUnder'}").find("unknown value 'overUnder'"), std::string::npos);
}

// The debug view of a camera and the one of every camera take the names of the views, start at none and refuse any other name.
TEST_F(Camera3DTest, PicksADebugViewForOneCameraOrForEveryOne) {
    EXPECT_EQ(lua("return graphics3d.newCamera().debugView .. ' ' .. graphics3d.newCamera({debugView = 'overdraw'}).debugView .. ' ' .. graphics3d.debugView()"), "none overdraw none");
    EXPECT_EQ(lua("graphics3d.setDebugView('lightComplexity') local shown = graphics3d.debugView() graphics3d.setDebugView('none') return shown .. ' ' .. graphics3d.debugView()"), "lightComplexity none");
    EXPECT_NE(lua("graphics3d.setDebugView('heat')").find("unknown value 'heat'"), std::string::npos);
}

// A camera spreads its depth by the logarithm of the distance only when it asks for it.
TEST_F(Camera3DTest, TakesLogarithmicDepthWhenItAsksForIt) {
    fixture.runLua("camera = graphics3d.newCamera({logarithmicDepth = true, farPlane = 1e7})");
    EXPECT_EQ(lua("return tostring(graphics3d.newCamera().logarithmicDepth) .. ' ' .. tostring(camera.logarithmicDepth)"), "false true");

    fixture.runLua("camera.logarithmicDepth = false");
    EXPECT_EQ(lua("return tostring(camera.logarithmicDepth)"), "false");
}

TEST_F(Camera3DTest, SetsHowLongTheLevelsOfDetailChange) {
    EXPECT_EQ(lua("return graphics3d.newCamera().lodFadeDuration .. ' ' .. graphics3d.newCamera({lodFadeDuration = 0}).lodFadeDuration"), "0.25 0.0");
    EXPECT_NE(lua("graphics3d.newCamera({lodFadeDuration = -1})").find("The seconds in which the levels of detail of a camera change must be a finite number of 0 or more."), std::string::npos);
}

// A camera skips what its occluders hide unless the app turns the test off.
TEST_F(Camera3DTest, TurnsTheCullingOfOccludersOff) {
    EXPECT_EQ(lua("return tostring(graphics3d.newCamera().occlusionCulling) .. ' ' .. tostring(graphics3d.newCamera({occlusionCulling = false}).occlusionCulling)"), "true false");
}

TEST_F(Camera3DTest, ProjectsUnprojectsAndCastsRaysThroughADestination) {
    fixture.runLua("camera = graphics3d.newCamera({position = m.vec3(0, 0, 5)}) area = {x = 0, y = 0, width = 100, height = 100}");

    EXPECT_EQ(lua("return f(camera:project(m.vec3(0.5, 0.5, 0.5), area))"), "59.62 40.38 4.50");
    EXPECT_EQ(lua("local point = camera:unproject(50, 50, 10, area) return f(point.x, point.y, point.z)"), "0.00 0.00 -5.00");
    EXPECT_EQ(lua("local ray = camera:ray(50, 50, area) return f(ray.direction.z, ray.origin.z)"), "-1.00 4.90");
    EXPECT_EQ(lua("local view = camera:viewArea({x = 10, y = 0, width = 200, height = 100}) return view.x .. ' ' .. view.width"), "10.0 200.0");
    EXPECT_EQ(lua("local x, y = camera:project(m.vec3(0, 0, 0)) local view = camera:viewArea() return tostring(math.abs(x - (view.x + view.width / 2)) < 0.001)"), "true");
    EXPECT_EQ(lua("local projection = camera:projectionMatrix(640, 360) return f(projection:get(1, 1) * 640 / 360)"), lua("return f(camera:projectionMatrix(360, 360):get(1, 1))"));
}

TEST_F(Camera3DTest, AnswersWithClearSentencesForWrongValues) {
    fixture.runLua("camera = graphics3d.newCamera()");

    EXPECT_NE(lua("graphics3d.newCamera({fieldOfVeiw = 1})").find("Unknown option \"fieldOfVeiw\"."), std::string::npos);
    EXPECT_NE(lua("camera.fieldOfView = 4").find("The field of view of a camera must be an angle above 0 and below pi radians."), std::string::npos);
    EXPECT_NE(lua("camera.viewport = {x = 0.5, y = 0, width = 0, height = 1}").find("The viewport and the scissor of a camera must be rectangles of finite numbers with a width and a height above 0."), std::string::npos);
    EXPECT_NE(lua("camera.scissor = {x = 0, y = 0 / 0, width = 1, height = 1}").find("The viewport and the scissor of a camera must be rectangles of finite numbers with a width and a height above 0."), std::string::npos);
    EXPECT_EQ(lua("camera.viewport = {x = -0.25, y = 0, width = 1.5, height = 1} return camera.viewport.x"), "-0.25");
    EXPECT_EQ(lua("camera.physical = {aperture = 16, shutterTime = 0.01, iso = 100} local sunny = camera:ev100() camera.physical = nil return string.format('%.2f', sunny) .. ' ' .. tostring(camera:ev100())"), "14.64 nil");
    EXPECT_EQ(lua("camera.exposure = 2 local plain = camera:appliedExposure() camera.physical = {aperture = 16, shutterTime = 0.01, iso = 100} local physical = camera:appliedExposure() camera.physical = nil return plain .. ' ' .. tostring(physical < 0.001) .. ' ' .. camera:appliedExposure()"), "2.0 true 2.0");
    EXPECT_NE(lua("camera.physical = {aperture = 0}").find("The focal length, the sensor, the aperture, the shutter time and the ISO of a physical camera must be finite numbers above 0."), std::string::npos);
    EXPECT_NE(lua("camera.projection = 'fisheye'").find("fisheye"), std::string::npos);
    EXPECT_NE(lua("camera:lookAt(camera.position)").find("A camera cannot look at its own position, so the point it looks at must lie apart from it."), std::string::npos);
}

TEST_F(Camera3DTest, TakesTheSamplesOfItsViewOrLeavesThemToTheQuality) {
    EXPECT_EQ(fixture.lua("local camera = graphics3d.newCamera({samples = 8}) local before = camera.samples camera.samples = nil return before .. ' ' .. tostring(camera.samples)"), "8 nil");
    EXPECT_NE(fixture.lua("graphics3d.newCamera({samples = 3})").find("The samples of a camera must be 1, 2, 4 or 8."), std::string::npos);

    // The module tells the samples of the views of the cameras that name none, their depth and their state.
    EXPECT_EQ(fixture.lua("local convention = graphics3d.depthConvention() return graphics3d.defaultSamples() .. ' ' .. graphics3d.depthFormat() .. ' ' .. convention.depthRange .. ' ' .. tostring(convention.reversed) .. ' ' .. tostring(graphics3d.capturing()) .. ' ' .. tostring(graphics3d.settling())"), "4 depth32Float zeroToOne true false false");
}

// A camera names the format its view draws its light into, or leaves it to the device, whose format the module tells, and refuses a format for anything but light.
TEST_F(Camera3DTest, TakesTheColorFormatOfItsViewOrLeavesItToTheDevice) {
    EXPECT_EQ(fixture.lua("local camera = graphics3d.newCamera({colorFormat = 'rg11B10Float'}) local before = camera.colorFormat camera.colorFormat = nil return before .. ' ' .. tostring(camera.colorFormat) .. ' ' .. graphics3d.colorFormat()"), "rg11B10Float nil rgba16Float");
    EXPECT_NE(fixture.lua("graphics3d.newCamera({colorFormat = 'r8'})").find("A camera draws its light into \"rgba16Float\", \"rg11B10Float\" or \"rgba8Srgb\", not into \"r8\"."), std::string::npos);
}

// A screen projection faces its screen from the position of the camera, and the eyes of a stereo camera stand apart along its right axis with views of their own.
TEST_F(Camera3DTest, LooksThroughScreensAndWithTwoEyes) {
    fixture.runLua("camera = graphics3d.newCamera({projection = 'screen', position = m.vec3(0.2, 0, 2), screen = {lowerLeft = m.vec3(-1, -0.5, 0), lowerRight = m.vec3(1, -0.5, 0), upperLeft = m.vec3(-1, 0.5, 0)}, stereo = {eyeSeparation = 0.1}})");
    EXPECT_EQ(lua("return f(camera.screen.lowerRight.x, camera.forward.z, camera.stereo.eyeSeparation, camera.stereo.convergence)"), "1.00 -1.00 0.10 2.00");
    EXPECT_EQ(lua("return f(camera:eyePosition('left').x, camera:eyePosition('right').x, camera:eyeViewMatrix('right'):translation().x)"), "0.15 0.25 -0.25");
    EXPECT_EQ(lua("return tostring(camera:eyeProjectionMatrix('left', 200, 100):get(1, 3) ~= camera:eyeProjectionMatrix('right', 200, 100):get(1, 3))"), "true");
    EXPECT_EQ(lua("local before = camera.stereo.layout .. ' ' .. tostring(camera.stereo.swapEyes) camera.stereo = {layout = 'interlacedLines', swapEyes = true} return before .. ' ' .. camera.stereo.layout .. ' ' .. tostring(camera.stereo.swapEyes)"), "sideBySide false interlacedLines true");

    fixture.runLua("camera.stereo = {layout = 'lenses', lenses = {displayWidth = 0.15, distortion = m.vec2(0.2, 0.1)}}");
    EXPECT_EQ(lua("local lenses = camera.stereo.lenses return camera.stereo.layout .. ' ' .. f(lenses.displayWidth, lenses.separation, lenses.distortion.x, lenses.distortion.y, lenses.aberration.x)"), "lenses 0.15 0.06 0.20 0.10 0.00");
    EXPECT_NE(lua("camera.stereo = {lenses = {displayWidth = 0.05}}").find("with the display wider than the separation"), std::string::npos);
    EXPECT_NE(lua("camera.stereo = {lenses = {width = 1}}").find("Unknown option \"width\"."), std::string::npos);

    fixture.runLua("camera.stereo = nil");
    EXPECT_EQ(lua("return tostring(camera.stereo)"), "nil");
    EXPECT_NE(lua("camera:eyePosition('left')").find("The camera has no stereo."), std::string::npos);
    EXPECT_NE(lua("camera.stereo = {eyeSeparation = -1}").find("The eye separation and the convergence of a stereo camera must be finite numbers of meters above 0."), std::string::npos);
    EXPECT_NE(lua("camera.screen = {upperLeft = m.vec3(0, 1, 0)}").find("must be finite points of a rectangle"), std::string::npos);
    EXPECT_NE(lua("camera.stereo = {eyes = 2}").find("Unknown option \"eyes\"."), std::string::npos);
}

// A camera starts from the camera of the `graphics3d` section of `haylen.json`, which its options change.
TEST(Camera3DSettingsTest, StartsFromTheCameraOfTheGraphics3DSectionOfHaylenJson) {
    test::LuaFixture fixture({{"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "graphics3d": {"quality": "medium", "toneMapping": "aces"}})"}});
    fixture.runLua("graphics3d = require('haylen.graphics3d')");

    EXPECT_EQ(fixture.lua("local camera = graphics3d.newCamera() return camera.antialiasing .. ' ' .. tostring(camera.samples) .. ' ' .. graphics3d.defaultSamples() .. ' ' .. camera.post.toneMapping"), "fxaa nil 1 aces");
    EXPECT_EQ(fixture.lua("return graphics3d.newCamera({samples = 4, resolutionScale = 2}).samples"), "4");
}

// The views take as many lights as the key `lights` of the `graphics3d` section of `haylen.json` budgets, and 1024 without it.
TEST(Camera3DSettingsTest, TakesTheLightBudgetOfTheGraphics3DSectionOfHaylenJson) {
    {
        test::LuaFixture budgeted({{"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "graphics3d": {"lights": 2048}})"}});
        EXPECT_EQ(budgeted.lua("return require('haylen.graphics3d').maxViewLights()"), "2048");
    }

    test::LuaFixture standard;
    EXPECT_EQ(standard.lua("return require('haylen.graphics3d').maxViewLights()"), "1024");
}

} // namespace haylen::lua::graphics3d
