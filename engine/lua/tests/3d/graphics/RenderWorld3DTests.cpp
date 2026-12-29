#include <gtest/gtest.h>

#include <string>

#include "support/AllocationTracker.hpp"
#include "support/GltfFiles.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::graphics3d {

// Fills render worlds from Lua on the headless engine with materials, mesh instances and lights, which keep their world alive and refuse another world, and bends and morphs the instances of skinned meshes with the character of the glTF test files.
class RenderWorld3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        // clang-format off
        fixture.runLua(R"(
            m = require('haylen.math')
            collections = require('haylen.collections')
            graphics3d = require('haylen.graphics3d')
            mesh = graphics3d.newMesh({positions = {m.vec3(-1, -1, 0), m.vec3(1, -1, 0), m.vec3(0, 1, 0)}, indices = {1, 2, 3}})
            material = graphics3d.newMaterial({baseColor = {r = 1, g = 0.5, b = 0.25, a = 1}})
            nodes = require('haylen.nodes')
            nodesWorld = nodes.newWorld()
            world = graphics3d.renderWorld(nodesWorld)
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

    test::LuaFixture fixture{test::GltfFiles::getPackageFiles()};
};

TEST_F(RenderWorld3DTest, MaterialsTakeTheirOptionsAsProperties) {
    EXPECT_EQ(lua("return material.alphaMode .. ' ' .. f(material.alphaCutoff, material.baseColor.g) .. ' ' .. tostring(material.doubleSided) .. ' ' .. tostring(material.baseColorTexture)"), "opaque 0.50 0.50 false nil");

    fixture.runLua("other = material other.alphaMode = 'mask' other.alphaCutoff = 0.25 other.doubleSided = true");
    EXPECT_EQ(lua("return material.alphaMode .. ' ' .. f(material.alphaCutoff) .. ' ' .. tostring(material.doubleSided) .. ' ' .. tostring(material == other)"), "mask 0.25 true true");
    EXPECT_EQ(lua("return tostring(material == graphics3d.newMaterial())"), "false");
    EXPECT_EQ(lua("other.overlay = true return tostring(material.overlay) .. ' ' .. tostring(graphics3d.newMaterial({overlay = true}).overlay)"), "true true");
    EXPECT_EQ(lua("other.toneMapped = false return tostring(material.toneMapped) .. ' ' .. tostring(graphics3d.newMaterial().toneMapped)"), "false true");
    EXPECT_EQ(lua("other.fog = false return tostring(material.fog) .. ' ' .. tostring(graphics3d.newMaterial().fog)"), "false true");
    EXPECT_NE(lua("graphics3d.newMaterial({transmission = 1, toneMapped = false})").find("A material without tone mapping draws after the light of its view"), std::string::npos);
    EXPECT_EQ(lua("return material.depthWrite .. ' ' .. graphics3d.newMaterial({alphaMode = 'hashed', depthWrite = 'prepass'}).depthWrite"), "auto prepass");
    EXPECT_EQ(lua("other.alphaMode = 'hashed' other.depthWrite = 'never' return material.alphaMode .. ' ' .. material.depthWrite"), "hashed never");
    EXPECT_EQ(lua("other.shadowFaces = 'back' return material.shadowFaces .. ' ' .. graphics3d.newMaterial({shadowFaces = 'both'}).shadowFaces"), "back both");
    EXPECT_EQ(lua("local cut = graphics3d.newMaterial({clipPlanes = {m.plane3d(m.vec3(0, 1, 0), 3)}, clipMode = 'intersection', clipShadows = true}) local before = cut.clipMode .. ' ' .. tostring(cut.clipShadows) .. ' ' .. f(cut.clipPlanes[1].distance) cut.clipPlanes = {} return before .. ' ' .. #cut.clipPlanes .. ' ' .. material.clipMode .. ' ' .. tostring(material.clipShadows)"), "intersection true 3.00 0 union false");
    EXPECT_EQ(lua("local face = graphics3d.newMaterial() local cut = graphics3d.newMaterial({clipCap = face}) local other = cut.clipCap == face cut.clipCap = true local own = cut.clipCap cut.clipCap = false local open = cut.clipCap cut.clipCap = nil return tostring(other) .. ' ' .. tostring(own) .. ' ' .. tostring(open) .. ' ' .. tostring(cut.clipCap) .. ' ' .. tostring(face.clipCap)"), "true true false nil nil");
    EXPECT_EQ(lua("local glass = graphics3d.newMaterial({transmission = 1, ior = 1.33, thickness = 0.1, attenuationColor = {r = 0.5, g = 1, b = 1, a = 1}, attenuationDistance = 2}) glass.thickness = 0.2 return f(glass.transmission, glass.ior) .. ' ' .. f(glass.thickness, glass.attenuationDistance) .. ' ' .. f(glass.attenuationColor.r) .. ' ' .. tostring(graphics3d.newMaterial().attenuationDistance == math.huge)"), "1.00 1.33 0.20 2.00 0.50 true");
    EXPECT_EQ(lua("local glass = graphics3d.newMaterial({transmission = 1, refraction = 'sphere'}) local default = graphics3d.newMaterial().refraction glass.refraction = 'planar' return default .. ' ' .. glass.refraction"), "thin planar");
    EXPECT_EQ(lua("local lattice = graphics3d.newMaterial({transmission = 1, alphaMode = 'mask', alphaCutoff = 0.4}) local alphaMode = lattice.alphaMode lattice.alphaMode = 'hashed' return alphaMode .. ' ' .. lattice.alphaMode .. ' ' .. f(lattice.transmission)"), "mask hashed 1.00");
    EXPECT_NE(lua("graphics3d.newMaterial({refraction = 'cube'})").find("cube"), std::string::npos);
    EXPECT_EQ(lua("local studio = require('haylen.lighting3d').newEnvironment({sky = 'studio'}) local paint = graphics3d.newMaterial({reflectionEnvironment = studio}) local shared = tostring(paint.reflectionEnvironment == studio) paint.reflectionEnvironment = nil return tostring(material.reflectionEnvironment) .. ' ' .. shared .. ' ' .. tostring(paint.reflectionEnvironment)"), "nil true nil");

    EXPECT_EQ(lua("return material.model .. ' ' .. f(material.metallic, material.roughness)"), "lit 0.00 0.50");
    fixture.runLua("material.model = 'unlit' material.metallic = 1 material.roughness = 0.2");
    EXPECT_EQ(lua("return other.model .. ' ' .. f(other.metallic, other.roughness)"), "unlit 1.00 0.20");

    fixture.runLua("graphics = require('haylen.graphics') surface = graphics.newTexture(2, 2, {colorSpace = 'linear'}) material.normalTexture = surface material.occlusionTexture = surface material.normalScale = 0.5 material.occlusionStrength = 0.25 material.emissiveColor = {r = 1, g = 0.5, b = 0, a = 1} material.emissiveStrength = 3");
    EXPECT_EQ(lua("return tostring(other.normalTexture == surface) .. ' ' .. tostring(other.metallicRoughnessTexture) .. ' ' .. f(other.normalScale, other.occlusionStrength, other.emissiveColor.g, other.emissiveStrength)"), "true nil 0.50 0.25 0.50 3.00");
    fixture.runLua("material.normalTexture = nil");
    EXPECT_EQ(lua("return tostring(other.normalTexture) .. ' ' .. tostring(other.occlusionTexture == surface)"), "nil true");
    EXPECT_EQ(lua("local panorama = graphics3d.newMaterial({imageLayout = 'sideBySide'}) local default = material.imageLayout panorama.imageLayout = 'topAndBottom' return default .. ' ' .. panorama.imageLayout"), "mono topAndBottom");
}

