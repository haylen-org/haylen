#include <gtest/gtest.h>

#include <lua.hpp>

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "gpu/NullDevice.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/RenderGraph.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "support/GiveUpCheck.hpp"
#include "support/LuaFixture.hpp"
#include "support/TestFiles.hpp"
#include "support/TestPaths.hpp"

namespace haylen::lua::graphics {

TEST(GraphicsTest, CreatesTexturesAndRenderTargets) {
    const std::vector<std::uint8_t> image = test::TestFiles::pngImage(16, 8, 0xFFFFFFFFU);
    test::LuaFixture fixture({{"content/images/hero.png", std::string(image.begin(), image.end())}});
    fixture.runLua("graphics = require('haylen.graphics') hero = require('haylen.assets').texture('images/hero.png')");

    EXPECT_EQ(fixture.lua("return hero.width .. 'x' .. hero.height"), "16x8");
    EXPECT_EQ(fixture.lua("return hero == require('haylen.assets').texture('images/hero.png') and hero ~= graphics.whiteTexture()"), "true");
    EXPECT_EQ(fixture.lua("local white = graphics.whiteTexture() return white.width .. 'x' .. white.height .. ' ' .. tostring(white == graphics.whiteTexture())"), "1x1 true");
    EXPECT_EQ(fixture.lua("local t = graphics.newTexture(4, 2, {fill = '#FF0000', filter = 'linear'}) return t.width .. 'x' .. t.height .. ' ' .. t.filter .. ' ' .. t.wrapU"), "4x2 linear clamp");
    EXPECT_EQ(fixture.lua("local t = graphics.newTexture(1, 1, {wrap = 'mirror'}) return t.filter .. ' ' .. t.wrapV"), "linear mirror");
    EXPECT_NE(fixture.lua("return graphics.newTexture(2, 2, 5)").find("bad argument #3 to 'newTexture' (table expected, got number)"), std::string::npos);
    EXPECT_EQ(fixture.lua("local t = graphics.newTexture(1, 1, {pixels = string.char(255, 0, 0, 255)}) return t.width"), "1");
    EXPECT_NE(fixture.lua("return graphics.newTexture(2, 2, {pixels = 'short'})").find("error: "), std::string::npos);
    EXPECT_EQ(fixture.lua("return graphics.maxTextureSize()"), "16384");
    EXPECT_EQ(fixture.lua("return graphics.depthRange()"), "zeroToOne");

    // A size beyond the device fails before its pixels are allocated.
    EXPECT_NE(fixture.lua("return graphics.newTexture(2147483647, 2147483647)").find("Texture dimensions exceed the device limit."), std::string::npos);
    EXPECT_EQ(fixture.lua("local target = graphics.newRenderTarget(64, 32, {wrap = 'repeat'}) return target.width .. 'x' .. target.height .. ' ' .. target.texture.width"), "64x32 64");
    EXPECT_NE(fixture.lua("return graphics.newRenderTarget(0, 32)").find("error: "), std::string::npos);
    EXPECT_NE(fixture.lua("return graphics.newRenderTarget(4, 4, {filter = 'blurry'})").find("error: "), std::string::npos);
    EXPECT_EQ(fixture.lua("return graphics.apiName()"), "none");
}

// The capabilities of the device and what it does with each pixel format reach Lua as tables.
TEST(GraphicsTest, ReportsTheCapabilitiesOfTheDeviceAndOfEachFormat) {
    test::LuaFixture fixture;
    fixture.runLua("graphics = require('haylen.graphics') capabilities = graphics.capabilities()");

    EXPECT_EQ(fixture.lua("return capabilities.maxTextureSize .. ' ' .. capabilities.maxArrayLayers .. ' ' .. capabilities.maxVolumeSize .. ' ' .. capabilities.maxCubeSize"), "16384 2048 2048 16384");
    EXPECT_EQ(fixture.lua("return capabilities.depthRange .. ' ' .. tostring(capabilities.independentBlend) .. ' ' .. tostring(capabilities.gpuTiming)"), "zeroToOne false false");
    EXPECT_EQ(fixture.lua("local s = graphics.formatSupport('rgba16Float') return tostring(s.sample) .. tostring(s.filter) .. tostring(s.render) .. tostring(s.blend) .. ' ' .. table.concat(s.sampleCounts, ',')"), "truetruetruetrue 1,2,4,8");
    EXPECT_EQ(fixture.lua("return tostring(capabilities.multisampledTextures) .. ' ' .. table.concat(graphics.formatSupport('rgba16Float').sampledCounts, ',') .. ' ' .. #graphics.formatSupport('depth32Float').sampledCounts"), "true 2,4,8 0");
    EXPECT_EQ(fixture.lua("local s = graphics.formatSupport('rgba32Float') return tostring(s.filter) .. ' ' .. tostring(s.blend) .. ' ' .. tostring(s.storage)"), "false false true");
    EXPECT_EQ(fixture.lua("local s = graphics.formatSupport('astc6x6Srgb') return tostring(s.sample) .. ' ' .. tostring(s.render) .. ' ' .. tostring(s.blockCopies) .. ' ' .. #s.sampleCounts"), "true false true 0");
    EXPECT_EQ(fixture.lua("local s = graphics.formatSupport('depth32Float') return tostring(s.render) .. ' ' .. tostring(s.filter) .. ' ' .. tostring(s.compareFilter) .. ' ' .. tostring(graphics.formatSupport('rgba8').compareFilter)"), "true false true false");
    EXPECT_NE(fixture.lua("return graphics.formatSupport('rgba7')").find("unknown value 'rgba7'"), std::string::npos);
}

// The render graph that compiled last reaches Lua as tables, with its passes and the images of the device counted from 1, and a step and a pass that the graph dropped have no pass of the device.
TEST(GraphicsTest, DescribesTheRenderGraphThatCompiledLast) {
    using RenderGraph = haylen::graphics::RenderGraph;
    test::LuaFixture fixture;
    RenderGraph& graph = fixture.engine().getFrameComposer().getRenderGraph();
    const haylen::graphics::RenderTarget target = fixture.engine().getGraphics().createRenderTarget(16, 16);
    graph.clear();
    const RenderGraph::Resource output = graph.importImage("target", target.getColorAttachment(0), {.width = 16, .height = 16, .format = target.getTexture().getFormat()});
    const RenderGraph::Resource scene = graph.createImage("scene", {.width = 16, .height = 16});
    const RenderGraph::Pass draw = graph.addPass("draw", [](const RenderGraph&) {});
    const RenderGraph::Pass present = graph.addPass("present", [](const RenderGraph&) {});
    const RenderGraph::Pass idle = graph.addPass("idle", [](const RenderGraph&) {});
    graph.read(present, graph.writeColor(draw, scene));
    static_cast<void>(graph.writeColor(present, output));
    static_cast<void>(graph.writeColor(idle, graph.createImage("unused", {.width = 16, .height = 16})));
    graph.addStep("step", [](const RenderGraph&) {});
    graph.compile();
    fixture.runLua("graph = require('haylen.graphics').renderGraph()");

    EXPECT_EQ(fixture.lua("return #graph.passes .. ' ' .. graph.passes[1].name .. ' ' .. graph.passes[1].devicePass .. ' ' .. graph.passes[2].devicePass .. ' ' .. tostring(graph.passes[3].devicePass)"), "4 draw 1 2 nil");
    EXPECT_EQ(fixture.lua("return tostring(graph.passes[3].step) .. ' ' .. tostring(graph.passes[4].step) .. ' ' .. tostring(graph.passes[4].devicePass)"), "false true nil");
    EXPECT_EQ(fixture.lua("local scene = graph.images[2] return scene.name .. ' ' .. scene.width .. 'x' .. scene.height .. ' ' .. scene.format .. ' ' .. tostring(scene.imported) .. ' ' .. tostring(scene.memoryless) .. ' ' .. scene.deviceImage"), "scene 16x16 rgba8 false false 1");
    EXPECT_EQ(fixture.lua("return tostring(graph.images[1].imported) .. ' ' .. tostring(graph.images[3].deviceImage)"), "true nil");
    EXPECT_EQ(fixture.lua("return graph.devicePasses .. ' ' .. graph.deviceImages .. ' ' .. graph.imageBytes .. ' ' .. graph.deviceImageBytes"), "2 1 1024 1024");
}

// A render target takes its colors, its depth, its samples, a kept depth with its resolve and whether it is memoryless from its options, shows them as properties, and refuses what the device cannot draw with a sentence, while the capabilities name the depth resolves and the memoryless attachments of the device.
TEST(GraphicsTest, MakesRenderTargetsOfColorsADepthAndSamples) {
    test::LuaFixture fixture;
    fixture.runLua("graphics = require('haylen.graphics')");

    EXPECT_EQ(fixture.lua("local t = graphics.newRenderTarget(16, 8) return #t.textures .. ' ' .. t.colorFormats[1] .. ' ' .. tostring(t.depthFormat) .. ' ' .. t.sampleCount .. ' ' .. tostring(t.depthTexture) .. ' ' .. tostring(t.memoryless)"), "1 rgba8 nil 1 nil false");
    // clang-format off
    fixture.runLua(R"(
        scene = graphics.newRenderTarget(16, 8, {
            filter = 'linear',
            colorFormats = {'rgba16Float', 'rgba8'},
            depthFormat = 'depth32Float',
            sampleCount = 4,
            depthTexture = true,
            depthResolve = 'max',
            memoryless = true,
        })
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return #scene.textures .. ' ' .. table.concat(scene.colorFormats, ',') .. ' ' .. scene.depthFormat .. ' ' .. scene.sampleCount .. ' ' .. tostring(scene.memoryless)"), "2 rgba16Float,rgba8 depth32Float 4 true");
    EXPECT_EQ(fixture.lua("return scene.textures[2].format .. ' ' .. scene.textures[1].filter .. ' ' .. scene.depthTexture.format .. ' ' .. scene.depthTexture.filter .. ' ' .. tostring(scene.texture == scene.textures[1])"), "rgba8 linear depth32Float nearest true");
    EXPECT_EQ(fixture.lua("local c = graphics.capabilities() return table.concat(c.depthResolves, ',') .. ' ' .. tostring(c.memorylessAttachments)"), "sampleZero,min,max true");

    EXPECT_NE(fixture.lua("return graphics.newRenderTarget(4, 4, {colorFormats = {}})").find("A render target has from 1 to 4 colors, not 0."), std::string::npos);
    EXPECT_NE(fixture.lua("return graphics.newRenderTarget(4, 4, {sampleCount = 3})").find("The samples of a render target are a power of two from 1, not 3."), std::string::npos);
    EXPECT_NE(fixture.lua("return graphics.newRenderTarget(4, 4, {colorFormats = {'rgba32Float'}})").find("The graphics API \"none\" of this device samples the format \"rgba32Float\" only without filtering"), std::string::npos);
    EXPECT_NE(fixture.lua("return graphics.newRenderTarget(4, 4, {depthTexture = true})").find("A render target keeps a depth texture only with a \"depthFormat\"."), std::string::npos);
    EXPECT_NE(fixture.lua("return graphics.newRenderTarget(4, 4, {depthFormat = 'rgba8'})").find("draws into no depth of the format \"rgba8\""), std::string::npos);
    EXPECT_NE(fixture.lua("return graphics.newRenderTarget(4, 4, {depthResolve = 'average'})").find("average"), std::string::npos);
    EXPECT_NE(fixture.lua("return graphics.newRenderTarget(4, 4, {stencil = true})").find("Unknown option \"stencil\"."), std::string::npos);
}

// The sampling of a texture follows its options on each axis, with anisotropy, levels of detail, a bias and a border color that the device checks.
TEST(GraphicsTest, SamplesTexturesAsTheirOptionsSay) {
    test::LuaFixture fixture;
    fixture.runLua("graphics = require('haylen.graphics')");

    EXPECT_EQ(fixture.lua("local t = graphics.newTexture(4, 4, {wrap = 'repeat', wrapV = 'mirror'}) return t.wrapU .. ' ' .. t.wrapV .. ' ' .. t.wrapW"), "repeat mirror repeat");
    EXPECT_EQ(fixture.lua("local t = graphics.newTexture(4, 4, {wrapV = 'border', borderColor = 'opaqueWhite'}) return t.wrapU .. ' ' .. t.wrapV .. ' ' .. t.borderColor"), "clamp border opaqueWhite");
    EXPECT_EQ(fixture.lua("local t = graphics.newTexture(4, 4, {filter = 'linear'}) return t.anisotropy"), "16");
    EXPECT_EQ(fixture.lua("local t = graphics.newTexture(4, 4, {filter = 'linear', anisotropy = 4}) return t.anisotropy"), "4");
    EXPECT_EQ(fixture.lua("local t = graphics.newTexture(4, 4, {filter = 'nearest'}) return t.anisotropy .. ' ' .. t.lodBias .. ' ' .. t.minLod .. ' ' .. t.maxLod"), "1 0.0 0.0 1000.0");
    EXPECT_EQ(fixture.lua("local t = graphics.newTexture(4, 4, {filter = 'linear', lodBias = -1, minLod = 1, maxLod = 2}) return t.lodBias .. ' ' .. t.minLod .. ' ' .. t.maxLod"), "-1.0 1.0 2.0");
    EXPECT_NE(fixture.lua("return graphics.newTexture(4, 4, {filter = 'linear', anisotropy = 32})").find("The texture option \"anisotropy\" takes from 1 to 16 samples on this device, not 32."), std::string::npos);
    EXPECT_NE(fixture.lua("return graphics.newTexture(4, 4, {filter = 'nearest', anisotropy = 4})").find("Anisotropic filtering takes the filter \"linear\", also for \"minFilter\" and \"mipFilter\", and mipmaps."), std::string::npos);
    EXPECT_EQ(fixture.lua("local t = graphics.newTexture(4, 4, {filter = 'linear'}) return t.minFilter .. ' ' .. t.mipFilter .. ' ' .. t.mipLevels"), "linear linear 3");
    EXPECT_EQ(fixture.lua("local t = graphics.newTexture(4, 4, {filter = 'nearest', minFilter = 'linear'}) return t.filter .. ' ' .. t.minFilter .. ' ' .. t.mipLevels .. ' ' .. t.anisotropy"), "nearest linear 3 1");
    EXPECT_EQ(fixture.lua("local t = graphics.newTexture(4, 4, {filter = 'linear', mipFilter = 'nearest'}) return t.minFilter .. ' ' .. t.mipFilter .. ' ' .. t.anisotropy"), "linear nearest 1");
    EXPECT_NE(fixture.lua("return graphics.newTexture(4, 4, {minLod = 3, maxLod = 2})").find("The levels of detail of a texture run from \"minLod\" up to \"maxLod\", from 0 on."), std::string::npos);
    EXPECT_NE(fixture.lua("return graphics.newTexture(4, 4, {lodBias = 20})").find("The bias of the level of detail of a texture lies within 16"), std::string::npos);
    EXPECT_NE(fixture.lua("return graphics.newTexture(4, 4, {borderColor = 'gray'})").find("gray"), std::string::npos);
    EXPECT_EQ(fixture.lua("local c = graphics.capabilities() return c.maxAnisotropy .. ' ' .. c.maxLodBias .. ' ' .. tostring(c.borderColors)"), "16 16.0 true");
}

// A texture says what its values mean: colors of sRGB for images, values as they are in the other formats, and an image of Display P3 becomes half floats of sRGB, from its options in Lua and in the asset loader alike.
TEST(GraphicsTest, TellsTheColorSpaceOfEachTexture) {
    const std::vector<std::uint8_t> image = test::TestFiles::pngImage(4, 4, 0xFFFF0000U);
    test::LuaFixture fixture({{"content/images/photo.png", std::string(image.begin(), image.end())}});
    fixture.runLua("graphics = require('haylen.graphics') assets = require('haylen.assets') png = assets.bytes('images/photo.png')");

    EXPECT_EQ(fixture.lua("local t = graphics.newTexture(2, 2) return t.colorSpace .. ' ' .. t.format"), "srgb rgba8");
    EXPECT_EQ(fixture.lua("local t = graphics.newTexture(2, 2, {colorSpace = 'linear'}) return t.colorSpace"), "linear");
    EXPECT_EQ(fixture.lua("local t = graphics.newTexture(png, {colorSpace = 'displayP3', filter = 'linear'}) return t.colorSpace .. ' ' .. t.format .. ' ' .. t.mipLevels"), "srgb rgba16Float 3");
    EXPECT_EQ(fixture.lua("local t = assets.texture('images/photo.png', {colorSpace = 'displayP3'}) return t.colorSpace .. ' ' .. t.format"), "srgb rgba16Float");
    EXPECT_EQ(fixture.lua("local t = assets.texture('images/photo.png', {colorSpace = 'linear'}) return t.colorSpace .. ' ' .. tostring(t == assets.texture('images/photo.png'))"), "linear false");
    EXPECT_EQ(fixture.lua("local t = graphics.newTexture(1, 1, {format = 'rgba16Float', levels = {string.rep('\\0', 8)}}) return t.colorSpace"), "linear");
    EXPECT_NE(fixture.lua("return graphics.newTexture(2, 2, {colorSpace = 'adobeRgb'})").find("adobeRgb"), std::string::npos);
    EXPECT_NE(fixture.lua("return assets.texture('images/photo.png', {colorSpace = 'adobeRgb'})").find("The texture option \"colorSpace\" must be \"srgb\", \"displayP3\" or \"linear\", not \"adobeRgb\"."), std::string::npos);
    EXPECT_NE(fixture.lua("return graphics.newTexture(2, 2, {dynamic = true, colorSpace = 'displayP3'})").find("Only a texture made from an image takes the color space \"displayP3\""), std::string::npos);
}

// A texture made in a format takes the bytes of each of its levels as they are, such as the blocks of a compressed format, and refuses levels that do not fit.
TEST(GraphicsTest, CreatesTexturesFromTheLevelsOfAFormat) {
    test::LuaFixture fixture;
    fixture.runLua("graphics = require('haylen.graphics') block = string.rep('\\0', 16)");

    EXPECT_EQ(fixture.lua("local t = graphics.newTexture(4, 4, {format = 'bc7', levels = {block}, filter = 'linear'}) return t.format .. ' ' .. t.width .. ' ' .. tostring(t.mipmaps)"), "bc7 4 false");
    EXPECT_EQ(fixture.lua("local t = graphics.newTexture(8, 8, {format = 'bc7', levels = {string.rep(block, 4), block}}) return tostring(t.mipmaps)"), "true");
    EXPECT_EQ(fixture.lua("local t = graphics.newTexture(10, 8, {format = 'astc5x4', levels = {string.rep(block, 4)}}) return t.format"), "astc5x4");
    EXPECT_EQ(fixture.lua("local t = graphics.newTexture(2, 1, {format = 'rgba8', levels = {string.rep('\\255', 8)}}) return t.format"), "rgba8");
    EXPECT_EQ(fixture.lua("return graphics.whiteTexture().format"), "rgba8");
    EXPECT_NE(fixture.lua("return graphics.newTexture(6, 4, {format = 'bc1', levels = {block}})").find("A texture of the format \"bc1\" has sides of whole blocks of 4 by 4 pixels, which 6 by 4 pixels are not."), std::string::npos);
    EXPECT_NE(fixture.lua("return graphics.newTexture(4, 4, {format = 'bc1', levels = {block}})").find("The mip level 0 of a texture of 4 by 4 pixels of the format \"bc1\" holds 16 bytes, and it needs 8."), std::string::npos);
    EXPECT_NE(fixture.lua("return graphics.newTexture(4, 4, {format = 'bc7', levels = {block}, mipmaps = true})").find("The graphics API \"none\" of this device generates no mipmaps of the format \"bc7\", so a texture of it brings each of its levels."), std::string::npos);
    EXPECT_NE(fixture.lua("return graphics.newTexture(4, 4, {format = 'depth16', levels = {block}})").find("The format \"depth16\" belongs to depth attachments, so no texture is made in it."), std::string::npos);
    EXPECT_NE(fixture.lua("return graphics.newTexture(4, 4, {format = 'bc7'})").find("A texture made in a format takes the bytes of each of its levels in the list \"levels\", the largest level first."), std::string::npos);
    EXPECT_NE(fixture.lua("return graphics.newTexture(4, 4, {format = 'bc7', levels = {}})").find("A texture of 4 by 4 pixels brings from 1 to 3 levels, not 0."), std::string::npos);
    EXPECT_NE(fixture.lua("return graphics.newTexture(4, 4, {format = 'bc7', levels = {block}, fill = '#FF0000'})").find("Unknown option \"fill\"."), std::string::npos);
    EXPECT_NE(fixture.lua("return graphics.newTexture(4, 4, {format = 'bc9', levels = {block}})").find("bc9"), std::string::npos);
    EXPECT_EQ(fixture.lua("return graphics.newTexture(1, 1, {format = 'rgba32Float', levels = {block}}).format"), "rgba32Float");
    EXPECT_NE(fixture.lua("return graphics.newTexture(1, 1, {format = 'rgba32Float', levels = {block}, filter = 'linear'})").find("The graphics API \"none\" of this device samples the format \"rgba32Float\" only without filtering. Give the texture the filter \"nearest\""), std::string::npos);
}

// The memory of the textures that the app let go of stays with the device for later until a trim gives it back, which the statistics report.
TEST(GraphicsTest, TrimsTheMemoryThatTheDeviceHoldsForLater) {
    test::LuaFixture fixture;
    fixture.runLua("graphics = require('haylen.graphics') debugging = require('haylen.debug') textures = {} for index = 1, 4 do textures[index] = graphics.newTexture(32, 32) end");
    fixture.frames(1);
    fixture.runLua("textures = nil collectgarbage() collectgarbage()");
    fixture.frames(1);

    EXPECT_EQ(fixture.lua("return tostring(debugging.stats().memory.gpuSpare > 0)"), "true");
    const int trims = fixture.device().getGpu().getTrimCount();
    EXPECT_EQ(fixture.lua("graphics.trim() return debugging.stats().memory.gpuSpare"), "0");
    EXPECT_EQ(fixture.device().getGpu().getTrimCount(), trims + 1);
}

// The bytes of an image file, such as a PNG that a plugin returns, become a texture.
TEST(GraphicsTest, CreatesTexturesFromTheBytesOfImageFiles) {
    const std::vector<std::uint8_t> image = test::TestFiles::pngImage(5, 3, 0xFF336699U);
    test::LuaFixture fixture;
    lua_pushlstring(fixture.lua(), reinterpret_cast<const char*>(image.data()), image.size());
    lua_setglobal(fixture.lua(), "png");
    fixture.runLua("graphics = require('haylen.graphics')");

    EXPECT_EQ(fixture.lua("local t = graphics.newTexture(png) return t.width .. 'x' .. t.height .. ' ' .. t.filter"), "5x3 linear");
    EXPECT_EQ(fixture.lua("local t = graphics.newTexture(png, {dynamic = true, filter = 'linear', wrap = 'repeat'}) t:update(string.rep('\\0', 60)) return t.filter .. ' ' .. t.wrapU"), "linear repeat");
    EXPECT_NE(fixture.lua("graphics.newTexture('not an image')").find("The image is damaged, or it is not a file of an image format that the engine or a plugin decodes"), std::string::npos);
    EXPECT_NE(fixture.lua("graphics.newTexture(png, {fill = '#FF0000'})").find("fill"), std::string::npos);
}

// WebP images of the package load as textures and images like any other image, by their extension.
TEST(GraphicsTest, LoadsWebpImagesLikeAnyImage) {
    const std::string webp = test::TestFiles::toText(test::TestFiles::read(test::TestPaths::getData() / "images" / "checker-lossless.webp"));
    test::LuaFixture fixture({{"content/images/hero.webp", webp}});
    fixture.runLua("assets = require('haylen.assets') graphics = require('haylen.graphics')");
    EXPECT_EQ(fixture.lua("local texture = assets.texture('images/hero.webp') return texture.width .. 'x' .. texture.height"), "16x16");
    EXPECT_EQ(fixture.lua("return assets.load('images/hero.webp', 'image'):pixel(0, 0):toHex()"), "#FFDC3C28");
    EXPECT_EQ(fixture.lua("return graphics.decodeImage(assets.bytes('images/hero.webp')):pixel(15, 15):toHex()"), "#A0F0C83C");
}

// A dynamic texture takes new pixels from Lua, and the frame sends only the last pixels it received.
TEST(GraphicsTest, UpdatesDynamicTextures) {
    test::LuaFixture fixture;
    fixture.runLua("graphics = require('haylen.graphics') minimap = graphics.newTexture(2, 1, {dynamic = true, fill = '#FF0000'})");
    fixture.frames(1);

    fixture.runLua("minimap:update(string.rep(string.char(0, 0, 0, 255), 2)) minimap:update(string.rep(string.char(255, 255, 255, 255), 2))");
    fixture.frames(1);
    EXPECT_EQ(fixture.device().getGpu().getLastFrame().imageWrites, 1);
    EXPECT_EQ(fixture.device().getGpu().getLastFrame().imageWriteBytes, 8U);
    EXPECT_EQ(fixture.lua("return require('haylen.debug').stats().rendering.uploadedBytes"), "8");
    EXPECT_EQ(fixture.lua("local t = graphics.newTexture(1, 1, {dynamic = true, pixels = string.char(1, 2, 3, 4)}) return t.width"), "1");
    EXPECT_NE(fixture.lua("minimap:update('short')").find("The pixels do not match the size of the dynamic texture."), std::string::npos);
    EXPECT_NE(fixture.lua("graphics.newTexture(1, 1):update(string.char(1, 2, 3, 4))").find("Only a dynamic texture changes its pixels in place."), std::string::npos);

    // A region says which pixels changed, and the frame sends only those.
    fixture.frames(1);
    fixture.runLua("minimap:update(string.rep(string.char(0, 0, 255, 255), 2), {region = {1, 0, 1, 1}})");
    fixture.frames(1);
    EXPECT_EQ(fixture.device().getGpu().getLastFrame().imageWriteBytes, 4U);
    EXPECT_EQ(fixture.lua("minimap:update(string.rep('\\0', 8), {region = {x = 0, y = 0, width = 2, height = 1}}) return 'ok'"), "ok");
    EXPECT_NE(fixture.lua("minimap:update(string.rep('\\0', 8), {region = {1, 0, 2, 1}})").find("The region of a texture update must lie inside the dynamic texture and hold at least one pixel."), std::string::npos);
    EXPECT_NE(fixture.lua("minimap:update(string.rep('\\0', 8), {region = {0.5, 0, 1, 1}})").find("The region of \"texture:update\" must hold whole pixels."), std::string::npos);
    EXPECT_NE(fixture.lua("minimap:update(string.rep('\\0', 8), {area = {0, 0, 1, 1}})").find("Unknown option \"area\"."), std::string::npos);
}

// A texture that names no filter takes the one of the app, wherever it comes from, and one that names its own keeps it.
TEST(GraphicsTest, TakesTheFilterOfTheAppForTexturesThatNameNone) {
    const std::vector<std::uint8_t> bytes = test::TestFiles::pngImage(4, 4, 0xFFFFFFFFU);
    const std::string image(bytes.begin(), bytes.end());
    test::LuaFixture fixture({{"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "graphics": {"textureFilter": "nearest"}})"}, {"content/images/tile.png", image}});
    // clang-format off
    fixture.runLua(R"(
        graphics = require('haylen.graphics')
        assets = require('haylen.assets')
        local tree = require('haylen.nodes2d').tree(require('haylen.nodes').newWorld())
        sprite = tree:add({name = 'tile'}):addComponent('sprite2d', {texture = 'images/tile.png'})
        filters = {assets.texture('images/tile.png').filter, graphics.newTexture(4, 4).filter, graphics.newRenderTarget(4, 4).texture.filter, require('haylen.ui').themeImageFilter()}
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return table.concat(filters, ' ') .. ' ' .. tostring(sprite:get('filter'))"), "nearest nearest nearest nearest nil");
    EXPECT_EQ(fixture.lua("return tostring(assets.texture('images/tile.png') == assets.texture('images/tile.png', {filter = 'nearest'})) .. ' ' .. tostring(assets.texture('images/tile.png').mipmaps)"), "true false");
    EXPECT_EQ(fixture.lua("return assets.texture('images/tile.png', {filter = 'linear'}).filter .. ' ' .. graphics.newTexture(4, 4, {filter = 'pixelArt'}).filter"), "linear pixelArt");
}

// A texture takes a kind with its layers or slices, arrays, cubes, cube arrays and volumes keep the mipmaps that the GPU generates from their pixels, and the shape checks against the device before any pixel exists.
TEST(GraphicsTest, CreatesTexturesOfEveryKind) {
    test::LuaFixture fixture;
    fixture.runLua("graphics = require('haylen.graphics')");

    EXPECT_EQ(fixture.lua("local t = graphics.newTexture(4, 4, {filter = 'nearest'}) return t.kind .. ' ' .. t.layers .. ' ' .. t.depth .. ' ' .. t.mipLevels"), "flat 1 1 1");
    EXPECT_EQ(fixture.lua("local t = graphics.newTexture(4, 4, {kind = 'array', layers = 3, filter = 'nearest'}) return t.kind .. ' ' .. t.layers .. ' ' .. t.depth .. ' ' .. t.mipLevels"), "array 3 1 1");
    EXPECT_EQ(fixture.lua("keptCube = graphics.newTexture(8, 8, {kind = 'cube', filter = 'linear'}) local t = keptCube return t.kind .. ' ' .. t.layers .. ' ' .. t.mipLevels .. ' ' .. tostring(t.mipmaps)"), "cube 6 4 true");
    EXPECT_EQ(fixture.lua("local t = graphics.newTexture(4, 4, {kind = 'cubeArray', layers = 12, filter = 'nearest'}) return t.kind .. ' ' .. t.layers"), "cubeArray 12");
    EXPECT_EQ(fixture.lua("keptVolume = graphics.newTexture(4, 4, {kind = 'volume', depth = 8, filter = 'linear'}) local t = keptVolume return t.kind .. ' ' .. t.layers .. ' ' .. t.depth .. ' ' .. t.mipLevels"), "volume 1 8 4");
    EXPECT_EQ(fixture.lua("local t = graphics.newTexture(2, 2, {kind = 'array', layers = 2, filter = 'nearest', pixels = string.rep(string.char(9, 8, 7, 255), 8)}) return t.layers"), "2");
    fixture.frames(1);
    EXPECT_EQ(fixture.device().getGpu().getLastFrame().mipmapGenerations, 2);

    EXPECT_NE(fixture.lua("return graphics.newTexture(4, 4, {kind = 'cube', layers = 5})").find("A texture of the kind \"cube\" has 6 layers, one for each face, not 5."), std::string::npos);
    EXPECT_NE(fixture.lua("return graphics.newTexture(4, 2, {kind = 'cube'})").find("A texture of the kind \"cube\" has square faces, which 4 by 2 pixels are not."), std::string::npos);
    EXPECT_NE(fixture.lua("return graphics.newTexture(4, 4, {kind = 'cubeArray', layers = 8})").find("A texture of the kind \"cubeArray\" has 6 layers for each of its cubes, up to 2048 on this device, not 8."), std::string::npos);
    EXPECT_NE(fixture.lua("return graphics.newTexture(4, 4, {kind = 'array', layers = 4096})").find("A texture of the kind \"array\" has from 1 to 2048 layers on this device, not 4096."), std::string::npos);
    EXPECT_NE(fixture.lua("return graphics.newTexture(4, 4, {kind = 'volume', depth = 4096})").find("A texture of the kind \"volume\" has from 1 to 2048 slices on this device, not 4096."), std::string::npos);
    EXPECT_NE(fixture.lua("return graphics.newTexture(2048, 2048, {kind = 'volume', depth = 2048})").find("A texture of 2048 by 2048 pixels with 2048 layers or slices needs 34359738368 bytes to fill with a color, more than the 1073741824 bytes"), std::string::npos);
    EXPECT_NE(fixture.lua("return graphics.newTexture(4, 4, {layers = 2})").find("A texture of the kind \"flat\" has 1 layer, not 2."), std::string::npos);
    EXPECT_NE(fixture.lua("return graphics.newTexture(4, 4, {kind = 'array', depth = 2})").find("Only a texture of the kind \"volume\" has a depth, and one of the kind \"array\" has none."), std::string::npos);
    EXPECT_NE(fixture.lua("return graphics.newTexture(2, 2, {kind = 'array', layers = 2, filter = 'nearest', pixels = string.rep('\\0', 16)})").find("The mip level 0 of a texture of 2 by 2 pixels of the format \"rgba8\" holds 16 bytes, and it needs 32."), std::string::npos);
    EXPECT_NE(fixture.lua("return graphics.newTexture(4, 4, {kind = 'volume', depth = 2, format = 'bc7', levels = {string.rep('\\0', 32)}})").find("A texture of the kind \"volume\" holds no blocks of the format \"bc7\", since compressed formats hold flat blocks."), std::string::npos);
    EXPECT_NE(fixture.lua("return graphics.newTexture(4, 4, {kind = 'sphere'})").find("sphere"), std::string::npos);
    EXPECT_EQ(fixture.lua("local c = graphics.capabilities() return tostring(c.cubeArrays) .. ' ' .. tostring(c.imageViews) .. ' ' .. tostring(c.depthLayers) .. ' ' .. tostring(c.colorlessFragmentDepth) .. ' ' .. tostring(c.depthReadsBesideComparisons) .. ' ' .. tostring(c.largeComputePrograms) .. ' ' .. tostring(graphics.formatSupport('rgba8').mipmaps) .. ' ' .. tostring(graphics.formatSupport('bc7').mipmaps)"), "true true true true true true true false");
}

// A view shows a range of the mip levels and layers of a texture as a texture of its own kind, from the whole texture by default, and refuses a range or a kind that the texture does not have.
TEST(GraphicsTest, MakesViewsOfTheMipLevelsAndLayersOfTextures) {
    test::LuaFixture fixture;
    fixture.runLua("graphics = require('haylen.graphics') cube = graphics.newTexture(8, 8, {kind = 'cube', filter = 'linear'})");

    EXPECT_EQ(fixture.lua("local v = cube:view() return v.kind .. ' ' .. v.layers .. ' ' .. v.mipLevels .. ' ' .. v.width"), "cube 6 4 8");
    EXPECT_EQ(fixture.lua("local v = cube:view({kind = 'array', layer = 2, layers = 3, mipLevel = 1}) return v.kind .. ' ' .. v.layers .. ' ' .. v.mipLevels .. ' ' .. v.width"), "array 3 3 4");
    EXPECT_EQ(fixture.lua("local v = graphics.newTexture(8, 8, {kind = 'volume', depth = 8, filter = 'linear'}):view({mipLevel = 2}) return v.kind .. ' ' .. v.depth .. ' ' .. v.width"), "volume 2 2");
    EXPECT_NE(fixture.lua("return cube:view({kind = 'flat'})").find("A texture of the kind \"cube\" has no view of the kind \"flat\"."), std::string::npos);
    EXPECT_NE(fixture.lua("return cube:view({mipLevel = 2, mipLevels = 3})").find("The mip levels of a view lie within the 4 mip levels of its texture, which 3 levels from the level 2 do not."), std::string::npos);
    EXPECT_NE(fixture.lua("return cube:view({kind = 'array', layer = 4, layers = 3})").find("The layers of a view lie within the 6 layers of its texture, which 3 layers from the layer 4 do not."), std::string::npos);
    EXPECT_NE(fixture.lua("return cube:view():view()").find("A view shows a range of a texture, not of another view."), std::string::npos);
    EXPECT_NE(fixture.lua("return cube:view({slices = 2})").find("Unknown option \"slices\"."), std::string::npos);
}

// A render target keeps mipmaps once its options ask for them, which a target of several colors refuses.
TEST(GraphicsTest, MakesRenderTargetsWithMipmaps) {
    test::LuaFixture fixture;
    fixture.runLua("graphics = require('haylen.graphics')");
    EXPECT_EQ(fixture.lua("local t = graphics.newRenderTarget(64, 16, {filter = 'linear', mipmaps = true}).texture return tostring(t.mipmaps) .. ' ' .. t.mipLevels"), "true 7");
    EXPECT_EQ(fixture.lua("local t = graphics.newRenderTarget(64, 16).texture return tostring(t.mipmaps) .. ' ' .. t.mipLevels"), "false 1");
    EXPECT_NE(fixture.lua("graphics.newRenderTarget(64, 16, {mipmaps = true, colorFormats = {'rgba8', 'rgba8'}})").find("error: "), std::string::npos);
}

// A dynamic texture of layers takes new pixels for one layer at a time, and one that keeps mipmaps has the GPU generate them after each upload.
TEST(GraphicsTest, UpdatesTheLayersOfDynamicTextures) {
    test::LuaFixture fixture;
    fixture.runLua("graphics = require('haylen.graphics')");
    fixture.frames(1);
    fixture.runLua("faces = graphics.newTexture(2, 2, {kind = 'cube', dynamic = true, mipmaps = true})");
    fixture.frames(1);
    EXPECT_EQ(fixture.device().getGpu().getLastFrame().imageWrites, 6);
    EXPECT_EQ(fixture.device().getGpu().getLastFrame().mipmapGenerations, 1);

    fixture.runLua("faces:update(string.rep(string.char(255, 0, 0, 255), 4), {layer = 4})");
    fixture.frames(1);
    EXPECT_EQ(fixture.device().getGpu().getLastFrame().imageWrites, 1);
    EXPECT_EQ(fixture.device().getGpu().getLastFrame().imageWriteBytes, 16U);
    EXPECT_EQ(fixture.device().getGpu().getLastFrame().mipmapGenerations, 1);
    EXPECT_EQ(fixture.lua("return faces.mipLevels"), "2");
    EXPECT_NE(fixture.lua("faces:update(string.rep('\\0', 16), {layer = 6})").find("The dynamic texture has 6 layers from 0, so it has no layer 6."), std::string::npos);
}

// The pixels of an area cross the boundary of Lua in one call each way, as a string or a data view of RGBA bytes, and an image comes from such bytes.
TEST(GraphicsTest, ReadsAndWritesThePixelsOfImagesInBulk) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        graphics = require('haylen.graphics')
        dataview = require('dataview')
        image = graphics.newImageFromPixels(2, 2, string.char(255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 255, 255, 255, 255))
        canvas = graphics.newImage(4, 4, '#000000')
        canvas:writePixels(image:readPixels(), {1, 1, 2, 2})
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return image:pixel(1, 0):toHex() .. ' ' .. canvas:pixel(2, 2):toHex() .. ' ' .. canvas:pixel(0, 0):toHex()"), "#FF00FF00 #FFFFFFFF #FF000000");
    EXPECT_EQ(fixture.lua("local row = canvas:readPixels({0, 1, 4, 1}) return #row .. ' ' .. row:byte(5) .. ' ' .. #canvas:readPixels()"), "16 255 64");
    EXPECT_EQ(fixture.lua("local view = dataview.new(4) view[0] = 9 view[3] = 255 canvas:writePixels(view, {3, 3, 1, 1}) return canvas:readPixels({3, 3, 1, 1}):byte(1)"), "9");
    EXPECT_NE(fixture.lua("canvas:readPixels({3, 3, 2, 2})").find("is not inside the image of 4 by 4 pixels."), std::string::npos);
    EXPECT_NE(fixture.lua("canvas:writePixels('abc', {0, 0, 1, 1})").find("The pixels of 1 by 1 are 4 bytes, four for each pixel, but 3 were given."), std::string::npos);
    EXPECT_NE(fixture.lua("graphics.newImageFromPixels(2, 1, 'abcd')").find("The pixels of 2 by 1 are 8 bytes, four for each pixel, but 4 were given."), std::string::npos);
}

// Images keep pixels on the CPU, decode and blit on the task pool, pack into atlases and become textures, and work on the pool never sees what Lua changes later.
TEST(GraphicsTest, EditsImagesAndPacksThemIntoAtlases) {
    const std::vector<std::uint8_t> png = test::TestFiles::pngImage(6, 4, 0xFF336699U);
    test::LuaFixture fixture({{"content/images/tile.png", std::string(png.begin(), png.end())}});
    lua_pushlstring(fixture.lua(), reinterpret_cast<const char*>(png.data()), png.size());
    lua_setglobal(fixture.lua(), "png");
    // clang-format off
    fixture.runLua(R"(
        graphics = require('haylen.graphics')
        animation2d = require('haylen.animation2d')
        assets = require('haylen.assets')
        async = require('async')
        canvas = graphics.newImage(16, 8)
        canvas:fill('#FF0000', {0, 0, 4, 4})
        tile = assets.load('images/tile.png', 'image')
        canvas:blit(tile, 8, 2, {source = {0, 0, 4, 4}})
        canvas:setPixel(15, 7, '#8000FF00')
        canvas:blit(canvas, 12, 0, {source = {0, 0, 2, 2}, blend = true})
        async.spawn(function()
            local decoded = graphics.decodeImageAsync(png):await()
            local stamped = canvas:blitAsync(decoded, 0, 4):await()
            canvas:setPixel(0, 4, '#FFFFFF')
            local builder = animation2d.newAtlasBuilder()
            builder:add('canvas', stamped)
            builder:add('corner', stamped, {0, 0, 4, 4})
            local atlas = builder:buildAsync({padding = 2, extrude = 1, filter = 'linear', mipmaps = true}):await()
            done = decoded.width .. ' ' .. stamped:pixel(0, 4):toHex() .. ' ' .. canvas:pixel(0, 4):toHex() .. ' ' .. builder.size .. ' ' .. atlas:frame('corner').source.width .. ' ' .. tostring(atlas.texture.mipmaps)
        end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return done") != "nil" || fixture.engine().getError() != nullptr; }));
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    EXPECT_EQ(fixture.lua("return done"), "6 #FF336699 #FFFFFFFF 2 4.0 true");
    EXPECT_EQ(fixture.lua("return canvas.width .. 'x' .. canvas.height .. ' ' .. canvas:pixel(1, 1):toHex() .. ' ' .. canvas:pixel(9, 3):toHex() .. ' ' .. canvas:pixel(13, 1):toHex()"), "16x8 #FFFF0000 #FF336699 #FFFF0000");
    EXPECT_EQ(fixture.lua("local area = canvas:visibleArea() return area.width .. ' ' .. tostring(graphics.newImage(2, 2):visibleArea())"), "16.0 nil");
    EXPECT_EQ(fixture.lua("local part = canvas:crop({8, 2, 4, 4}) part:setPixel(0, 0, '#000000') return part.width .. ' ' .. canvas:pixel(8, 2):toHex() .. ' ' .. graphics.decodeImage(png).height"), "4 #FF336699 4");
    EXPECT_NE(fixture.lua("canvas:setPixel(4294967296, 0, '#000000')").find("integer out of range"), std::string::npos);
    EXPECT_EQ(fixture.lua("local copy = tile:clone() copy:fill('#000000') return assets.load('images/tile.png', 'image'):pixel(0, 0):toHex() .. ' ' .. copy:pixel(0, 0):toHex()"), "#FF336699 #FF000000");
    EXPECT_EQ(fixture.lua("tile:fill('#000000') return assets.load('images/tile.png', 'image'):pixel(0, 0):toHex()"), "#FF336699");
    EXPECT_EQ(fixture.lua("local t = graphics.newTexture(canvas, {filter = 'linear', mipmaps = true}) return t.width .. ' ' .. tostring(t.mipmaps) .. ' ' .. tostring(graphics.newTexture(2, 2, {filter = 'nearest'}).mipmaps) .. ' ' .. tostring(graphics.newTexture(2, 2, {filter = 'linear'}).mipmaps) .. ' ' .. tostring(graphics.newTexture(2, 2, {filter = 'linear', mipmaps = false}).mipmaps) .. ' ' .. tostring(assets.texture('images/tile.png', {filter = 'linear'}).mipmaps)"), "16 true false true false true");
    EXPECT_EQ(fixture.lua("local builder = animation2d.newAtlasBuilder() builder:add('a', canvas) builder:add('b', tile) local atlas = builder:build({trim = false}) return atlas:frame('a').source.width .. ' ' .. #atlas:frameNames() .. ' ' .. #atlas:subset('b'):frameNames()"), "16.0 2 1");
    EXPECT_EQ(fixture.lua("canvas:bleed() return canvas:pixel(15, 0).a"), "0.0");

    EXPECT_NE(fixture.lua("graphics.newImage(0, 4)").find("An image needs a width and a height of one pixel or more."), std::string::npos);
    EXPECT_NE(fixture.lua("canvas:crop({10, 4, 8, 8})").find("is not inside the image of 16 by 8 pixels."), std::string::npos);
    EXPECT_NE(fixture.lua("canvas:blit(tile, 0, 0, {mode = 'add'})").find("Unknown option \"mode\"."), std::string::npos);
    EXPECT_NE(fixture.lua("canvas:fill('#000000', {0, 0, 1e12, 4})").find("The corner and the size of an area of an image are numbers of pixels from -1073741824 to 1073741824."), std::string::npos);

    // Areas and places far outside the image clip to nothing instead of wrapping around onto its pixels.
    EXPECT_EQ(fixture.lua("canvas:blit(tile, 2000000000, 0, {source = {-1000000000, 0, 4, 4}}) canvas:fillGradient({colors = {'#000000'}}, {-1073741824, 0, 1073741824, 4}) return canvas:pixel(13, 1):toHex()"), "#FFFF0000");
    EXPECT_NE(fixture.lua("graphics.decodeImage('not an image')").find("The image is damaged, or it is not a file of an image format that the engine or a plugin decodes"), std::string::npos);
    EXPECT_EQ(fixture.lua("return graphics.maxImageSize()"), "16384");
    EXPECT_EQ(fixture.lua("return graphics.decodeImage(png, {maxSize = 6}).width"), "6");
    EXPECT_NE(fixture.lua("graphics.decodeImage(png, {maxSize = 4})").find("pixels is too large to decode. The image may have at most 4 pixels on a side."), std::string::npos);
    EXPECT_NE(fixture.lua("graphics.decodeImageAsync(png, {maxSize = 0})").find("The option \"maxSize\" of a decode is from 1 to 16384 pixels."), std::string::npos);
    EXPECT_NE(fixture.lua("graphics.decodeImage(png, {size = 4})").find("Unknown option \"size\"."), std::string::npos);
    EXPECT_NE(fixture.lua("graphics.newImage(20000, 4)").find("The image of 20000 by 4 pixels is too large. An image has at most 16384 pixels on a side."), std::string::npos);
    EXPECT_NE(fixture.lua("animation2d.newAtlasBuilder():build()").find("An atlas needs at least one image."), std::string::npos);
    EXPECT_NE(fixture.lua("local b = animation2d.newAtlasBuilder() b:add('a', canvas) b:add('a', canvas)").find("The atlas has the frame \"a\" twice."), std::string::npos);
    EXPECT_NE(fixture.lua("local b = animation2d.newAtlasBuilder() b:add('a', canvas) b:build({maxSize = 8})").find("need more room than a texture of 8 pixels."), std::string::npos);
    EXPECT_NE(fixture.lua("local b = animation2d.newAtlasBuilder() b:add('a', canvas) b:build({padding = 1, extrude = 1})").find("An atlas needs a padding from zero to its largest size"), std::string::npos);
    EXPECT_NE(fixture.lua("local b = animation2d.newAtlasBuilder() b:add('a', canvas) b:build({rotate = true})").find("Unknown option \"rotate\"."), std::string::npos);
    EXPECT_NE(fixture.lua("graphics.newTexture(canvas, {dynamic = true})").find("Unknown option \"dynamic\"."), std::string::npos);
}

// Render targets and whole frames come back as images in later frames, and images become PNG files.
TEST(GraphicsTest, ReadsTargetsCapturesTheScreenAndEncodesPngFiles) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        graphics = require('haylen.graphics')
        async = require('async')
        target = graphics.newRenderTarget(6, 3)
        async.spawn(function()
            local read = graphics.readTargetAsync(target):await()
            local screen = graphics.captureScreenAsync():await()
            local image = graphics.newImage(4, 2, '#FF336699')
            local png = image:encodePngAsync():await()
            jpeg = image:encodeJpegAsync({quality = 100}):await()
            done = read.width .. 'x' .. read.height .. ' ' .. tostring(screen.width > 0) .. ' ' .. graphics.decodeImage(png):pixel(3, 1):toHex() .. ' ' .. tostring(png == image:encodePng())
        end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return done") != "nil" || fixture.engine().getError() != nullptr; }));
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    EXPECT_EQ(fixture.lua("return done"), "6x3 true #FF336699 true");
    EXPECT_NE(fixture.lua("graphics.readTargetAsync(5)").find("haylen.RenderTarget expected"), std::string::npos);
    EXPECT_EQ(fixture.lua("return jpeg == graphics.newImage(4, 2, '#FF336699'):encodeJpeg({quality = 100}) and graphics.decodeImage(jpeg).width"), "4");
    EXPECT_NE(fixture.lua("graphics.newImage(1, 1):encodeJpegAsync({quality = 0})").find("The quality of a JPEG file goes from 1 to 100, and 0 is outside it."), std::string::npos);
}

// A read, a decode or a capture that its owner or its cancellation gives up rejects as cancelled, and the image it still makes never reaches the app.
TEST(GraphicsTest, TheOwnerOrTheCancellationGivesUpAnImageThatComesLater) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        graphics, async, haylen = require('haylen.graphics'), require('async'), require('haylen')
        failures = {}
        function watch(name, promise)
            async.spawn(function()
                local _, message, failure = promise:await()
                failures[name] = failure and (failure.code .. ' ' .. message) or 'settled'
            end)
        end
        target = graphics.newRenderTarget(6, 3)
        png = graphics.newImage(2, 2, '#FF336699'):encodePng()
        owner, cancellation = {}, haylen.newCancellation()
        watch('read', graphics.readTargetAsync(target, {owner = owner}))
        watch('decoded', graphics.decodeImageAsync(png, {owner = owner}))
        watch('captured', graphics.captureScreenAsync({cancel = cancellation}))
        owner = nil
        collectgarbage()
        cancellation:cancel()
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return failures.read ~= nil and failures.decoded ~= nil and failures.captured ~= nil") == "true"; }));
    EXPECT_EQ(fixture.lua("return failures.read"), "cancelled The call \"graphics.readTargetAsync\" was cancelled.");
    EXPECT_EQ(fixture.lua("return failures.decoded"), "cancelled The call \"graphics.decodeImageAsync\" was cancelled.");
    EXPECT_EQ(fixture.lua("return failures.captured"), "cancelled The call \"graphics.captureScreenAsync\" was cancelled.");
    fixture.frames(3);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_NE(fixture.lua("graphics.readTargetAsync(target, {timeout = 2})").find("Unknown option \"timeout\"."), std::string::npos);
    EXPECT_NE(fixture.lua("graphics.decodeImageAsync(png, {size = 4})").find("Unknown option \"size\"."), std::string::npos);
}

// The light of a render target comes back in a later frame as a float buffer of four floats a pixel, which the headless device hands over as zeros.
TEST(GraphicsTest, ReadsTheLightOfTargetsAsFloatBuffers) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        graphics = require('haylen.graphics')
        async = require('async')
        target = graphics.newRenderTarget(6, 3, {colorFormats = {'rgba16Float'}})
        async.spawn(function()
            local read = graphics.readTargetLightAsync(target):await()
            done = read.width .. 'x' .. read.height .. ' ' .. #read.light .. ' ' .. read.light[1]
        end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return done") != "nil" || fixture.engine().getError() != nullptr; }));
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    EXPECT_EQ(fixture.lua("return done"), "6x3 72 0.0");
    EXPECT_NE(fixture.lua("graphics.readTargetLightAsync(5)").find("haylen.RenderTarget expected"), std::string::npos);
}

// The methods `readAsync` and `readLightAsync` of a texture read a layer of a mip level back in a later frame, and refuse a layer that the texture lacks and options they do not know.
TEST(GraphicsTest, ReadsTheLayersOfTextures) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        graphics = require('haylen.graphics')
        cube = graphics.newTexture(8, 8, {kind = 'cube', mipmaps = true})
        require('async').spawn(function()
            local image = cube:readAsync({mipLevel = 1, layer = 5}):await()
            local read = cube:readLightAsync():await()
            done = image.width .. 'x' .. image.height .. ' ' .. read.width .. 'x' .. read.height .. ' ' .. #read.light
        end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return done") != "nil" || fixture.engine().getError() != nullptr; }));
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    EXPECT_EQ(fixture.lua("return done"), "4x4 8x8 256");
    EXPECT_NE(fixture.lua("cube:readAsync({mipLevel = 4})").find("The texture has 4 mip levels, counted from 0, so a read of the level 4 finds none."), std::string::npos);
    EXPECT_NE(fixture.lua("cube:readLightAsync({layer = 6})").find("The mip level 0 of the texture has 6 layers, counted from 0, so a read of the layer 6 finds none."), std::string::npos);
    EXPECT_NE(fixture.lua("cube:readAsync({level = 1})").find("Unknown option \"level\"."), std::string::npos);
}

// The compression of a texture resolves with a texture in the format that the support names, with the sampling of its source and what the options change, and rejects as `unsupported` with the reason where the device takes no such blocks.
TEST(GraphicsTest, CompressesTexturesOnTheGpu) {
    // clang-format off
    const auto makeDevice = []() -> std::unique_ptr<haylen::gpu::Device> {
        haylen::gpu::Device::Capabilities capabilities = haylen::gpu::NullDevice::getDefaultCapabilities();
        capabilities.getFormat(haylen::gpu::Device::PixelFormat::Astc4x4).blockCopies = false;
        return std::make_unique<haylen::gpu::NullDevice>(haylen::gpu::Language::None, capabilities);
    };
    // clang-format on
    test::LuaFixture fixture{{}, nullptr, {.gpuDevice = makeDevice}};
    // clang-format off
    fixture.runLua(R"(
        graphics, haylen = require('haylen.graphics'), require('haylen')
        painting = graphics.newTexture(64, 32, {filter = 'linear', mipmaps = true})
        require('async').spawn(function()
            local support = graphics.compressionSupport(painting, {alpha = false})
            local made = graphics.compressTextureAsync(painting, {alpha = false}):await()
            local plain = graphics.compressTextureAsync(painting, {format = 'bc1', filter = 'nearest', mipmaps = false}):await()
            local same = graphics.compressTextureAsync(painting, {target = made}):await()
            local refused = graphics.compressionSupport(painting, {format = 'astc4x4'})
            local _, message, failure = graphics.compressTextureAsync(painting, {format = 'astc4x4'}):await()
            local cancellation = haylen.newCancellation()
            local given = graphics.compressTextureAsync(painting, {cancel = cancellation})
            cancellation:cancel()
            local _, _, ended = given:await()
            made = {support.state, support.format, made.format, made.filter, made.mipLevels, plain.format, plain.filter, plain.mipLevels, tostring(same == made), refused.state, tostring(refused.reason == message), failure.code, ended.code}
            done = table.concat(made, ' ')
        end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return done") != "nil" || fixture.engine().getError() != nullptr; }));
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    EXPECT_EQ(fixture.lua("return done"), "supported bc7 bc7 linear 7 bc1 nearest 1 true unsupported true unsupported cancelled");
    EXPECT_NE(fixture.lua("graphics.compressTextureAsync(painting, {quality = 1})").find("Unknown option \"quality\"."), std::string::npos);
}

// The file of a texture reaches Lua as its bytes and the user storage under a path, whose extension names the format unless the option does, and a call that its owner gives up writes nothing.
TEST(GraphicsTest, WritesTheFilesOfTextures) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        graphics, storage = require('haylen.graphics'), require('haylen.storage')
        cube = graphics.newTexture(8, 8, {kind = 'cube', mipmaps = true})
        require('async').spawn(function()
            local image = graphics.decodeImage(cube:encodeAsync('png', {mipLevel = 1, layer = 5}):await())
            cube:writeAsync('shots/cube.ktx2', {compression = 1}):await()
            cube:writeAsync('shots/face', {format = 'exr', layer = 2}):await()
            local ktx2, exr = storage.readText('shots/cube.ktx2'), storage.readText('shots/face')
            done = image.width .. 'x' .. image.height .. ' ' .. ktx2:sub(2, 7) .. ' ' .. exr:byte(1)
        end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return done") != "nil" || fixture.engine().getError() != nullptr; }));
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    EXPECT_EQ(fixture.lua("return done"), "4x4 KTX 20 118");
    EXPECT_NE(fixture.lua("cube:writeAsync('shots/cube.gif')").find("The path \"shots/cube.gif\" does not end with \".png\", \".jpg\", \".jpeg\", \".exr\" or \".ktx2\". Name the format of the file with the option \"format\"."), std::string::npos);
    EXPECT_NE(fixture.lua("cube:encodeAsync('ktx2', {layer = 1})").find("A KTX2 file holds every mip level and every layer of its texture, so it takes no mip level and no layer."), std::string::npos);
    EXPECT_NE(fixture.lua("cube:encodeAsync('ktx2', {compression = 20})").find("The compression of a KTX2 file goes from 1 to 19, and 20 is outside it."), std::string::npos);
    EXPECT_NE(fixture.lua("cube:encodeAsync('jpeg', {compression = 3})").find("The option \"compression\" belongs to a \"ktx2\" file, and a \"jpeg\" file does not take it."), std::string::npos);
    EXPECT_NE(fixture.lua("cube:writeAsync('shots/face.png', {quality = 80})").find("The option \"quality\" belongs to a \"jpeg\" file, and a \"png\" file does not take it."), std::string::npos);
    EXPECT_NE(fixture.lua("cube:encodeAsync('png', {format = 'exr'})").find("Unknown option \"format\"."), std::string::npos);

    test::GiveUpCheck check(fixture);
    // clang-format off
    fixture.runLua(R"(
        giveUp('texture:encodeAsync', 'owner', cube:encodeAsync('png', {owner = owner}))
        giveUp('texture:encodeAsync', 'cancel', cube:encodeAsync('ktx2', {cancel = cancellation}))
        giveUp('texture:writeAsync', 'owner', cube:writeAsync('shots/owned.png', {owner = owner}))
        giveUp('texture:writeAsync', 'cancel', cube:writeAsync('shots/cancelled.exr', {cancel = cancellation}))
        owner = nil
        collectgarbage()
        cancellation:cancel()
    )");
    // clang-format on
    EXPECT_EQ(check.settle(), "");
    fixture.frames(5);
    EXPECT_EQ(fixture.lua("return storage.exists('shots/owned.png') or storage.exists('shots/cancelled.exr')"), "false");
}

// Buffers take their usages and update by name, refuse what no device allows with a sentence, take writes and copies, and read their bytes back in a later frame, which the headless device hands over as zeros.
TEST(GraphicsTest, CreatesWritesCopiesAndReadsBuffers) {
    test::LuaFixture fixture;
    fixture.runLua("graphics = require('haylen.graphics') buffer = graphics.newBuffer(16, {usage = {'vertex', 'copySource'}, update = 'dynamic', label = 'points'})");
    EXPECT_EQ(fixture.lua("return buffer.size .. ' ' .. table.concat(buffer.usage, ',') .. ' ' .. buffer.update .. ' ' .. buffer.label"), "16 vertex,copySource dynamic points");
    EXPECT_EQ(fixture.lua("local b = graphics.newBuffer('abcdefgh', {usage = {'uniform'}}) return b.size .. ' ' .. b.update"), "8 immutable");
    EXPECT_EQ(fixture.lua("local c = graphics.capabilities() return c.maxVertexStorageBuffers .. ' ' .. c.maxFragmentStorageBuffers .. ' ' .. c.maxBufferSize .. ' ' .. c.maxStorageBufferSize .. ' ' .. tostring(c.indirectBuffers) .. ' ' .. tostring(c.multiDrawIndirect) .. ' ' .. tostring(c.indirectDrawCount) .. ' ' .. tostring(c.indirectFirstInstance) .. ' ' .. tostring(c.nativeBundles) .. ' ' .. c.maxUniformBlockSize .. ' ' .. c.uniformBufferAlignment"), "8 8 1073741824 134217728 true true true true false 65536 256");
    EXPECT_EQ(fixture.lua("return graphics.newBuffer(16, {usage = {'storage'}, update = 'dynamic'}).size"), "16");
    EXPECT_NE(fixture.lua("graphics.newBuffer(6, {usage = {'storage'}, update = 'dynamic'})").find("A storage buffer holds whole words of 4 bytes"), std::string::npos);
    EXPECT_NE(fixture.lua("graphics.newBuffer(1 << 31, {usage = {'vertex'}, update = 'dynamic'})").find("A buffer of 2147483648 bytes is larger than the graphics API \"none\" of this device makes, at most 1073741824 bytes."), std::string::npos);
    EXPECT_NE(fixture.lua("graphics.newBuffer(16, {usage = {'storage'}, update = 'stream'})").find("A storage buffer keeps its contents across frames"), std::string::npos);

    EXPECT_NE(fixture.lua("graphics.newBuffer(16, {usage = {'vertex'}})").find("An immutable buffer keeps the data it is made with"), std::string::npos);
    EXPECT_NE(fixture.lua("graphics.newBuffer(16, {usage = {}, update = 'dynamic'})").find("A buffer needs at least one usage"), std::string::npos);
    EXPECT_NE(fixture.lua("graphics.newBuffer(16, {usage = {'uniform', 'vertex'}, update = 'dynamic'})").find("A uniform buffer serves no other draw."), std::string::npos);
    EXPECT_NE(fixture.lua("graphics.newBuffer(16, {usage = {'texture'}, update = 'dynamic'})").find("The buffer usage \"texture\" does not exist."), std::string::npos);
    EXPECT_NE(fixture.lua("graphics.newBuffer(16, {usage = {'copySource'}, update = 'stream'})").find("A stream buffer holds new contents every frame"), std::string::npos);
    EXPECT_NE(fixture.lua("graphics.newBuffer(0, {usage = {'vertex'}, update = 'dynamic'})").find("must be a positive number of bytes."), std::string::npos);
    EXPECT_NE(fixture.lua("graphics.newBuffer(16, {usage = {'vertex'}, update = 'dynamic', size = 4})").find("Unknown option \"size\"."), std::string::npos);
    EXPECT_NE(fixture.lua("buffer:write(2, 'abcd')").find("the offset must be a multiple of 4 bytes"), std::string::npos);
    EXPECT_NE(fixture.lua("buffer:write(12, 'abcdefgh')").find("the range must lie inside the buffer."), std::string::npos);
    EXPECT_NE(fixture.lua("buffer:copy(buffer)").find("A copy reads a buffer with the \"copySource\" usage"), std::string::npos);

    // clang-format off
    fixture.runLua(R"(
        async = require('async')
        source = graphics.newBuffer('ABCDEFGH', {usage = {'copySource'}})
        target = graphics.newBuffer(12, {usage = {'copySource', 'copyDestination'}, update = 'dynamic'})
        buffer:write(4, 'wxyz')
        target:copy(source, {sourceOffset = 4, offset = 8, size = 4})
        async.spawn(function()
            local written = buffer:readAsync():await()
            local copied = target:readAsync({offset = 8, size = 4}):await()
            done = #written .. ' ' .. #copied
        end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return done") != "nil" || fixture.engine().getError() != nullptr; }));
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    EXPECT_EQ(fixture.lua("return done"), "16 4");
    EXPECT_NE(fixture.lua("buffer:readAsync({size = 6})").find("the offset must be a multiple of 4 bytes"), std::string::npos);
}

// A read of a buffer that its owner or its cancellation gives up rejects as cancelled, and the bytes the GPU still hands over never reach the app.
TEST(GraphicsTest, TheOwnerOrTheCancellationGivesUpTheReadOfABuffer) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        graphics, async, haylen = require('haylen.graphics'), require('async'), require('haylen')
        failures = {}
        function watch(name, promise)
            async.spawn(function()
                local _, message, failure = promise:await()
                failures[name] = failure and (failure.code .. ' ' .. message) or 'settled'
            end)
        end
        buffer = graphics.newBuffer(16, {usage = {'copySource'}, update = 'dynamic'})
        owner, cancellation = {}, haylen.newCancellation()
        watch('owned', buffer:readAsync({owner = owner}))
        watch('cancelled', buffer:readAsync({size = 8, cancel = cancellation}))
        owner = nil
        collectgarbage()
        cancellation:cancel()
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return failures.owned ~= nil and failures.cancelled ~= nil") == "true"; }));
    const std::string cancelled = "cancelled The call \"buffer:readAsync\" was cancelled.";
    EXPECT_EQ(fixture.lua("return failures.owned"), cancelled);
    EXPECT_EQ(fixture.lua("return failures.cancelled"), cancelled);
    fixture.frames(3);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_NE(fixture.lua("buffer:readAsync({length = 4})").find("Unknown option \"length\"."), std::string::npos);
}

} // namespace haylen::lua::graphics