// The layers of a material are properties too, as is whether its volume focuses caustics, the maps of the material are tables that name a layer of its map texture from 1, or nil for no map, and the transforms of its textures are tables of their fields.
TEST_F(RenderWorld3DTest, MaterialsTakeTheirLayersAndTheMapsOfTheirLayersAsProperties) {
    EXPECT_EQ(lua("local coat = graphics3d.newMaterial({clearcoat = 1, clearcoatRoughness = 0.1, sheenColor = {r = 1, g = 0, b = 0, a = 1}, iridescenceIor = 1.5, dispersion = 0.3, retroreflection = 0.6}) coat.anisotropy = 0.5 return f(coat.clearcoat, coat.clearcoatRoughness, coat.sheenColor.r, coat.iridescenceIor, coat.dispersion, coat.anisotropy, coat.specular, coat.flakeDensity, coat.retroreflection)"), "1.00 0.10 1.00 1.50 0.30 0.50 1.00 500.00 0.60");
    EXPECT_NE(lua("graphics3d.newMaterial({clearcoat = 2})").find("The clear coat of a material must lie from 0 to 1."), std::string::npos);
    EXPECT_EQ(lua("local glass = graphics3d.newMaterial({transmission = 1, refraction = 'sphere', thickness = 0.1, caustics = true}) local plain = graphics3d.newMaterial() plain.caustics = true return tostring(glass.caustics) .. ' ' .. tostring(plain.caustics) .. ' ' .. tostring(graphics3d.newMaterial().caustics)"), "true true false");

    // clang-format off
    fixture.runLua(R"(
        graphics = require('haylen.graphics')
        layers = graphics3d.newMapTexture({graphics.newImage(4, 4), graphics.newImage(8, 2)})
        coat = graphics3d.newMaterial({mapTexture = layers, clearcoatMap = {layer = 2, texCoord = 1, scale = m.vec2(2, 2), wrapU = 'mirror'}})
    )");
    // clang-format on
    EXPECT_EQ(lua("return layers.kind .. ' ' .. layers.layers .. ' ' .. layers.width .. ' ' .. layers.height"), "array 2 8 4");
    EXPECT_EQ(lua("local map = coat.clearcoatMap return map.layer .. ' ' .. map.texCoord .. ' ' .. f(map.scale.x, map.rotation) .. ' ' .. map.wrapU .. ' ' .. map.wrapV .. ' ' .. tostring(coat.sheenColorMap)"), "2 1 2.00 0.00 mirror repeat nil");
    EXPECT_EQ(lua("coat.clearcoatMap = nil return tostring(coat.clearcoatMap)"), "nil");
    EXPECT_NE(lua("coat.sheenColorMap = {layer = 3}").find("a layer that its map texture of 2 layers lacks"), std::string::npos);
    EXPECT_NE(lua("coat.sheenColorMap = {texCoord = 1}").find("A map of a material names its \"layer\""), std::string::npos);
    EXPECT_EQ(lua("coat.baseColorTransform = {texCoord = 1, offset = m.vec2(0.5, 0), rotation = 1} local transform = coat.baseColorTransform return transform.texCoord .. ' ' .. f(transform.offset.x, transform.rotation, transform.scale.y, coat.normalTransform.scale.x)"), "1 0.50 1.00 1.00 1.00");
    EXPECT_NE(lua("coat.emissiveTransform = {texCoord = 2}").find("A texture or a map of a material reads the texture coordinates 0 or 1."), std::string::npos);
    EXPECT_NE(lua("coat.occlusionTransform = {turn = 1}").find("Unknown option \"turn\"."), std::string::npos);
    EXPECT_NE(lua("graphics3d.newMapTexture({1})").find("Item 1 of the images of a map texture is not an image."), std::string::npos);

    EXPECT_EQ(lua("local skin = graphics3d.newMaterial({subsurface = 1, subsurfaceRadius = 0.004, subsurfaceAnisotropy = 0.5, subsurfaceMap = {layer = 1}, mapTexture = layers}) skin.subsurfaceColor = {r = 1, g = 0.5, b = 0.4, a = 1} return f(skin.subsurface, skin.subsurfaceRadius * 1000, skin.subsurfaceAnisotropy, skin.subsurfaceColor.g, skin.subsurfaceRadiusScale.b) .. ' ' .. skin.subsurfaceMap.layer"), "1.00 4.00 0.50 0.50 0.25 1");
    EXPECT_NE(lua("graphics3d.newMaterial({subsurfaceAnisotropy = -1})").find("The subsurface anisotropy of a material must lie between -1 and 1, without either end."), std::string::npos);
    EXPECT_EQ(lua("local frosted = graphics3d.newMaterial({transmission = 1, transmissionScatter = 0.5, transmissionScatterMap = {layer = 1}, mapTexture = layers}) frosted.transmissionScatterAnisotropy = -0.25 frosted.transmissionScatterColor = {r = 1, g = 0.5, b = 0.4, a = 1} return f(frosted.transmissionScatter, frosted.transmissionScatterAnisotropy, frosted.transmissionScatterColor.g) .. ' ' .. frosted.transmissionScatterMap.layer"), "0.50 -0.25 0.50 1");
    EXPECT_NE(lua("graphics3d.newMaterial({transmissionScatterAnisotropy = 1})").find("The transmission scatter anisotropy of a material must lie between -1 and 1, without either end."), std::string::npos);

    EXPECT_EQ(lua("local grass = graphics3d.newMaterial({alphaMode = 'hashed', fadeStart = 30, fadeEnd = 40}) grass.fadeStart = 50 return grass.fadeStart .. ' ' .. grass.fadeEnd"), "50.0 40.0");
    EXPECT_NE(lua("graphics3d.newMaterial({fadeStart = 1, fadeEnd = 2})").find("A material that fades with the distance takes the alpha mode \"hashed\" or \"blend\""), std::string::npos);

    EXPECT_EQ(lua("local rock = graphics3d.newMaterial({projection = 'world', projectionScale = 0.5, stochasticTiling = true, mapTexture = layers, heightMap = {layer = 1}, heightScale = 0.04, lightMap = {layer = 2, texCoord = 1}}) rock.projection = 'object' return rock.projection .. ' ' .. f(rock.projectionScale, rock.heightScale) .. ' ' .. tostring(rock.stochasticTiling) .. ' ' .. rock.heightMap.layer .. ' ' .. rock.lightMap.texCoord"), "object 0.50 0.04 true 1 1");
    EXPECT_EQ(lua("local wall = graphics3d.newMaterial({mapTexture = layers, lightMap = {layer = 1, texCoord = 1}}) wall.lightMapDirection = {layer = 2, texCoord = 1} wall.shadowMask = {layer = 1} wall.lightMapBicubic = true local before = wall.lightMapDirection.layer .. ' ' .. wall.shadowMask.layer .. ' ' .. tostring(wall.lightMapBicubic) wall.lightMapDirection = nil return before .. ' ' .. tostring(wall.lightMapDirection)"), "2 1 true nil");
    EXPECT_EQ(lua("local stone = graphics3d.newMaterial({normalSpace = 'object', mapTexture = layers, bumpMap = {layer = 1}, bumpScale = 0.02, displacementMap = {layer = 2, texCoord = 1}, displacementScale = 0.3}) stone.displacementBias = -0.15 return stone.normalSpace .. ' ' .. f(stone.bumpScale, stone.displacementScale, stone.displacementBias) .. ' ' .. stone.bumpMap.layer .. ' ' .. stone.displacementMap.texCoord"), "object 0.02 0.30 -0.15 1 1");
    EXPECT_EQ(lua("local hero = graphics3d.newMaterial({model = 'toon', toonBands = 4, toonSoftness = 0.1, mapTexture = layers, toonRampMap = {layer = 2}}) hero.model = 'hair' hero.hairShift = -0.2 return hero.model .. ' ' .. f(hero.toonBands, hero.toonSoftness, hero.hairShift) .. ' ' .. hero.toonRampMap.layer"), "hair 4.00 0.10 -0.20 2");
    EXPECT_EQ(lua("local chrome = graphics3d.newMaterial({model = 'unlit', environmentMapping = 'reflection', environmentBlend = 'add', environmentStrength = 0.5, rangeStart = 1, rangeEnd = 5}) chrome.environmentMapping = 'refraction' return chrome.environmentMapping .. ' ' .. chrome.environmentBlend .. ' ' .. f(chrome.environmentStrength, chrome.rangeStart, chrome.rangeEnd) .. ' ' .. tostring(chrome.matcapTexture)"), "refraction add 0.50 1.00 5.00 nil");
    EXPECT_EQ(lua("local ink = graphics3d.newMaterial({contourWidth = 0.02, contourColor = {0.5, 0, 0, 1}}) ink.contourWidth = 2 ink.contourUnit = 'points' return ink.contourUnit .. ' ' .. f(ink.contourWidth, ink.contourColor.r) .. ' ' .. graphics3d.newMaterial().contourUnit"), "points 2.00 0.50 meters");
    EXPECT_NE(lua("graphics3d.newMaterial({alphaMode = 'blend', contourWidth = 0.02})").find("only a solid material takes one"), std::string::npos);
    EXPECT_EQ(lua("local wire = graphics3d.newMaterial({wireframeWidth = 2, wireframeColor = {0.5, 0, 0, 1}, wireframeOnly = true}) wire.wireframeWidth = 3 return f(wire.wireframeWidth, wire.wireframeColor.r) .. ' ' .. tostring(wire.wireframeOnly)"), "3.00 0.50 true");
    EXPECT_NE(lua("graphics3d.newMaterial({contourUnit = 'pixels'})").find("pixels"), std::string::npos);
    EXPECT_NE(lua("graphics3d.newMaterial({model = 'shadowOnly'})").find("so it takes the alpha mode \"blend\"."), std::string::npos);
    EXPECT_NE(lua("graphics3d.newMaterial({projectionSharpness = 0})").find("The projection sharpness of a material must be a finite number of 1 or more."), std::string::npos);
}

TEST_F(RenderWorld3DTest, LightsReadAndWriteTheirWorld) {
    fixture.runLua("sun = world:addLight() lamp = world:addLight({type = 'spot', intensity = 600, position = m.vec3(0, 3, 0), direction = m.vec3(0, -2, 0), range = 8, innerConeAngle = 0.2, outerConeAngle = 0.5})");
    EXPECT_EQ(lua("return world.lightCount .. ' ' .. sun.type .. ' ' .. f(sun.intensity, sun.direction.y, sun.outerConeAngle) .. ' ' .. tostring(world:containsLight(lamp))"), "2 directional 1.00 -1.00 0.79 true");
    EXPECT_EQ(lua("return lamp.type .. ' ' .. f(lamp.intensity, lamp.position.y, lamp.direction.y, lamp.range, lamp.innerConeAngle, lamp.outerConeAngle)"), "spot 600.00 3.00 -1.00 8.00 0.20 0.50");

    fixture.runLua("sun.type = 'hemisphere' sun.color = {r = 0.5, g = 0.7, b = 1, a = 1} sun.groundColor = {r = 0.3, g = 0.2, b = 0.1, a = 1} sun.visible = false");
    EXPECT_EQ(lua("return sun.type .. ' ' .. f(sun.color.g, sun.groundColor.r) .. ' ' .. tostring(sun.visible) .. ' ' .. tostring(sun == lamp)"), "hemisphere 0.70 0.30 false false");

    fixture.runLua("lamp.castsShadows = true lamp.shadowBias = 2 sun.castsShadows = true sun.shadowCascades = 2 sun.shadowDistance = 80 sun.shadowNormalBias = 0.5");
    EXPECT_EQ(lua("return tostring(lamp.castsShadows) .. ' ' .. sun.shadowCascades .. ' ' .. f(sun.shadowDistance, lamp.shadowBias, sun.shadowNormalBias)"), "true 2 80.00 2.00 0.50");
    fixture.runLua("lamp.shadowFilter = 'vsm' lamp.shadowBlur = 4 sun.shadowFilter = 'pcss' sun.sourceAngle = 0.02 shade = world:addLight({type = 'point', castsShadows = true, shadowFilter = 'evsm', sourceRadius = 0.2})");
    EXPECT_EQ(lua("return lamp.shadowFilter .. ' ' .. sun.shadowFilter .. ' ' .. shade.shadowFilter .. ' ' .. f(lamp.shadowBlur, sun.sourceAngle, shade.sourceRadius, sun.sourceRadius)"), "vsm pcss evsm 4.00 0.02 0.20 0.05");
    fixture.runLua("moon = world:addLight({skyBody = 'moon'}) before = sun.skyBody sun.skyBody = 'none'");
    EXPECT_EQ(lua("return before .. ' ' .. sun.skyBody .. ' ' .. moon.skyBody"), "auto none moon");
    fixture.runLua("world:removeLight(moon)");
    fixture.runLua("crate = world:add({mesh = mesh, materials = {material}, castsShadows = false})");
    EXPECT_EQ(lua("local before = crate.castsShadows crate.castsShadows = true return tostring(before) .. ' ' .. tostring(crate.castsShadows)"), "false true");
    fixture.runLua("sun.shadowCascadeSplit = 0.5 sun.shadowCascadeBlend = 0.3 sun.shadowDistanceFade = 0.2 lamp.shadowLeakReduction = 2");
    EXPECT_EQ(lua("return f(sun.shadowCascadeSplit, sun.shadowCascadeBlend, sun.shadowDistanceFade, lamp.shadowLeakReduction, sun.shadowLeakReduction)"), "0.50 0.30 0.20 2.00 1.00");
    fixture.runLua("backdrop = world:add({mesh = mesh, materials = {material}, receivesShadows = false})");
    EXPECT_EQ(lua("local before = backdrop.receivesShadows backdrop.receivesShadows = true return tostring(before) .. ' ' .. tostring(backdrop.receivesShadows) .. ' ' .. tostring(crate.receivesShadows)"), "false true true");
    fixture.runLua("stand = world:add({mesh = mesh, materials = {material}, shadowOnly = true}) lamp.shadowIntensity = 0.4 shade.shadowIntensity = 0");
    EXPECT_EQ(lua("return tostring(stand.awaitingPipelines)"), "false");
    EXPECT_EQ(lua("local before = stand.shadowOnly stand.shadowOnly = false return tostring(before) .. ' ' .. tostring(stand.shadowOnly) .. ' ' .. f(lamp.shadowIntensity, shade.shadowIntensity, sun.shadowIntensity)"), "true false 0.40 0.00 1.00");

    fixture.runLua("floor = world:addLight({type = 'spot', castsShadows = true, shadowMethod = 'planar', shadowPlane = {normal = {0, 1, 0}, distance = -1}}) lamp.shadowMethod = 'volume'");
    EXPECT_EQ(lua("return floor.shadowMethod .. ' ' .. lamp.shadowMethod .. ' ' .. sun.shadowMethod .. ' ' .. f(floor.shadowPlane.normal.y, floor.shadowPlane.distance)"), "planar volume map 1.00 -1.00");
    fixture.runLua("world:removeLight(floor)");

    fixture.runLua("world:removeLight(shade) world:removeLight(lamp)");
    EXPECT_EQ(lua("return world.lightCount .. ' ' .. tostring(lamp.valid) .. ' ' .. tostring(world:containsLight(lamp))"), "1 false false");
}

TEST_F(RenderWorld3DTest, OccludersReadAndWriteTheirWorld) {
    fixture.runLua("wall = world:addOccluder({transform = m.compose({0, 2, -10}), size = m.vec2(20, 4)})");
    EXPECT_EQ(lua("return world.occluderCount .. ' ' .. f(wall.size.x, wall.size.y, wall.transform:apply(m.vec3(0, 0, 0)).z) .. ' ' .. tostring(world:containsOccluder(wall))"), "1 20.00 4.00 -10.00 true");

    fixture.runLua("wall.size = m.vec2(6, 3) wall.layers = 2");
    EXPECT_EQ(lua("return f(wall.size.x, wall.size.y) .. ' ' .. wall.layers"), "6.00 3.00 2");
    EXPECT_NE(lua("wall.size = m.vec2(0, 3)").find("The size of an occluder must have finite sides above 0."), std::string::npos);
    EXPECT_NE(lua("local other = nodes.newWorld() graphics3d.renderWorld(other):removeOccluder(wall)").find("This occluder belongs to another render world."), std::string::npos);
    EXPECT_NE(lua("world:addOccluder({depth = 1})").find("Unknown option \"depth\"."), std::string::npos);

    // A mesh takes the place of the rectangle until the occluder lets go of it.
    fixture.runLua("shape = graphics3d.newOccluderMesh(graphics3d.primitives.sphere({radius = 2}), {triangles = 100, maxError = 0.1}) wall.mesh = shape");
    EXPECT_EQ(lua("return tostring(wall.mesh == shape) .. ' ' .. tostring(shape.closed) .. ' ' .. tostring(shape.triangleCount <= 100) .. ' ' .. tostring(shape.sphere.radius < 2)"), "true true true true");
    EXPECT_EQ(lua("wall.mesh = nil return tostring(wall.mesh) .. ' ' .. tostring(world:addOccluder({mesh = shape}).mesh == shape)"), "nil true");
    EXPECT_NE(lua("graphics3d.newOccluderMesh(graphics3d.primitives.box(), {triangles = 0})").find("An occluder mesh aims for 1 to 16384 triangles, but 0 were asked for."), std::string::npos);
    EXPECT_NE(lua("graphics3d.newOccluderMesh(graphics3d.primitives.box(), {error = 1})").find("Unknown option \"error\"."), std::string::npos);

    fixture.runLua("world:removeOccluder(wall)");
    EXPECT_EQ(lua("return world.occluderCount .. ' ' .. tostring(wall.valid)"), "1 false");
}

// A group of levels of detail reads and writes its world, and the instances name their group and their level.
TEST_F(RenderWorld3DTest, GroupsOfLevelsReadAndWriteTheirWorld) {
    // clang-format off
    fixture.runLua(R"(
        block = world:addLodGroup({screenSizes = {0.2}, lodBias = 2})
        house = world:addLodGroup({screenSizes = {0.4, 0.1}, lodGroup = block})
        local mesh = graphics3d.newMesh(graphics3d.primitives.box())
        local material = graphics3d.newMaterial()
        wall = world:add({mesh = mesh, materials = {material}, transform = m.compose({3, 0, 0}), lodGroup = house})
        joined = world:add({mesh = mesh, materials = {material}, lodGroup = block, lodGroupLevel = 1})
    )");
    // clang-format on
    EXPECT_EQ(lua("return world.lodGroupCount .. ' ' .. block.lodBias .. ' ' .. #house.screenSizes .. ' ' .. block.lodLevel .. ' ' .. f(block.bounds.center.x)"), "2 2.0 2 0 3.00");
    EXPECT_EQ(lua("return tostring(wall.lodGroup == house) .. ' ' .. tostring(house.lodGroup == block) .. ' ' .. joined.lodGroupLevel .. ' ' .. tostring(block.lodGroup)"), "true true 1 nil");
    EXPECT_EQ(lua("joined.lodGroup = nil joined.lodGroup = house joined.lodGroupLevel = 2 return joined.lodGroupLevel"), "2");
    EXPECT_EQ(lua("block.bounds = m.sphere3d(m.vec3(1, 0, 0), 5) return f(block.bounds.radius)"), "5.00");

    EXPECT_EQ(lua("block.minLodLevel = 1 return block.minLodLevel .. ' ' .. block.lodLevel"), "1 1");
    EXPECT_EQ(lua("local part = require('haylen.nodes3d').tree(nodesWorld):add({}):addComponent('lodGroup3d', {screenSizes = {0.5, 0.25}, lodBias = 2, minLodLevel = 1}) return #part:get('screenSizes') .. ' ' .. f(part:get('screenSizes')[2], part:get('lodBias')) .. ' ' .. part:get('lodLevel')"), "2 0.25 2.00 1");

    EXPECT_NE(lua("world:addLodGroup({screenSizes = {0.1, 0.4}})").find("The screen sizes of a group of levels of detail must run from below 1 to above 0, each below the one before it."), std::string::npos);
    EXPECT_NE(lua("block.lodGroup = house").find("A group of levels of detail cannot be a member of itself or of a group inside it."), std::string::npos);
    EXPECT_NE(lua("graphics3d.renderWorld(nodes.newWorld()):addLodGroup({screenSizes = {0.2}, lodGroup = block})").find("This group of levels of detail belongs to another render world."), std::string::npos);
    EXPECT_EQ(lua("world:removeLodGroup(house) return tostring(house.valid) .. ' ' .. tostring(wall.lodGroup) .. ' ' .. joined.lodGroupLevel"), "false nil 0");
}

// A clip group reads and writes its world, the instances and the parts name their group, and rays pass what it cuts away.
TEST_F(RenderWorld3DTest, ClipGroupsReadAndWriteTheirWorld) {
    // clang-format off
    fixture.runLua(R"(
        room = world:addClipGroup({planes = {m.plane3d(m.vec3(0, 1, 0), -50)}})
        open = world:addClipGroup({planes = {m.plane3d(m.vec3(1, 0, 0), 0)}, mode = 'intersection', parent = room})
        local mesh = graphics3d.newMesh(graphics3d.primitives.box(), {pickable = true})
        engine = world:add({mesh = mesh, materials = {graphics3d.newMaterial()}, clipGroup = open})
        wire = world:addLines({points = {{0, 0, 0}, {0, 1, 0}}})
        wire.clipGroup = open
        node = require('haylen.nodes3d').tree(nodesWorld):add({position = {0, 2, 0}})
        part = node:addComponent('clipGroup3d', {planes = {m.vec4(0, 1, 0, 1)}, shadows = true})
        function meets(x) return tostring(world:raycast(m.ray3d(m.vec3(x, 0.1, 5), m.vec3(0, 0, -1))) ~= nil) end
    )");
    // clang-format on
    EXPECT_EQ(lua("return world.clipGroupCount .. ' ' .. open.mode .. ' ' .. #open.planes .. ' ' .. tostring(open.shadows) .. ' ' .. tostring(open.parent == room) .. ' ' .. tostring(room.parent)"), "2 intersection 1 false true nil");
    EXPECT_EQ(lua("return tostring(engine.clipGroup == open) .. ' ' .. tostring(wire.clipGroup == open)"), "true true");
    EXPECT_EQ(lua("return meets(-0.2) .. ' ' .. meets(0.2)"), "false true");
    EXPECT_EQ(lua("open.planes = {m.plane3d(m.vec3(-1, 0, 0), 0)} return meets(-0.2) .. ' ' .. meets(0.2)"), "true false");

    EXPECT_EQ(lua("local group = world:findClipGroup(node) return f(group.planes[1].distance) .. ' ' .. tostring(group.shadows) .. ' ' .. part:get('mode')"), "3.00 true union");
    EXPECT_EQ(lua("local face = graphics3d.newMaterial() open.cap = face local given = open.cap == face open.cap = nil return tostring(given) .. ' ' .. tostring(open.cap) .. ' ' .. tostring(world:addClipGroup({cap = face}).cap == face)"), "true nil true");
    EXPECT_EQ(lua("open.frame = engine.transform local kept = open.frame == engine.transform local place = world:findClipGroup(node).frame:apply(m.vec3(0, 0, 0)) return tostring(kept) .. ' ' .. f(place.y)"), "true 2.00");
    EXPECT_EQ(lua("open.cap = graphics3d.newMaterial() local hit = world:raycast(m.ray3d(m.vec3(-5, 0.1, 0.2), m.vec3(1, 0, 0))) local side = world:raycast(m.ray3d(m.vec3(5, 0.1, 0.2), m.vec3(-1, 0, 0))) open.cap = nil return tostring(side.cap) .. ' ' .. tostring(side.triangle) .. ' ' .. f(side.normal.x) .. ' ' .. tostring(hit.cap) .. ' ' .. type(hit.triangle)"), "true nil 1.00 false number");
    EXPECT_NE(lua("open.frame = m.compose({0, 0, 0}, m.quat(), {1, 0, 1})").find("The frame of a clip group is a placement in the world"), std::string::npos);
    EXPECT_EQ(lua("local face = graphics3d.newMaterial() graphics3d.setClipCap(part, face) node.y = 3 local group = world:findClipGroup(node) return tostring(group.cap == face) .. ' ' .. tostring(part:get('cap') == '')"), "true true");
    EXPECT_NE(lua("open.cap = graphics3d.newMaterial({alphaMode = 'blend'})").find("A cap closes a cut with a solid face"), std::string::npos);
    EXPECT_NE(lua("graphics3d.setClipCap(node:addComponent('mesh3d'), nil)").find("The cap of a clip group needs a component of the type \"clipGroup3d\"."), std::string::npos);
    EXPECT_EQ(lua("part:remove() return tostring(world:findClipGroup(node))"), "nil");

    EXPECT_NE(lua("room.parent = open").find("A clip group cannot lie inside itself."), std::string::npos);
    EXPECT_NE(lua("graphics3d.renderWorld(nodes.newWorld()):addClipGroup({parent = room})").find("This clip group belongs to another render world."), std::string::npos);
    EXPECT_NE(lua("wire.clipGroup = graphics3d.renderWorld(nodes.newWorld()):addClipGroup({})").find("This clip group belongs to another render world."), std::string::npos);
    EXPECT_EQ(lua("world:removeClipGroup(open) wire.clipGroup = nil return tostring(open.valid) .. ' ' .. tostring(engine.clipGroup) .. ' ' .. tostring(wire.clipGroup) .. ' ' .. meets(0.2)"), "false nil nil true");
}

// A rectangle light takes its size and its width axis, which turns across its direction, and refuses shadows.
TEST_F(RenderWorld3DTest, RectangleLightsTakeTheirSizeAndWidthAxis) {
    fixture.runLua("panel = world:addLight({type = 'rectangle', intensity = 40, position = m.vec3(0, 3, 0), direction = m.vec3(0, -1, 0), size = m.vec2(2, 0.5), widthAxis = m.vec3(1, 1, 0)})");
    EXPECT_EQ(lua("return panel.type .. ' ' .. f(panel.size.x, panel.size.y, panel.widthAxis.x, panel.widthAxis.y)"), "rectangle 2.00 0.50 1.00 0.00");

    fixture.runLua("panel.size = m.vec2(1, 1) panel.widthAxis = m.vec3(0, 0, 3)");
    EXPECT_EQ(lua("return f(panel.size.y, panel.widthAxis.z)"), "1.00 1.00");
    EXPECT_NE(lua("panel.castsShadows = true").find("A rectangle light casts no shadows, so it cannot ask to cast them."), std::string::npos);
    EXPECT_NE(lua("panel.widthAxis = m.vec3(0, 2, 0)").find("The width axis of a rectangle light must be a finite vector that does not lie along its direction."), std::string::npos);
    EXPECT_NE(lua("panel.size = m.vec2(0, 1)").find("The size of a light must be a finite width and height in meters above 0."), std::string::npos);
}

// The options of how a light shines read back as they were set, and the unit of the type tells what the lumens of a lamp come to.
TEST_F(RenderWorld3DTest, LightsTakeLumensATemperatureLayersAndADistance) {
    fixture.runLua("bulb = world:addLight({type = 'point', intensity = 800, intensityUnit = 'lumens', temperature = 2700, specular = 0.5, layers = 6, maxDistance = 40, fadeDistance = 5})");
    EXPECT_EQ(lua("return bulb.intensityUnit .. ' ' .. bulb.layers .. ' ' .. f(bulb.intensity, bulb.standardIntensity, bulb.temperature, bulb.specular, bulb.maxDistance, bulb.fadeDistance)"), "lumens 6 800.00 63.66 2700.00 0.50 40.00 5.00");

    fixture.runLua("bulb.intensityUnit = 'standard' bulb.intensity = -4 bulb.type = 'disk'");
    EXPECT_EQ(lua("return bulb.type .. ' ' .. f(bulb.standardIntensity)"), "disk -4.00");
    EXPECT_NE(lua("bulb.cookie = require('haylen.graphics').newTexture(2, 2)").find("Only a directional, point or spot light shines through a cookie."), std::string::npos);
    EXPECT_NE(lua("bulb.castsShadows = true").find("A disk light casts no shadows, so it cannot ask to cast them."), std::string::npos);
}

// A point light shines by a profile that the asset of an IES file or the text of one gives, which keeps its peak and its samples, and the light component of a node loads its profile by the path of its file.
TEST_F(RenderWorld3DTest, PointLightsShineByTheProfilesOfIesFiles) {
    // clang-format off
    fixture.runLua(R"(
        assets = require('haylen.assets')
        lighting3d = require('haylen.lighting3d')
        desk = assets.load('desk-lamp.ies')
        lamp = world:addLight({type = 'point', intensity = desk.peakIntensity, position = m.vec3(0, 2, 0), direction = m.vec3(0, -1, 0), widthAxis = m.vec3(2, 0, 0), profile = desk})
    )");
    // clang-format on
    EXPECT_EQ(lua("return f(desk.peakIntensity, desk:sample(0, 0), desk:sample(math.pi, 0), lamp.widthAxis.x) .. ' ' .. tostring(lamp.profile == desk)"), "800.00 1.00 0.00 1.00 true");

    fixture.runLua("dim = lighting3d.newLightProfile('IESNA:LM-63-2002\\nTILT=NONE\\n1 1000 1 2 1 1 2 0 0 0\\n1 1 100\\n0 180\\n0\\n50 0\\n', 'lamps/dim.ies') lamp.profile = dim");
    EXPECT_EQ(lua("return f(dim.peakIntensity) .. ' ' .. tostring(lamp.profile == dim) .. ' ' .. tostring(dim == desk)"), "50.00 true false");
    EXPECT_NE(lua("lighting3d.newLightProfile('TILT=NONE\\n1 1000 1 1 1 3 2 0 0 0\\n1 1 100\\n0\\n0\\n1\\n', 'lamps/car.ies')").find("The IES file \"lamps/car.ies\" gives the photometry of type A, which Haylen does not read, so export it with the photometry of type C."), std::string::npos);
    EXPECT_NE(lua("lamp.type = 'spot'").find("Only a point light shines by a profile."), std::string::npos);

    // clang-format off
    fixture.runLua(R"(
        nodes3d = require('haylen.nodes3d')
        tree = nodes3d.tree(nodesWorld)
        hall = tree:add({name = 'hall', position = m.vec3(0, 3, 0)})
        light = hall:addComponent('light3d', {type = 'point', intensity = 900, profile = 'desk-lamp.ies'})
    )");
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(lua("return light:get('profile') .. ' ' .. world.lightCount"), "desk-lamp.ies 2");
}

// A decal takes its options as properties, belongs to the world that made it, and shows at a node through the component `decal3d`, whose properties read what `graphics3d.setDecal` gave it.
TEST_F(RenderWorld3DTest, DecalsReadAndWriteTheirWorldAndShowAtNodes) {
    fixture.runLua("graphics = require('haylen.graphics') paint = graphics.newTexture(2, 2) hole = world:addDecal({position = {1, 2, 3}, size = {0.5, 0.5, 0.2}, baseColorTexture = paint, roughness = 0.25, region = {0.5, 0, 0.5, 1}, order = 2})");
    EXPECT_EQ(lua("return world.decalCount .. ' ' .. tostring(hole.valid) .. ' ' .. f(hole.position.x, hole.size.z, hole.roughness, hole.region.width) .. ' ' .. tostring(hole.metallic) .. ' ' .. tostring(hole.baseColorTexture == paint) .. ' ' .. tostring(hole.normalTexture) .. ' ' .. hole.order"), "1 true 1.00 0.20 0.25 0.50 nil true nil 2");
    EXPECT_EQ(lua("local plain = world:addDecal() local text = f(plain.size.x, plain.normalScale, plain.maxAngle, plain.fadeAngle, plain.fadeDistance) .. ' ' .. tostring(plain.maxDistance == math.huge) .. ' ' .. tostring(plain.coversColor) .. ' ' .. tostring(plain.visible) .. ' ' .. tostring(plain == hole) world:removeDecal(plain) return text"), "1.00 1.00 1.40 0.35 1.00 true true true false");

    fixture.runLua("hole.color = '#00FF00' hole.metallic = 1 hole.roughness = nil hole.layers = 4 hole.visible = false hole.baseColorTexture = nil hole.emissiveTexture = paint hole.position = {4, 0, 0}");
    EXPECT_EQ(lua("return f(hole.color.g, hole.color.r, hole.metallic, hole.position.x) .. ' ' .. tostring(hole.roughness) .. ' ' .. hole.layers .. ' ' .. tostring(hole.visible) .. ' ' .. tostring(hole.baseColorTexture) .. ' ' .. tostring(hole.emissiveTexture == paint)"), "1.00 0.00 1.00 4.00 nil 4 false nil true");
    EXPECT_NE(lua("hole.size = {1, 0, 1}").find("The size of a decal must be a finite width, height and depth in meters above 0."), std::string::npos);
    EXPECT_NE(lua("world:addDecal({colour = '#FFFFFF'})").find("Unknown option \"colour\"."), std::string::npos);
    EXPECT_NE(lua("graphics3d.renderWorld(nodes.newWorld()):removeDecal(hole)").find("This decal belongs to another render world."), std::string::npos);

    fixture.runLua("world:removeDecal(hole)");
    EXPECT_EQ(lua("return world.decalCount .. ' ' .. tostring(hole.valid)"), "0 false");
    EXPECT_NE(lua("return hole.order").find("The decal is not in this render world"), std::string::npos);

    // clang-format off
    fixture.runLua(R"(
        tree = require('haylen.nodes3d').tree(nodesWorld)
        stain = tree:add({position = {0, 1, 0}, scale = {2, 2, 2}}):addComponent('decal3d', {size = {1, 1, 0.5}, roughness = 0.1})
        graphics3d.setDecal(stain, {baseColorTexture = paint, coversColor = false, size = {1, 1, 0.5}})
        stain:set('order', 3)
    )");
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(lua("return world.decalCount .. ' ' .. tostring(stain:get('coversColor')) .. ' ' .. stain:get('order') .. ' ' .. tostring(stain:get('roughness')) .. ' ' .. f(stain:get('size').z)"), "1 false 3 nil 0.50");
    EXPECT_NE(lua("graphics3d.setDecal(tree:add({}):addComponent('light3d'), {})").find("A decal of a node needs a component of the type \"decal3d\"."), std::string::npos);
}

// A reflection probe takes its options as properties, belongs to the world that made it, and lights around a node through the component `reflectionProbe3d`, whose properties read what `graphics3d.setReflectionProbe` gave it.
TEST_F(RenderWorld3DTest, ReflectionProbesReadAndWriteTheirWorldAndLightAroundNodes) {
    fixture.runLua("sky = require('haylen.lighting3d').newEnvironment({resolution = 16}) hall = world:addReflectionProbe({position = {1, 2, 3}, size = {8, 4, 6}, update = 'interval', updateInterval = 0.5, facesPerFrame = 2, environment = sky})");
    EXPECT_EQ(lua("return world.reflectionProbeCount .. ' ' .. tostring(hall.valid) .. ' ' .. f(hall.position.x, hall.size.z, hall.updateInterval) .. ' ' .. hall.update .. ' ' .. hall.facesPerFrame .. ' ' .. tostring(hall.environment == sky)"), "1 true 1.00 6.00 0.50 interval 2 true");
    EXPECT_EQ(lua("local plain = world:addReflectionProbe() local text = f(plain.size.x, plain.blendDistance, plain.intensity, plain.nearPlane, plain.farPlane) .. ' ' .. plain.resolution .. ' ' .. plain.update .. ' ' .. tostring(plain.boxProjection) .. ' ' .. tostring(plain.environment) .. ' ' .. tostring(plain == hall) world:removeReflectionProbe(plain) return text"), "10.00 0.50 1.00 0.10 100.00 128 sky true nil false");

    fixture.runLua("hall.environment = nil hall.boxProjection = false hall.priority = 2 hall.captureOffset = {0, 1, 0} hall.captureLayers = 5 hall:refresh()");
    EXPECT_EQ(lua("return tostring(hall.environment) .. ' ' .. tostring(hall.boxProjection) .. ' ' .. hall.priority .. ' ' .. f(hall.captureOffset.y) .. ' ' .. hall.captureLayers"), "nil false 2 1.00 5");
    EXPECT_NE(lua("hall.resolution = 100").find("The resolution of a reflection probe must be a power of 2 from 16 to 512."), std::string::npos);
    EXPECT_NE(lua("world:addReflectionProbe({box = true})").find("Unknown option \"box\"."), std::string::npos);
    EXPECT_NE(lua("graphics3d.renderWorld(nodes.newWorld()):removeReflectionProbe(hall)").find("This reflection probe belongs to another render world."), std::string::npos);

    fixture.runLua("world:removeReflectionProbe(hall)");
    EXPECT_EQ(lua("return world.reflectionProbeCount .. ' ' .. tostring(hall.valid)"), "0 false");
    EXPECT_NE(lua("hall:refresh()").find("The reflection probe is not in this render world"), std::string::npos);

    // clang-format off
    fixture.runLua(R"(
        tree = require('haylen.nodes3d').tree(nodesWorld)
        room = tree:add({position = {0, 1, 0}, scale = {2, 2, 2}}):addComponent('reflectionProbe3d', {size = {4, 3, 5}, update = 'move'})
        graphics3d.setReflectionProbe(room, {size = {4, 3, 5}, resolution = 64, environment = sky})
        graphics3d.refreshReflectionProbe(room)
        room:set('priority', 3)
    )");
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(lua("return world.reflectionProbeCount .. ' ' .. room:get('update') .. ' ' .. room:get('resolution') .. ' ' .. room:get('priority') .. ' ' .. f(room:get('size').z)"), "1 sky 64 3 5.00");
    EXPECT_NE(lua("graphics3d.setReflectionProbe(tree:add({}):addComponent('light3d'), {})").find("A reflection probe of a node needs a component of the type \"reflectionProbe3d\"."), std::string::npos);
}

// A volume of fog takes its options as properties, belongs to the world that made it, and lies around a node through the component `fogVolume3d`, whose properties read what `graphics3d.setFogVolume` gave it.
TEST_F(RenderWorld3DTest, FogVolumesReadAndWriteTheirWorldAndLieAroundNodes) {
    fixture.runLua("smoke = world:addFogVolume({shape = 'ellipsoid', position = {1, 2, 3}, size = {8, 4, 6}, density = 0.5, scattering = 0.75, noise = 1, noiseVelocity = {0, 0.5, 0}})");
    EXPECT_EQ(lua("return world.fogVolumeCount .. ' ' .. tostring(smoke.valid) .. ' ' .. smoke.shape .. ' ' .. f(smoke.position.x, smoke.size.z, smoke.density, smoke.scattering, smoke.noise, smoke.noiseVelocity.y)"), "1 true ellipsoid 1.00 6.00 0.50 0.75 1.00 0.50");
    EXPECT_EQ(lua("local plain = world:addFogVolume() local text = plain.shape .. ' ' .. f(plain.size.x, plain.density, plain.fadeDistance, plain.intensity, plain.environment, plain.scattering, plain.anisotropy, plain.noise, plain.noiseSize) .. ' ' .. tostring(plain.visible) .. ' ' .. tostring(plain == smoke) world:removeFogVolume(plain) return text"), "box 4.00 0.20 1.00 1.00 0.00 0.00 0.00 0.00 1.00 true false");
    fixture.runLua("smoke.density = 0.25 smoke.shape = 'box' smoke.layers = 2");
    EXPECT_EQ(lua("return smoke.shape .. ' ' .. smoke.layers .. ' ' .. f(smoke.density)"), "box 2 0.25");
    EXPECT_NE(lua("smoke.noise = 2").find("The noise of a volume of fog must be a number from 0 to 1."), std::string::npos);
    EXPECT_NE(lua("world:addFogVolume({radius = 1})").find("Unknown option \"radius\"."), std::string::npos);
    EXPECT_NE(lua("graphics3d.renderWorld(nodes.newWorld()):removeFogVolume(smoke)").find("This volume of fog belongs to another render world."), std::string::npos);

    fixture.runLua("world:removeFogVolume(smoke)");
    EXPECT_EQ(lua("return world.fogVolumeCount .. ' ' .. tostring(smoke.valid)"), "0 false");
    EXPECT_NE(lua("return smoke.density").find("The volume of fog is not in this render world"), std::string::npos);

    // clang-format off
    fixture.runLua(R"(
        tree = require('haylen.nodes3d').tree(nodesWorld)
        steam = tree:add({position = {0, 1, 0}, scale = {2, 2, 2}}):addComponent('fogVolume3d', {size = {4, 3, 5}})
        graphics3d.setFogVolume(steam, {size = {4, 3, 5}, shape = 'ellipsoid', tint = '#FF0000'})
        steam:set('density', 0.5)
    )");
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(lua("return world.fogVolumeCount .. ' ' .. steam:get('shape') .. ' ' .. f(steam:get('size').z, steam:get('density'))"), "1 ellipsoid 5.00 0.50");
    EXPECT_NE(lua("graphics3d.setFogVolume(tree:add({}):addComponent('light3d'), {})").find("A volume of fog of a node needs a component of the type \"fogVolume3d\"."), std::string::npos);
}

// A grid of light probes takes its options as properties, belongs to the world that made it, takes the light that a script baked instead of its captures, and lights around a node through the component `lightProbeGrid3d`, whose properties read what `graphics3d.setLightProbeGrid` gave it.
TEST_F(RenderWorld3DTest, LightProbeGridsReadAndWriteTheirWorldAndLightAroundNodes) {
    fixture.runLua("hall = world:addLightProbeGrid({position = {1, 2, 3}, size = {8, 4, 6}, counts = {5, 3, 4}, update = 'interval', updateInterval = 0.5, probesPerFrame = 4})");
    EXPECT_EQ(lua("return world.lightProbeGridCount .. ' ' .. tostring(hall.valid) .. ' ' .. f(hall.position.x, hall.size.z, hall.counts.x, hall.updateInterval) .. ' ' .. hall.update .. ' ' .. hall.probesPerFrame"), "1 true 1.00 6.00 5.00 0.50 interval 4");
    EXPECT_EQ(lua("local plain = world:addLightProbeGrid() local text = f(plain.size.x, plain.counts.y, plain.blendDistance, plain.normalBias, plain.intensity, plain.nearPlane, plain.farPlane) .. ' ' .. plain.resolution .. ' ' .. plain.update .. ' ' .. plain.bounces .. ' ' .. tostring(plain.probes) .. ' ' .. tostring(plain == hall) world:removeLightProbeGrid(plain) return text"), "10.00 3.00 1.00 0.20 1.00 0.05 100.00 32 once 2 nil false");

    // The baked probes bring their own counts, and the grid takes its own back once they leave.
    fixture.runLua("lighting3d = require('haylen.lighting3d') light = {} for probe = 1, 8 do light[probe] = lighting3d.newLightHarmonics() end baked = lighting3d.newLightProbes({counts = {2, 2, 2}, harmonics = light}) hall.probes = baked");
    EXPECT_EQ(lua("return tostring(hall.probes == baked) .. ' ' .. f(hall.counts.x)"), "true 2.00");
    fixture.runLua("hall.probes = nil hall.priority = 2 hall.bounces = 3 hall.captureLayers = 5 hall.update = 'live' hall.levels = 3 hall.raysPerProbe = 128 hall.hysteresis = 0.5 hall:refresh()");
    EXPECT_EQ(lua("return tostring(hall.probes) .. ' ' .. f(hall.counts.x) .. ' ' .. hall.priority .. ' ' .. hall.bounces .. ' ' .. hall.captureLayers .. ' ' .. hall.update .. ' ' .. hall.levels .. ' ' .. hall.raysPerProbe .. ' ' .. f(hall.hysteresis)"), "nil 5.00 2 3 5 live 3 128 0.50");
    EXPECT_NE(lua("hall.resolution = 100").find("The resolution of a grid of light probes must be a power of 2 from 8 to 64."), std::string::npos);
    EXPECT_NE(lua("hall.counts = {2.5, 2, 2}").find("The counts of the probes of a grid must be whole numbers from 2 to 64."), std::string::npos);
    EXPECT_NE(lua("world:addLightProbeGrid({box = true})").find("Unknown option \"box\"."), std::string::npos);
    EXPECT_NE(lua("graphics3d.renderWorld(nodes.newWorld()):removeLightProbeGrid(hall)").find("This grid of light probes belongs to another render world."), std::string::npos);

    fixture.runLua("world:removeLightProbeGrid(hall)");
    EXPECT_EQ(lua("return world.lightProbeGridCount .. ' ' .. tostring(hall.valid)"), "0 false");
    EXPECT_NE(lua("hall:refresh()").find("The grid of light probes is not in this render world"), std::string::npos);

    // clang-format off
    fixture.runLua(R"(
        tree = require('haylen.nodes3d').tree(nodesWorld)
        room = tree:add({position = {0, 1, 0}, scale = {2, 2, 2}}):addComponent('lightProbeGrid3d', {size = {4, 3, 5}, update = 'move'})
        graphics3d.setLightProbeGrid(room, {size = {4, 3, 5}, counts = {3, 2, 3}, resolution = 16})
        graphics3d.refreshLightProbeGrid(room)
        room:set('priority', 3)
    )");
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(lua("return world.lightProbeGridCount .. ' ' .. room:get('update') .. ' ' .. room:get('resolution') .. ' ' .. room:get('priority') .. ' ' .. f(room:get('size').z, room:get('counts').x)"), "1 once 16 3 5.00 3.00");
    EXPECT_NE(lua("graphics3d.setLightProbeGrid(tree:add({}):addComponent('light3d'), {})").find("A grid of light probes of a node needs a component of the type \"lightProbeGrid3d\"."), std::string::npos);
}

TEST_F(RenderWorld3DTest, InstancesReadAndWriteTheirWorld) {
    fixture.runLua("instance = world:add({mesh = mesh, materials = {material}, transform = m.compose({2, 0, 0})})");
    EXPECT_EQ(lua("return world.size .. ' ' .. tostring(instance.valid) .. ' ' .. tostring(world:contains(instance)) .. ' ' .. f(instance.transform:translation().x, instance.bounds.center.x)"), "1 true true 2.00 2.00");

    fixture.runLua("instance.tint = {r = 0, g = 1, b = 0, a = 1} instance.layers = 4 instance.stencil = 7 instance.visible = false instance.materials = {material, graphics3d.newMaterial()}");
    EXPECT_EQ(lua("return f(instance.tint.g) .. ' ' .. instance.layers .. ' ' .. instance.stencil .. ' ' .. tostring(instance.visible) .. ' ' .. #instance.materials .. ' ' .. tostring(instance.materials[1] == material)"), "1.00 4 7 false 2 true");
    EXPECT_EQ(lua("local plain = world:add({mesh = mesh, materials = {material}}) local marked = world:add({mesh = mesh, materials = {material}, stencil = 255}) local text = plain.stencil .. ' ' .. marked.stencil world:remove(plain) world:remove(marked) return text"), "0 255");
    EXPECT_NE(lua("instance.stencil = 256").find("out of range"), std::string::npos);
    EXPECT_EQ(lua("local seeded = world:add({mesh = mesh, materials = {material}, customData = m.vec4(0.25, 0, 0, 1)}) local text = f(seeded.customData.x, seeded.customData.w, instance.customData.x) world:remove(seeded) return text"), "0.25 1.00 0.00");
    EXPECT_EQ(lua("instance.customData = m.vec4(3, 2, 1, 0) return f(instance.customData.x, instance.customData.z)"), "3.00 1.00");
    EXPECT_NE(lua("instance.customData = m.vec4(0 / 0, 0, 0, 0)").find("The custom data of a mesh instance must hold finite numbers."), std::string::npos);

    // A float buffer holds the matrix of each instance by columns, so the translation sits at its 13th to 15th floats.
    fixture.runLua("second = world:add({mesh = mesh, materials = {material}}) buffer = collections.newFloatBuffer(32) for i = 0, 1 do for c = 0, 3 do buffer[i * 16 + c * 5 + 1] = 1 end buffer[i * 16 + 13] = 10 * (i + 1) end world:setTransforms(world:newInstanceList({instance, second}), buffer)");
    EXPECT_EQ(lua("return f(instance.transform:translation().x, second.transform:translation().x)"), "10.00 20.00");

    fixture.runLua("world:remove(instance)");
    EXPECT_EQ(lua("return world.size .. ' ' .. tostring(instance.valid) .. ' ' .. tostring(world:contains(instance))"), "1 false false");
}

// A channel that is not a number spreads over every pixel that blends with it, so each part of a world refuses such a color as it is set and keeps the one it had.
TEST_F(RenderWorld3DTest, RefusesColorsThatAreNotFiniteAndKeepsTheOnesBefore) {
    // clang-format off
    fixture.runLua(R"(
        local points = {{0, 0, 0}, {0, 1, 0}}
        parts = {
            {world:add({mesh = mesh, materials = {material}}), 'a mesh instance', {'tint'}},
            {world:addLines({points = points}), 'the lines of 3D', {'color'}},
            {world:addPoints({points = points}), 'the points of 3D', {'color'}},
            {world:addPointCloud({data = graphics3d.newPointCloudData({points = points})}), 'a point cloud', {'color'}},
            {world:addSprite({texture = require('haylen.graphics').newTexture(4, 4)}), 'a sprite of 3D', {'color'}},
            {world:addText({text = 'Harbor'}), 'a text of 3D', {'color'}},
            {world:addGuiPanel({}), 'a panel of the world', {'color', 'clearColor'}},
            {graphics3d.newXrHands(world), 'the hands of XR', {'color', 'activeColor'}},
            {graphics3d.newXrControllers(world), 'the controllers of XR', {'color', 'activeColor', 'beamColor'}},
        }
        broken = m.color(0 / 0, 1, 1, 1)
        function refuse()
            local wrong = {}
            for _, row in ipairs(parts) do
                for _, name in ipairs(row[3]) do
                    local before = row[1][name]
                    local ok, message = pcall(function() row[1][name] = broken end)
                    local expected = ('The "%s" of %s must be a color of finite numbers.'):format(name, row[2])
                    if ok or not tostring(message):find(expected, 1, true) or row[1][name] ~= before then
                        wrong[#wrong + 1] = row[2] .. ' ' .. name .. ' ' .. tostring(message)
                    end
                end
            end
            return table.concat(wrong, ', ')
        end
    )");
    // clang-format on
    EXPECT_EQ(lua("return refuse()"), "");
    EXPECT_NE(lua("world:addText({text = 'Harbor', style = {outlineColor = broken}})").find("The \"outlineColor\" of the style of a text of 3D must be a color of finite numbers."), std::string::npos);
    EXPECT_NE(lua("graphics3d.newAnchor(graphics3d.newCamera(), m.vec3(0, 0, 0), {leader = {color = broken}})").find("The \"leader.color\" of a 3D anchor must be a color of finite numbers."), std::string::npos);
    EXPECT_NE(lua("graphics3d.newLensFlares({elements = {{distance = 0, size = 0.2, color = broken}}})").find("The \"color\" of an element of lens flares must be a color of finite numbers."), std::string::npos);
    EXPECT_NE(lua("graphics3d.newGizmo({world = world}):addPointHandle({name = 'range', color = broken})").find("The \"color\" of a point handle of a gizmo must be a color of finite numbers."), std::string::npos);
}

// Seven floats of a position and a rotation place each instance, as 3D physics reads its bodies into a float buffer, so a frame hands every body over in two calls and allocates nothing.
TEST_F(RenderWorld3DTest, PlacesInstancesFromTheTransformsOfBodiesInFramesThatAllocateNothing) {
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        physics = physics3d.world(nodesWorld, {interpolate = true})
        bodies, meshes = physics:newBodyList(), world:newInstanceList()
        for index = 1, 100 do
            bodies[index] = physics:addBody({shape = physics3d.newBox({1, 1, 1}), position = {index, 2, 0}, rotation = m.fromAxisAngle(m.vec3(0, 1, 0), index)})
            meshes[index] = world:add({mesh = mesh, materials = {material}})
        end
        places = collections.newFloatBuffer(7 * 100)
        require('haylen.scene').push({update = function()
            physics:readTransforms(bodies, places, 1, {interpolated = true})
            world:writeTransforms(meshes, places)
        end})
    )");
    // clang-format on

    fixture.frames(10);
    EXPECT_EQ(lua("local parts = meshes[3].transform:decompose() return f(parts.translation.x, parts.translation.y, parts.rotation.y / math.sin(1.5), parts.scale.x)"), "3.00 2.00 1.00 1.00");
    const test::AllocationTracker tracker;
    fixture.frames(30);
    EXPECT_EQ(tracker.getTotal(), 0U);
    EXPECT_EQ(lua("world:writeTransforms(meshes, places, 1, {scale = 0.5}) local parts = meshes[3].transform:decompose() return f(parts.translation.x, parts.translation.y, parts.scale.x, parts.scale.y)"), "1.50 1.00 0.50 0.50");
}

TEST_F(RenderWorld3DTest, AnswersWithClearSentencesForWrongValues) {
    fixture.runLua("instance = world:add({mesh = mesh, materials = {material}}) otherWorld = nodes.newWorld() other = graphics3d.renderWorld(otherWorld) instances = world:newInstanceList({instance})");

    EXPECT_NE(lua("graphics3d.newMaterial({alphaCuttof = 1})").find("Unknown option \"alphaCuttof\"."), std::string::npos);
    EXPECT_NE(lua("material.alphaCutoff = -1").find("The alpha cutoff of a material must be a finite number of 0 or more."), std::string::npos);
    EXPECT_NE(lua("world:add({mesh = mesh})").find("A mesh instance needs at least one material."), std::string::npos);
    EXPECT_NE(lua("world:add({materials = {material}})").find("A mesh instance needs a mesh."), std::string::npos);
    EXPECT_NE(lua("world:add({mesh = mesh, materials = {material, mesh}})").find("The item 2 of \"materials\" is not a material."), std::string::npos);
    EXPECT_NE(lua("other:remove(instance)").find("This mesh instance belongs to another render world."), std::string::npos);
    EXPECT_NE(lua("world:setTransforms(instances, collections.newFloatBuffer(8))").find("Placing the mesh instances needs 16 floats for each one, 16 in all, and the buffer holds 8 from the first position."), std::string::npos);
    EXPECT_NE(lua("world:writeTransforms(instances, collections.newFloatBuffer(8), 3)").find("Placing the mesh instances needs 7 floats for each one, 7 in all, and the buffer holds 6 from the first position."), std::string::npos);
    EXPECT_NE(lua("world:writeTransforms(instances, collections.newFloatBuffer(7))").find("Placing mesh instances takes finite positions and rotations that are not zero."), std::string::npos);
    EXPECT_NE(lua("world:writeTransforms(instances, collections.newFloatBuffer(7), 1, {scale = 0})").find("The scale of placed mesh instances must be a finite number above 0."), std::string::npos);
    EXPECT_NE(lua("world:writeTransforms(instances, collections.newFloatBuffer(7), 1, {size = 2})").find("Unknown option \"size\"."), std::string::npos);
    EXPECT_NE(lua("world:setTransforms(other:newInstanceList(), collections.newFloatBuffer(16))").find("This list of mesh instances belongs to another render world."), std::string::npos);
    EXPECT_NE(lua("instances:add(other:add({mesh = mesh, materials = {material}}))").find("This mesh instance belongs to another render world."), std::string::npos);
    EXPECT_NE(lua("material.roughness = 2").find("The roughness of a material must lie from 0 to 1."), std::string::npos);
    EXPECT_NE(lua("material.emissiveStrength = -1").find("The emissive strength of a material must be a finite number of 0 or more."), std::string::npos);
    EXPECT_NE(lua("material.occlusionStrength = 2").find("The occlusion strength of a material must lie from 0 to 1."), std::string::npos);
    EXPECT_NE(lua("graphics3d.newMaterial({model = 'glitter'})").find("unknown value 'glitter'"), std::string::npos);
    EXPECT_NE(lua("world:addLight({kind = 'point'})").find("Unknown option \"kind\"."), std::string::npos);
    EXPECT_NE(lua("world:addLight({intensity = 0 / 0})").find("The intensity of a light must be a finite number."), std::string::npos);
    EXPECT_NE(lua("world:addLight({intensityUnit = 'lumens'})").find("Only a point, spot, rectangle or disk light takes its intensity in lumens"), std::string::npos);
    EXPECT_NE(lua("world:addLight({temperature = 100})").find("The temperature of a light must run from 1000 to 40000 kelvin."), std::string::npos);
    EXPECT_NE(lua("other:removeLight(world:addLight())").find("This light belongs to another render world."), std::string::npos);
    EXPECT_NE(lua("world:addLight({castsShadows = true, shadowCascades = 6})").find("The shadows of a light take from 1 to 4 cascades."), std::string::npos);
    EXPECT_NE(lua("world:addLight({type = 'spot', outerConeAngle = math.pi / 2, castsShadows = true})").find("The outer angle of a spot light that casts shadows must stay below a right angle"), std::string::npos);
    EXPECT_NE(lua("world:addLight({castsShadows = true, shadowBlur = 20})").find("The shadow blur of a light must run from 0 to 8 texels."), std::string::npos);
    EXPECT_NE(lua("world:addLight({castsShadows = true, shadowIntensity = 2})").find("The shadow intensity of a light must run from 0 to 1."), std::string::npos);
    EXPECT_NE(lua("world:addLight({shadowFilter = 'blurred'})").find("unknown value 'blurred'"), std::string::npos);
    EXPECT_NE(lua("world:addLight({shadowMethod = 'rays'})").find("unknown value 'rays'"), std::string::npos);
    EXPECT_NE(lua("light = world:addLight() light.range = 0").find("The range of a light must be a finite number of meters above 0."), std::string::npos);
    EXPECT_NE(lua("world:removeLight(light) return light.color").find("The light is not in this render world, since it was removed or belongs to another world."), std::string::npos);
    EXPECT_NE(lua("world:remove(instance) return instance.transform").find("The mesh instance is not in this render world, since it was removed or belongs to another world."), std::string::npos);
}

// A ray finds the nearest instance of a pickable mesh that its options reach with the copy of its batch, and a pickable mesh answers rays in its own space.
TEST_F(RenderWorld3DTest, CastsRaysAgainstPickableMeshes) {
    // clang-format off
    fixture.runLua(R"(
        pickable = graphics3d.newMesh({positions = {m.vec3(-1, -1, 0), m.vec3(1, -1, 0), m.vec3(0, 1, 0)}, indices = {1, 2, 3}, pickable = true})
        far = world:add({mesh = pickable, materials = {material}, transform = m.compose({0, 0, -4})})
        near = world:add({mesh = pickable, materials = {material}, transform = m.compose({0, 0, -2}), layers = 2})
        ray = m.ray3d(m.vec3(0, 0, 1), m.vec3(0, 0, -1))
    )");
    // clang-format on

    EXPECT_EQ(lua("local hit = world:raycast(ray) return tostring(hit.instance == near) .. ' ' .. f(hit.distance, hit.point.z) .. ' ' .. hit.triangle .. ' ' .. hit.copy .. ' ' .. tostring(hit.front)"), "true 3.00 -2.00 1 1 true");
    EXPECT_EQ(lua("return tostring(world:raycast(ray, {layers = 1}).instance == far)"), "true");
    EXPECT_EQ(lua("local hits = world:raycastAll(ray) return #hits .. ' ' .. tostring(hits[1].instance == near) .. ' ' .. tostring(hits[2].instance == far) .. ' ' .. f(hits[2].distance)"), "2 true true 5.00");
    EXPECT_EQ(lua("return #world:raycastAll(ray, {layers = 1}) .. ' ' .. #world:raycastAll(m.ray3d(m.vec3(9, 0, 1), m.vec3(0, 0, -1)))"), "1 0");
    EXPECT_EQ(lua("near.visible = false return tostring(world:raycast(ray).instance == far) .. ' ' .. tostring(world:raycast(ray, {hidden = true}).instance == near)"), "true true");
    EXPECT_EQ(lua("local hit = pickable:raycast(m.ray3d(m.vec3(0, 0, 2), m.vec3(0, 0, -1))) return f(hit.distance) .. ' ' .. tostring(pickable.pickable)"), "2.00 true");
    EXPECT_NE(lua("mesh:raycast(ray)").find("The mesh is not pickable."), std::string::npos);

    // clang-format off
    EXPECT_EQ(lua(R"(
        local copies = require('haylen.collections').newFloatBuffer(32)
        for copy = 0, 1 do
            for axis = 0, 3 do copies[copy * 16 + axis * 5 + 1] = 1 end
            copies[copy * 16 + 15] = 1 + copy * 2
        end
        world:setBatch(far, copies)
        local hit = world:raycast(ray, {layers = 1})
        return tostring(hit.instance == far) .. ' ' .. hit.copy .. ' ' .. f(hit.point.z)
    )"), "true 2 -1.00");
    // clang-format on
}

// The lists of the copies of a batch come as float buffers beside their matrices, and an instance takes a list of attributes for its surface shader.
TEST_F(RenderWorld3DTest, GivesEachCopyItsOwnDataAndVisibility) {
    // clang-format off
    fixture.runLua(R"(
        local collections = require('haylen.collections')
        instance = world:add({mesh = mesh, materials = {material}, attributes = {m.vec4(1, 2, 3, 4)}})
        copies = collections.newFloatBuffer(32)
        for copy = 0, 1 do
            for axis = 0, 3 do copies[copy * 16 + axis * 5 + 1] = 1 end
        end
        lists = {tints = collections.newFloatBuffer(8), customData = collections.newFloatBuffer(8), attributes = collections.newFloatBuffer(16), visible = collections.newFloatBuffer(2)}
        lists.visible[2] = 1
        short = collections.newFloatBuffer(3)
    )");
    // clang-format on

    EXPECT_EQ(lua("return #instance.attributes .. ' ' .. f(instance.attributes[1].y)"), "1 2.00");
    EXPECT_EQ(lua("instance.attributes = {m.vec4(), m.vec4(5, 0, 0, 0)} return #instance.attributes .. ' ' .. f(instance.attributes[2].x)"), "2 5.00");
    EXPECT_EQ(lua("world:setBatch(instance, copies, lists) return tostring(instance.batched) .. ' ' .. instance.batchSize"), "true 2");
    EXPECT_EQ(lua("instance.attributes = {} return #instance.attributes"), "0");
    EXPECT_NE(lua("world:setBatch(instance, copies, {tint = short})").find("Unknown option \"tint\"."), std::string::npos);
    EXPECT_NE(lua("world:setBatch(instance, copies, {visible = short})").find("A batch takes the visibility of every copy or of none, 3 against 2 copies."), std::string::npos);
    EXPECT_NE(lua("world:setBatch(instance, copies, {attributes = short})").find("An attribute of a copy takes 4 floats, and 3 floats are no whole number of attributes."), std::string::npos);
    EXPECT_NE(lua("local many = {} for place = 1, 9 do many[place] = m.vec4() end instance.attributes = many").find("A mesh instance takes at most 8 attributes, not 9."), std::string::npos);
}

TEST_F(RenderWorld3DTest, KeepsTheDrawDistancesAndTheBiasOfTheLevelsOfDetail) {
    fixture.runLua("instance = world:add({mesh = mesh, materials = {material}, minDistance = 1, maxDistance = 50, lodBias = 2})");

    EXPECT_EQ(lua("return f(instance.minDistance, instance.maxDistance, instance.lodBias) .. ' ' .. instance.lodLevel"), "1.00 50.00 2.00 0");
    EXPECT_EQ(lua("instance.maxDistance = math.huge return tostring(instance.maxDistance == math.huge)"), "true");
    EXPECT_NE(lua("instance.lodBias = 0").find("bias"), std::string::npos);
    EXPECT_EQ(lua("instance.sortPoint = m.vec3(1, 2, 3) local y = instance.sortPoint.y instance.sortPoint = nil return f(y) .. ' ' .. tostring(instance.sortPoint)"), "2.00 nil");
}

// A mesh takes the skin weights of the character and morph targets as options, and its instance takes the palette of a pose of the skin, the rows of a palette from a float buffer and the weights of its targets.
TEST_F(RenderWorld3DTest, BendsAndMorphsTheInstancesOfSkinnedMeshes) {
    // clang-format off
    fixture.runLua(R"(
        animation3d = require('haylen.animation3d')
        gltf = require('haylen.gltf')
        document = gltf.read('character.glb')
        skeleton = animation3d.skeletonFromGltf(document, document.skins[1])
        skin = animation3d.skinFromGltf(document, document.skins[1], skeleton)
        wave = animation3d.clipFromGltf(document, document.animations[1])
        weights = animation3d.skinWeightsFromGltf(document, document.meshes[1], skin, {influences = 8})
        targets = animation3d.newMorphTargets(16, {{name = 'lift', vertices = {1, 2}, positions = {0, 1, 0, 0, 2, 0}}})
        local source = document:readAccessor(document.meshes[1].primitives[1].attributes.POSITION)
        local positions = {}
        for vertex = 1, 16 do
            positions[vertex] = m.vec3(source[vertex * 3 - 2], source[vertex * 3 - 1], source[vertex * 3])
        end
        figure = graphics3d.newMesh({positions = positions, indices = {1, 2, 3}, skinWeights = weights, morphTargets = targets})
        instance = world:add({mesh = figure, materials = {material}})
        pose = animation3d.newPose(skeleton)
    )");
    // clang-format on
    EXPECT_EQ(lua("return figure.jointCount .. ' ' .. figure.influenceCount .. ' ' .. figure.morphTargetCount .. ' ' .. mesh.jointCount .. ' ' .. #instance.morphWeights"), "3 8 1 0 1");

    // The palette of the instance is the palette of the pose, as the skin writes it.
    fixture.runLua("pose:sample(wave, 0.5) pose:computeModelMatrices() instance:setPose(skin, pose) expected = collections.newFloatBuffer(36) skin:palette(pose, expected) read = collections.newFloatBuffer(37) instance:readPalette(read, 2)");
    EXPECT_EQ(lua("for index = 1, 36 do if read[index + 1] ~= expected[index] then return 'differs at ' .. index end end return 'same'"), "same");

    fixture.runLua("read[2 + 3] = 4 instance:setPalette(read, 2) instance:readPalette(expected)");
    EXPECT_EQ(lua("return f(expected[4])"), "4.00");

    fixture.runLua("instance.morphWeights = {0.5} lifted = f(instance.morphWeights[1]) instance:writeMorphWeights(collections.newFloatBuffer(3, 0.25), 3)");
    EXPECT_EQ(lua("return lifted .. ' ' .. f(instance.morphWeights[1])"), "0.50 0.25");

    // An instance bends by dual quaternions as an option and as a property, and a pose bends it alike.
    fixture.runLua("bent = world:add({mesh = figure, materials = {material}, dualQuaternions = true}) bent:setPose(skin, pose) instance.dualQuaternions = true");
    EXPECT_EQ(lua("return tostring(bent.dualQuaternions) .. ' ' .. tostring(instance.dualQuaternions)"), "true true");

    fixture.runLua("plain = world:add({mesh = mesh, materials = {material}})");
    EXPECT_NE(lua("plain:setPalette(read)").find("The mesh of the instance has no skin, so it takes no palette."), std::string::npos);
    EXPECT_NE(lua("plain.morphWeights = {1}").find("The mesh of the instance has no morph targets, so it takes no morph weights."), std::string::npos);
    EXPECT_NE(lua("instance:readPalette(collections.newFloatBuffer(40), 10)").find("The rows of the palette of the mesh instance take 36 values, while the buffer holds 31 from its first one."), std::string::npos);
    EXPECT_NE(lua("instance.morphWeights = {0.5, 1}").find("The mesh of the instance takes one morph weight for each of its 1 targets, while 2 were given."), std::string::npos);
    EXPECT_NE(lua("instance.morphWeights = {'a'}").find("The item 1 of \"morphWeights\""), std::string::npos);
    EXPECT_NE(lua("graphics3d.newMesh({positions = {m.vec3(0, 0, 0), m.vec3(1, 0, 0), m.vec3(0, 1, 0)}, skinWeights = skin})").find("The option \"skinWeights\" must be skin weights of \"haylen.animation3d\"."), std::string::npos);
}

// An outline is `true` for the outline of the defaults, a table of its color, width, hidden opacity, hidden color, glow and pulse, or `false` or nil for none, as an option of `world:add` and as a property.
TEST_F(RenderWorld3DTest, TakesAnOutlineAsAnOptionAndAProperty) {
    fixture.runLua("instance = world:add({mesh = mesh, materials = {material}, outline = true})");
    EXPECT_EQ(lua("local outline = instance.outline return f(outline.color.r, outline.color.a, outline.width, outline.hiddenOpacity)"), "1.00 1.00 2.00 0.35");

    fixture.runLua("instance.outline = {color = {r = 1, g = 0.5, b = 0, a = 1}, width = 4, hiddenOpacity = 0}");
    EXPECT_EQ(lua("local outline = instance.outline return f(outline.color.g, outline.width, outline.hiddenOpacity)"), "0.50 4.00 0.00");
    EXPECT_EQ(lua("return tostring(instance.outline.hiddenColor) .. ' ' .. f(instance.outline.glow, instance.outline.pulse)"), "nil 0.00 0.00");
    fixture.runLua("instance.outline = {hiddenColor = {r = 1, g = 0.25, b = 0, a = 1}, glow = 10, pulse = 0.5}");
    EXPECT_EQ(lua("local outline = instance.outline return f(outline.hiddenColor.g, outline.glow, outline.pulse)"), "0.25 10.00 0.50");
    EXPECT_EQ(lua("instance.outline = false return tostring(instance.outline)"), "nil");
    EXPECT_EQ(lua("return tostring(world:add({mesh = mesh, materials = {material}}).outline)"), "nil");

    EXPECT_NE(lua("instance.outline = {width = 0}").find("The width of the outline of a mesh instance must be a number of points above 0 and at most 32."), std::string::npos);
    EXPECT_NE(lua("instance.outline = {glow = 49}").find("The glow of the outline of a mesh instance must be a number of points from 0 to 48."), std::string::npos);
    EXPECT_NE(lua("instance.outline = {pulse = 4}").find("The pulse of the outline of a mesh instance must be from 0 to 3 times a second."), std::string::npos);
    EXPECT_NE(lua("instance.outline = {thickness = 2}").find("Unknown option \"thickness\"."), std::string::npos);
    EXPECT_NE(lua("instance.outline = 2").find("outline"), std::string::npos);
    EXPECT_EQ(lua("return tostring(instance.outline)"), "nil");
}

// The `mesh3d` component of a 3D node shows its mesh in the render world of the world of its tree from the next frame and follows its node, until the world is destroyed with its nodes.
TEST_F(RenderWorld3DTest, NodesShowTheirMeshesInTheWorldOfTheirTree) {
    // clang-format off
    fixture.runLua(R"(
        nodes3d = require('haylen.nodes3d')
        tree = nodes3d.tree(nodesWorld)
        crate = tree:add({position = m.vec3(0, 1, 0)})
        graphics3d.setMesh(crate:addComponent('mesh3d', {castsShadows = false}), mesh, {material})
    )");
    // clang-format on
    EXPECT_EQ(lua("return world.size"), "0");

    fixture.frames(1);
    fixture.runLua("crate.position = m.vec3(4, 1, 0)");
    fixture.frames(1);
    EXPECT_EQ(lua("return world.size"), "1");
    EXPECT_NE(lua("graphics3d.setMesh(crate:component('mesh3d'), mesh, {})").find("A mesh component needs at least one material"), std::string::npos);
    EXPECT_NE(lua("graphics3d.setMesh(tree:add({}):addComponent('mesh3d'), material, {material})").find("haylen.Mesh3D"), std::string::npos);

    EXPECT_EQ(lua("tree:shiftOrigin({64, 0, 0}) return world.origin.x"), "64.0");
    fixture.runLua("nodesWorld:destroy()");
    fixture.frames(1);
    EXPECT_EQ(lua("return world.size"), "0");
}

} // namespace haylen::lua::graphics3d
