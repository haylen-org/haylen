#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/assets/Manager.hpp"
#include "haylen/assets/Source.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Json.hpp"
#include "support/FakeAssetSource.hpp"
#include "support/GiveUpCheck.hpp"
#include "support/GltfFiles.hpp"
#include "support/LuaFixture.hpp"
#include "support/TestFiles.hpp"

namespace haylen::lua::gltf {

class Gltf3DTest : public ::testing::Test {
  protected:
    [[nodiscard]] static std::map<std::string, std::string> files() {
        return test::GltfFiles::getPackageFiles();
    }
};

// A document crosses into Lua as one graph of tables, whose references are the tables themselves and whose objects name their place in the file from zero.
TEST_F(Gltf3DTest, ReadsADocumentAsAGraphOfTables) {
    test::LuaFixture fixture(files());
    fixture.runLua("gltf = require('haylen.gltf') document = gltf.read('cube.glb')");
    EXPECT_EQ(fixture.lua("return document.file .. ' ' .. document.asset.version .. ' ' .. document.asset.copyright"), "cube.glb 2.0 Made for the tests of Haylen.");
    EXPECT_EQ(fixture.lua("return tostring(document.scene == document.scenes[1]) .. ' ' .. document.scene.nodes[1].name .. ' ' .. tostring(document.nodes[1].mesh == document.meshes[1])"), "true Cube true");
    EXPECT_EQ(fixture.lua("local primitive = document.meshes[1].primitives[1] return primitive.material.name .. ' ' .. primitive.mode .. ' ' .. primitive.indices.count .. ' ' .. primitive.indices.componentType .. ' ' .. primitive.attributes.POSITION.type"), "Checker triangles 36 unsignedShort vec3");
    EXPECT_EQ(fixture.lua("local texture = document.materials[1].baseColorTexture return texture.texCoord .. ' ' .. texture.texture.source.mimeType .. ' ' .. texture.texture.sampler.minFilter .. ' ' .. texture.texture.sampler.wrapS"), "0 image/png linearMipmapLinear repeat");
    EXPECT_EQ(fixture.lua("return document.nodes[1].index .. ' ' .. document.accessors[5].index .. ' ' .. tostring(document.nodes[1].extras.spin) .. ' ' .. document.buffers[1].storage .. ' ' .. document.materials[1].alphaMode"), "0 4 true glb opaque");
    EXPECT_EQ(fixture.lua("return tostring(document.nodes[1].translation) .. ' ' .. tostring(document.nodes[1].matrix)"), "Vec3(0.0, 0.0, 0.0) nil");
    EXPECT_NE(fixture.lua("document.nodes = {}").find("has no writable property \"nodes\""), std::string::npos);
}

// A buffer view that a stream of meshoptimizer fills keeps its stream in `compression`, its fallback buffer holds decoded bytes, and a primitive of Draco keeps the buffer view of its data and the id of each attribute in `draco`.
TEST_F(Gltf3DTest, ReadsTheCompressionOfBufferViewsAndPrimitives) {
    test::LuaFixture fixture(files());
    fixture.runLua("gltf = require('haylen.gltf') meshopt = gltf.read('mesh-meshopt.glb') draco = gltf.read('mesh-draco.glb')");
    EXPECT_EQ(fixture.lua("local compression = meshopt.bufferViews[2].compression return compression.extension .. ' ' .. compression.mode .. ' ' .. compression.filter .. ' ' .. compression.count .. ' ' .. tostring(compression.buffer == meshopt.buffers[1])"), "EXT_meshopt_compression attributes octahedral 24 true");
    EXPECT_EQ(fixture.lua("return meshopt.buffers[2].storage .. ' ' .. tostring(meshopt.bufferViews[4].compression.mode)"), "decoded triangles");
    EXPECT_EQ(fixture.lua("local primitive = draco.meshes[1].primitives[1] return primitive.draco.attributes.POSITION .. ' ' .. primitive.draco.attributes.NORMAL .. ' ' .. tostring(primitive.draco.bufferView == draco.bufferViews[1]) .. ' ' .. draco.buffers[#draco.buffers].storage"), "0 2 true decoded");
}

// The variants of the materials of a document are their names, each primitive maps them to its materials in `variantMaterials`, and the retroreflection of a material keeps its factor and its texture.
TEST_F(Gltf3DTest, ReadsTheVariantsAndTheRetroreflectionOfMaterials) {
    test::LuaFixture fixture(files());
    fixture.runLua("gltf = require('haylen.gltf') box = gltf.read('material-variants.glb') sign = gltf.read('retroreflection.glb')");
    EXPECT_EQ(fixture.lua("local mapping = box.meshes[1].primitives[1].variantMaterials[2] return table.concat(box.variants, ' ') .. ' ' .. mapping.name .. ' ' .. mapping.variants[1] .. ' ' .. mapping.material.name"), "Red Blue Green Painted green Green Green");
    EXPECT_EQ(fixture.lua("local layer = sign.materials[1].retroreflection return string.format('%.1f', layer.factor) .. ' ' .. tostring(layer.texture.texture == sign.textures[1])"), "0.8 true");
}

// The flags of the nodes of the extensions of visibility, selectability and hoverability are booleans, and the packets of metadata are tables.
TEST_F(Gltf3DTest, ReadsTheFlagsOfNodesAndThePacketsOfMetadata) {
    test::LuaFixture fixture(files());
    fixture.runLua("gltf = require('haylen.gltf') boxes = gltf.read('node-metadata.glb')");
    EXPECT_EQ(fixture.lua("local nodes = boxes.nodes return tostring(nodes[1].visible) .. ' ' .. tostring(nodes[2].visible) .. ' ' .. tostring(nodes[3].selectable) .. ' ' .. tostring(nodes[3].hoverable)"), "true false false false");
    EXPECT_EQ(fixture.lua("return #boxes.xmpPackets .. ' ' .. boxes.xmpPackets[2]['dc:title'] .. ' ' .. boxes.asset.extensions.KHR_xmp_json_ld.packet"), "2 Locked box 0");
}

// The copies of a node of `EXT_mesh_gpu_instancing` list their attributes by name with their accessor tables.
TEST_F(Gltf3DTest, ReadsTheCopiesOfANode) {
    test::LuaFixture fixture(files());
    fixture.runLua("gltf = require('haylen.gltf') fence = gltf.read('instancing.glb').nodes[1]");
    EXPECT_EQ(fixture.lua("local copies = fence.instanceAttributes return copies.TRANSLATION.count .. ' ' .. copies.ROTATION.componentType .. ' ' .. copies._ID.type .. ' ' .. tostring(next(gltf.read('instancing.glb').nodes[2].instanceAttributes))"), "3 short scalar nil");
}

// The levels of `MSFT_lod` are the lower nodes and materials themselves, with the shares of the screen of the node.
TEST_F(Gltf3DTest, ReadsTheLevelsOfDetailOfANodeAndAMaterial) {
    test::LuaFixture fixture(files());
    fixture.runLua("gltf = require('haylen.gltf') rock = gltf.read('lod.glb')");
    EXPECT_EQ(fixture.lua("local node = rock.nodes[1] return #node.lods .. ' ' .. node.lods[2].name .. ' ' .. string.format('%.2f', node.lodCoverages[2]) .. ' ' .. rock.materials[1].lods[1].name .. ' ' .. #rock.nodes[2].lods"), "2 Rock low 0.04 Coarse 0");
}

// The manifold of `EXT_mesh_manifold` is a primitive over the positions of the mesh with the accessors of its merges, and nil for a mesh without one.
TEST_F(Gltf3DTest, ReadsTheManifoldOfAMesh) {
    test::LuaFixture fixture(files());
    fixture.runLua("gltf = require('haylen.gltf') block = gltf.read('manifold.glb')");
    EXPECT_EQ(fixture.lua("local manifold = block.meshes[1].manifold return manifold.primitive.mode .. ' ' .. manifold.primitive.indices.count .. ' ' .. manifold.mergeValues.count .. ' ' .. tostring(manifold.primitive.material) .. ' ' .. tostring(gltf.read('cube.glb').meshes[1].manifold)"), "triangles 36 24 nil nil");
}

// The image-based lights of `EXT_lights_image_based` list their harmonics and their faces by level, and a scene names its light.
TEST_F(Gltf3DTest, ReadsTheImageLightOfAScene) {
    test::LuaFixture fixture(files());
    fixture.runLua("gltf = require('haylen.gltf') studio = gltf.read('image-light.glb')");
    EXPECT_EQ(fixture.lua("local light = studio.scenes[1].imageLight return light.name .. ' ' .. light.intensity .. ' ' .. #light.irradianceCoefficients .. ' ' .. light.specularImageSize .. ' ' .. #light.specularImages .. ' ' .. light.specularImages[2][1].index .. ' ' .. tostring(gltf.read('cube.glb').scenes[1].imageLight)"), "Studio 2.0 9 16 2 6 nil");
}

// The light profiles of `EXT_lights_ies` give their storage and their text, which `lighting3d.newLightProfile` reads, and a node names its profile with the multiplier and the color of its light.
TEST_F(Gltf3DTest, ReadsTheLightProfilesOfNodes) {
    test::LuaFixture fixture(files());
    fixture.runLua("gltf = require('haylen.gltf') lighting3d = require('haylen.lighting3d') lamps = gltf.read('light-profile.glb')");
    EXPECT_EQ(fixture.lua("local desk = lamps.nodes[1].profileLight return desk.profile.name .. ' ' .. desk.profile.storage .. ' ' .. desk.multiplier .. ' ' .. desk.color.y .. ' ' .. lamps.lightProfiles[2].storage .. ' ' .. tostring(lamps.nodes[2].light.name)"), "Desk bufferView 2.0 0.5 dataUri Fill");
    EXPECT_EQ(fixture.lua("local profile = lamps.lightProfiles[2] return lighting3d.newLightProfile(lamps:readLightProfile(profile), profile.name).peakIntensity"), "400.0");
}

// The doubles of `KHR_accessor_float64` name their component type and read with every digit, while a float buffer rounds them.
TEST_F(Gltf3DTest, ReadsTheDoublesOfItsAccessors) {
    test::LuaFixture fixture(files());
    fixture.runLua("gltf = require('haylen.gltf') far = gltf.read('float64.glb') positions = far.meshes[1].primitives[1].attributes.POSITION");
    EXPECT_EQ(fixture.lua("local exact = far:readDoubles(positions) return positions.componentType .. ' ' .. #exact .. ' ' .. string.format('%.3f', exact[1])"), "double 9 6378137.125");
    EXPECT_EQ(fixture.lua("return string.format('%.3f', far:readAccessor(positions)[1])"), "6378137.000");
}

// The accessors of a document read into float buffers and sequences of integers, and its images decode on the frame thread and on the task pool.
TEST_F(Gltf3DTest, ReadsAccessorsAndDecodesImages) {
    test::LuaFixture fixture(files());
    fixture.runLua("gltf = require('haylen.gltf') async = require('async') document = gltf.read('cube.glb') primitive = document.meshes[1].primitives[1]");
    EXPECT_EQ(fixture.lua("local positions = document:readAccessor(primitive.attributes.POSITION) return #positions .. ' ' .. positions[1]"), "72 0.5");
    EXPECT_EQ(fixture.lua("local indices = document:readUnsigned(primitive.indices) return #indices .. ' ' .. indices[1] .. ' ' .. indices[3]"), "36 0 2");
    EXPECT_EQ(fixture.lua("local image = document:decodeImage(document.images[1], {maxSize = 64}) return image.width .. ' ' .. image:pixel(0, 0):toHex()"), "16 #FFE67828");
    // clang-format off
    fixture.runLua(R"(
        async.spawn(function()
            done = document:decodeImageAsync(document.images[1]):await().height
        end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return tostring(done)") != "nil"; }));
    EXPECT_EQ(fixture.lua("return done"), "16");
    EXPECT_NE(fixture.lua("document:readUnsigned(primitive.attributes.POSITION)").find("unsigned integers that are not normalized"), std::string::npos);
    EXPECT_NE(fixture.lua("document:readAccessor({index = 0})").find("The argument 2 is not a table of the list \"accessors\" of this document."), std::string::npos);
    EXPECT_NE(fixture.lua("document:readAccessor(gltf.read('cube.glb').accessors[1])").find("is not a table of the list \"accessors\""), std::string::npos);
    EXPECT_NE(fixture.lua("document:decodeImage(document.images[1], {maxSize = 8})").find("image 0 of cube.glb"), std::string::npos);
}

// Skins, animations with the pointers of their channels, morph targets, cameras and lights cross with their references, their enums as names and their optional values as nil.
TEST_F(Gltf3DTest, ReadsSkinsAnimationsMorphsCamerasAndLights) {
    test::LuaFixture fixture(files());
    fixture.runLua("gltf = require('haylen.gltf') character = gltf.read('character.glb') morph = gltf.read('morph.glb') cameras = gltf.read('camera-light.gltf')");
    EXPECT_EQ(fixture.lua("local skin = character.skins[1] return #skin.joints .. ' ' .. skin.joints[1].name .. ' ' .. skin.skeleton.name .. ' ' .. skin.inverseBindMatrices.type .. ' ' .. skin.joints[1].parent.name"), "3 Hip Skeleton mat4 Skeleton");
    EXPECT_EQ(fixture.lua("local animation = character.animations[1] local channel = animation.channels[3] return animation.name .. ' ' .. animation.duration .. ' ' .. channel.path .. ' ' .. channel.node.name .. ' ' .. channel.sampler.interpolation .. ' ' .. tostring(channel.sampler == animation.samplers[3])"), "Wave 1.0 scale Head cubicSpline true");
    EXPECT_EQ(fixture.lua("local mesh = morph.meshes[1] return #mesh.primitives[1].targets .. ' ' .. mesh.weights[2] .. ' ' .. morph.nodes[1].weights[2] .. ' ' .. tostring(mesh.primitives[1].targets[1].POSITION.sparse.count)"), "2 0.5 0.75 1");
    EXPECT_EQ(fixture.lua("return cameras.cameras[1].type .. ' ' .. cameras.cameras[1].perspective.zfar .. ' ' .. tostring(cameras.cameras[2].perspective.zfar) .. ' ' .. cameras.cameras[3].orthographic.xmag .. ' ' .. cameras.extensionsUsed[1] .. ' ' .. #cameras.lights"), "perspective 100.0 nil 4.0 KHR_lights_punctual 3");
    EXPECT_EQ(fixture.lua("local channel = gltf.read('animation-pointer.glb').animations[1].channels[3] return channel.path .. ' ' .. channel.pointer .. ' ' .. tostring(channel.node)"), "pointer /extensions/KHR_lights_punctual/lights/0/intensity nil");
    EXPECT_EQ(fixture.lua("local target = gltf.parsePointer('/materials/2/pbrMetallicRoughness/baseColorTexture/extensions/KHR_texture_transform/offset') local light = gltf.parsePointer('/extensions/KHR_lights_punctual/lights/1/spot/outerConeAngle') return target.object .. ' ' .. target.index .. ' ' .. target.property .. ' ' .. target.texture .. ' ' .. light.property .. ' ' .. tostring(light.texture) .. ' ' .. tostring(gltf.parsePointer('/materials/0/extensions/VENDOR_glow/factor'))"), "material 2 textureOffset baseColor spotOuterConeAngle nil nil");
    EXPECT_EQ(fixture.lua("local spot = cameras.nodes[5].light return string.format('%s %s %.1f %.1f %s %.1f %s', spot.name, spot.type, spot.intensity, spot.spot.outerConeAngle, tostring(spot.range), cameras.nodes[4].light.range, tostring(cameras.nodes[1].light))"), "Beam spot 40.0 0.6 nil 12.0 nil");
}

// A file that breaks a rule reaches Lua with the sentence that names the file, and a synchronous read never waits for a file that is not on the device.
TEST_F(Gltf3DTest, RaisesTheSentencesOfTheReader) {
    test::LuaFixture fixture(files());
    fixture.runLua("gltf = require('haylen.gltf')");
    EXPECT_NE(fixture.lua("gltf.read('invalid/uri-network.gltf')").find("The glTF file \"invalid/uri-network.gltf\" names the URI \"https://example.com/cube.bin\" of buffer 0, which is an address and not a file of the package."), std::string::npos);
    EXPECT_NE(fixture.lua("gltf.read('missing.glb')").find("The glTF file \"missing.glb\" is not in the content folder of the package."), std::string::npos);
    EXPECT_NE(fixture.lua("gltf.read('../cube.glb')").find("must stay inside its root folder"), std::string::npos);

    haylen::assets::Manager& assets = fixture.engine().getAssets();
    // clang-format off
    const haylen::core::Connection source = assets.addSource(std::make_shared<test::FakeAssetSource>(
        [](std::string_view path) { return path != "cube/cube.bin"; },
        [](std::vector<std::string>, haylen::assets::Source::Progress, haylen::assets::Source::Completion) {}), {});
    // clang-format on
    EXPECT_NE(fixture.lua("gltf.read('cube/cube.gltf')").find("The asset \"cube/cube.bin\" is not on the device yet"), std::string::npos);
}

// Bytes that the app holds read as a document named by the name the app gives them, within the limits it gives, at once and on the task pool, while a file beside them is refused.
TEST_F(Gltf3DTest, ReadsBytesInMemoryWithinTheirLimits) {
    test::LuaFixture fixture(files());
    fixture.runLua("gltf = require('haylen.gltf') async = require('async') bytes = require('haylen.assets').bytes('cube.glb')");
    EXPECT_EQ(fixture.lua("local document = gltf.decode('downloads/cube.glb', bytes) return document.file .. ' ' .. document.scene.nodes[1].name"), "downloads/cube.glb Cube");
    EXPECT_NE(fixture.lua("gltf.decode('downloads/cube.glb', bytes, {maxBufferBytes = 16})").find("holds too many bytes in its buffers, past the limit \"maxBufferBytes\" of 16"), std::string::npos);
    EXPECT_NE(fixture.lua("gltf.decode('downloads/cube.glb', bytes, {maxValueBytes = 16})").find("past the limit \"maxValueBytes\" of 16. Split the model into smaller files, or raise \"maxValueBytes\" in the limits that it reads with."), std::string::npos);
    EXPECT_NE(fixture.lua("gltf.decode('downloads/cube.gltf', require('haylen.assets').bytes('cube/cube.gltf'))").find("while bytes in memory read no file beside them"), std::string::npos);
    EXPECT_NE(fixture.lua("gltf.decode('downloads/cube.glb', bytes, {maxFiles = 2})").find("Unknown option \"maxFiles\"."), std::string::npos);
    // clang-format off
    fixture.runLua(R"(
        async.spawn(function()
            done = gltf.decodeAsync('downloads/cube.glb', bytes):await().meshes[1].primitives[1].indices.count
        end)
        async.spawn(function()
            local _, message = gltf.decodeAsync('downloads/cube.glb', bytes, {maxBufferBytes = 16}):await()
            refused = message
        end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return tostring(done ~= nil and refused ~= nil)") == "true"; }));
    EXPECT_EQ(fixture.lua("return done"), "36");
    EXPECT_NE(fixture.lua("return refused").find("holds too many bytes in its buffers, past the limit \"maxBufferBytes\" of 16"), std::string::npos);
}

// A texture gives its fallback as its source and the image that it shows, the one of its extension, as its image.
TEST_F(Gltf3DTest, TellsTheImageThatATextureShows) {
    test::LuaFixture fixture(files());
    fixture.runLua("gltf = require('haylen.gltf') plain = gltf.read('cube/cube.gltf').textures[1] webp = gltf.read('texture-webp.glb').textures[1]");
    EXPECT_EQ(fixture.lua("return tostring(plain.image == plain.source) .. ' ' .. webp.source.mimeType .. ' ' .. webp.image.mimeType"), "true image/png image/webp");
}

// A document that lies in several files writes as one GLB file, as bytes and into the user storage, at once and in the background, and the file reads as the same document.
TEST_F(Gltf3DTest, WritesADocumentAsOneFile) {
    test::LuaFixture fixture(files());
    fixture.runLua("gltf = require('haylen.gltf') async = require('async') storage = require('haylen.storage') document = gltf.read('cube/cube.gltf')");
    EXPECT_EQ(fixture.lua("local copy = gltf.decode('cube.glb', gltf.encode(document)) return copy.buffers[1].storage .. ' ' .. copy.images[1].storage .. ' ' .. copy.images[1].name .. ' ' .. copy.meshes[1].primitives[1].indices.count"), "glb bufferView Checker 36");
    // clang-format off
    fixture.runLua(R"(
        gltf.write(document, 'models/now.glb')
        async.spawn(function()
            local written = gltf.writeAsync(document, 'models/later.glb'):await()
            local bytes = gltf.encodeAsync(document):await()
            local _, message = gltf.writeAsync(document, '../outside.glb'):await()
            outside = message
            same = written == true and bytes == storage.readText('models/later.glb') and bytes == storage.readText('models/now.glb')
        end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return tostring(same ~= nil)") == "true"; }));
    EXPECT_EQ(fixture.lua("return tostring(same)"), "true");
    EXPECT_NE(fixture.lua("return tostring(outside)"), "nil");
}

// An asynchronous read brings the file and then the files beside it onto the device before it reads them, and a failure rejects its promise with its sentence.
TEST_F(Gltf3DTest, ReadsAsynchronouslyAfterTheFilesComeOntoTheDevice) {
    test::LuaFixture fixture(files());
    haylen::assets::Manager& assets = fixture.engine().getAssets();
    std::vector<std::string> delivered;
    std::vector<std::vector<std::string>> requests;
    haylen::core::JobSystem& jobs = fixture.engine().getJobs();
    // clang-format off
    const haylen::core::Connection source = assets.addSource(std::make_shared<test::FakeAssetSource>(
        [&delivered](std::string_view path) { return std::ranges::find(delivered, path) != delivered.end(); },
        [&delivered, &requests, &jobs](std::vector<std::string> paths, haylen::assets::Source::Progress, haylen::assets::Source::Completion done) {
            requests.push_back(paths);
            delivered.insert(delivered.end(), paths.begin(), paths.end());
            jobs.postToFrame([done = std::move(done)] { done({}); });
        }), {});
    fixture.runLua(R"(
        gltf = require('haylen.gltf')
        async = require('async')
        async.spawn(function()
            local document = gltf.readAsync('cube/cube.gltf'):await()
            done = document.images[1].path .. ' ' .. document.buffers[1].uri
        end)
        async.spawn(function()
            local _, failure = gltf.readAsync('invalid/accessor-outside-buffer.gltf'):await()
            refused = failure
        end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return tostring(done ~= nil and refused ~= nil)") == "true" || fixture.engine().getError() != nullptr; }));
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    EXPECT_EQ(fixture.lua("return done"), "textures/checker-board.png cube.bin");
    EXPECT_NE(fixture.lua("return refused").find("accessor 0 reads past the end of buffer view 1"), std::string::npos);
    ASSERT_EQ(requests.size(), 3U);
    EXPECT_EQ(requests[0], (std::vector<std::string>{"cube/cube.gltf"}));
    EXPECT_EQ(requests[2], (std::vector<std::string>{"cube/cube.bin", "textures/checker-board.png"}));
}

// A file that requires an extension that the app adds reads with that extension as a table, until the owner of the extension ends.
TEST_F(Gltf3DTest, ReadsFilesThatRequireAnAddedExtension) {
    std::map<std::string, std::string> package = files();
    test::GltfFiles::File file = test::GltfFiles::triangle();
    file.document["extensionsUsed"] = {"VENDOR_thing"};
    file.document["extensionsRequired"] = {"VENDOR_thing"};
    file.document["nodes"][0]["extensions"] = {{"VENDOR_thing", {{"speed", 3}}}};
    package["content/vendor.glb"] = test::TestFiles::toText(test::GltfFiles::glb(file));
    test::LuaFixture fixture(package);
    fixture.runLua("gltf = require('haylen.gltf') async = require('async') owner = {}");
    EXPECT_NE(fixture.lua("gltf.read('vendor.glb')").find("requires the extension \"VENDOR_thing\", which Haylen does not support"), std::string::npos);

    fixture.runLua("connection = gltf.addExtension('VENDOR_thing', {owner = owner})");
    EXPECT_EQ(fixture.lua("return gltf.read('vendor.glb').nodes[1].extensions.VENDOR_thing.speed"), "3");
    // clang-format off
    fixture.runLua(R"(
        async.spawn(function()
            done = gltf.readAsync('vendor.glb'):await().nodes[1].extensions.VENDOR_thing.speed
        end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return tostring(done)") != "nil" || fixture.engine().getError() != nullptr; }));
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    EXPECT_EQ(fixture.lua("return done"), "3");

    fixture.runLua("owner = nil collectgarbage() collectgarbage()");
    EXPECT_EQ(fixture.lua("return tostring(connection.connected)"), "false");
    EXPECT_NE(fixture.lua("gltf.read('vendor.glb')").find("which Haylen does not support"), std::string::npos);
    EXPECT_NE(fixture.lua("gltf.addExtension('KHR_physics_rigid_bodies')").find("Haylen already reads the glTF extension \"KHR_physics_rigid_bodies\", so it needs no adding."), std::string::npos);
    EXPECT_NE(fixture.lua("gltf.addExtension('VENDOR_thing', {owners = {}})").find("Unknown option \"owners\"."), std::string::npos);
}

// The reader of an extension runs after every read for each object that carries the extension, in the order of the document and its lists, and what it returns takes the place of the data.
TEST_F(Gltf3DTest, ReadsTheDataOfAnExtensionWithItsReader) {
    std::map<std::string, std::string> package = files();
    test::GltfFiles::File file = test::GltfFiles::triangle();
    file.document["extensionsUsed"] = {"VENDOR_wind"};
    file.document["extensions"] = {{"VENDOR_wind", {{"strength", 1}}}};
    file.document["meshes"][0]["primitives"][0]["extensions"] = {{"VENDOR_wind", {{"strength", 2}}}};
    file.document["nodes"][0]["name"] = "Sail";
    file.document["nodes"][0]["extensions"] = {{"VENDOR_wind", {{"strength", 3}}}};
    package["content/wind.glb"] = test::TestFiles::toText(test::GltfFiles::glb(file));
    test::LuaFixture fixture(package);
    // clang-format off
    fixture.runLua(R"(
        gltf = require('haylen.gltf')
        async = require('async')
        owner = {}
        seen = {}
        connection = gltf.addExtension('VENDOR_wind', {owner = owner, read = function(data, object, document)
            local label = object == document and 'document' or object.name or 'primitive'
            seen[#seen + 1] = label .. ':' .. data.strength
            if data.strength > 1 then
                return {strength = data.strength * 10}
            end
        end})
        document = gltf.read('wind.glb')
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return table.concat(seen, ',')"), "document:1,primitive:2,Sail:3");
    EXPECT_EQ(fixture.lua("return document.extensions.VENDOR_wind.strength .. ' ' .. document.meshes[1].primitives[1].extensions.VENDOR_wind.strength .. ' ' .. document.nodes[1].extensions.VENDOR_wind.strength"), "1 20 30");

    // clang-format off
    fixture.runLua(R"(
        async.spawn(function()
            first = gltf.readAsync('wind.glb'):await()
        end)
        async.spawn(function()
            local promise = gltf.readAsync('wind.glb')
            second = promise:await()
            again = promise:await()
        end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return tostring(first ~= nil and again ~= nil)") == "true" || fixture.engine().getError() != nullptr; }));
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    EXPECT_EQ(fixture.lua("return #seen .. ' ' .. first.nodes[1].extensions.VENDOR_wind.strength .. ' ' .. tostring(second == again)"), "9 30 true");

    // clang-format off
    fixture.runLua(R"(
        connection:disconnect()
        gltf.addExtension('VENDOR_wind', {owner = owner, read = function() error('The wind is wrong.') end})
        async.spawn(function()
            local _, failure = gltf.readAsync('wind.glb'):await()
            refused = failure
        end)
    )");
    // clang-format on
    EXPECT_NE(fixture.lua("gltf.read('wind.glb')").find("The wind is wrong."), std::string::npos);
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return tostring(refused ~= nil)") == "true" || fixture.engine().getError() != nullptr; }));
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    EXPECT_NE(fixture.lua("return tostring(refused)").find("The wind is wrong."), std::string::npos);
    EXPECT_NE(fixture.lua("gltf.addExtension('VENDOR_other', {read = 3})").find("The option \"read\" of \"gltf.addExtension\" takes a function."), std::string::npos);
}

// A reader of an extension unpacks bytes that the file holds into an accessor, which the document then reads and checks like the data of the file.
TEST_F(Gltf3DTest, TakesTheBytesThatAReaderUnpacks) {
    std::map<std::string, std::string> package = files();
    package["content/packed.glb"] = test::TestFiles::toText(test::GltfFiles::glb(test::GltfFiles::packedPoints()));

    // The Draco data of the mesh holds no colors, so only the extension could bring them.
    const std::string& compressed = package.at("content/mesh-draco.glb");
    test::GltfFiles::File painted = test::GltfFiles::unpack(std::vector<std::uint8_t>(compressed.begin(), compressed.end()));
    core::Json& primitive = painted.document["meshes"][0]["primitives"][0];
    const std::size_t position = primitive["attributes"]["POSITION"];
    painted.document["accessors"].push_back({{"componentType", 5126}, {"type", "VEC4"}, {"count", painted.document["accessors"][position]["count"]}});
    primitive["attributes"]["COLOR_0"] = painted.document["accessors"].size() - 1;
    primitive["extensions"]["TEST_packed_points"] = {{"bufferView", 0}, {"scale", 1}};
    painted.document["extensionsUsed"].push_back("TEST_packed_points");
    painted.document["extensionsRequired"].push_back("TEST_packed_points");
    package["content/painted.glb"] = test::TestFiles::toText(test::GltfFiles::glb(painted));

    test::LuaFixture fixture(package);
    // clang-format off
    fixture.runLua(R"(
        gltf = require('haylen.gltf')
        async = require('async')
        gltf.addExtension('TEST_packed_points', {read = function(data, primitive, document)
            local packed = document:readBufferView(document.bufferViews[data.bufferView + 1]):read()
            local floats = {}
            for index = 1, #packed do
                floats[index] = string.pack('<f', string.unpack('<b', packed, index) * data.scale * (stretch or 1))
            end
            local view = document:addBufferView(table.concat(floats), {byteStride = 12})
            document:setAccessorView(primitive.attributes.POSITION, view)
            kept = document
            return {view = view.index, storage = view.buffer.storage, stride = view.byteStride}
        end})
        function describe(document)
            local primitive = document.meshes[1].primitives[1]
            local positions = document:readAccessor(primitive.attributes.POSITION)
            local packed = primitive.extensions.TEST_packed_points
            local place = document.bufferViews[packed.view + 1] == primitive.attributes.POSITION.bufferView
            return table.concat({positions[4], positions[8], packed.storage, packed.stride, tostring(place)}, ' ')
        end
        read = describe(gltf.read('packed.glb'))
        async.spawn(function()
            awaited = describe(gltf.readAsync('packed.glb'):await())
        end)
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return read"), "1.0 1.0 extension 12 true");
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return tostring(awaited)") != "nil" || fixture.engine().getError() != nullptr; }));
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    EXPECT_EQ(fixture.lua("return awaited"), "1.0 1.0 extension 12 true");

    // Points that are no numbers are damaged data, and a document that was read takes no more bytes.
    EXPECT_NE(fixture.lua("stretch = 0 / 0 gltf.read('packed.glb')").find("accessor 0"), std::string::npos);
    EXPECT_NE(fixture.lua("kept = nil stretch = 1 gltf.read('packed.glb') kept:addBufferView('more')").find("A document takes bytes only while"), std::string::npos);

    // A model reads its file on a worker, where no reader of Lua runs, so the load names what is missing.
    for (const std::string_view file : {"packed.glb", "painted.glb"}) {
        EXPECT_NE(fixture.lua(std::format("require('haylen.assets').load('{}', 'model3d')", file)).find("holds data that only the \"read\" function of the extension \"TEST_packed_points\" unpacks"), std::string::npos) << file;
    }
}

// The levels of a model that streams stay in their file, so an extension whose data a script reads never makes them look like bytes that are missing.
TEST_F(Gltf3DTest, StreamsAModelThatRequiresAnExtensionOfAScript) {
    std::map<std::string, std::string> package = files();
    const std::string& levels = package.at("content/lod.glb");
    test::GltfFiles::File file = test::GltfFiles::unpack(std::vector<std::uint8_t>(levels.begin(), levels.end()));
    file.document["extensionsUsed"].push_back("TEST_wind");
    file.document["extensionsRequired"].push_back("TEST_wind");
    file.document["nodes"][0]["extensions"]["TEST_wind"] = {{"strength", 3}};
    package["content/windy.glb"] = test::TestFiles::toText(test::GltfFiles::glb(file));

    test::LuaFixture fixture(package);
    fixture.runLua("require('haylen.gltf').addExtension('TEST_wind', {read = function(data) return data end}) model = require('haylen.assets').load('windy.glb', 'model3d', {stream = true})");
    EXPECT_EQ(fixture.lua("return model.meshes[4].streamed"), "true");
}

// A read and the decode of an image give their call up when the owner ends or the cancellation is cancelled first, so the read brings and opens nothing more, and the app goes on.
TEST_F(Gltf3DTest, GivesUpReadsAndDecodesWhenTheOwnerOrTheCancellationEndsFirst) {
    test::LuaFixture fixture(files());
    fixture.runLua("gltf = require('haylen.gltf') document = gltf.read('cube.glb')");
    test::GiveUpCheck check(fixture);
    // clang-format off
    fixture.runLua(R"(
        giveUp('gltf.readAsync', 'owner', gltf.readAsync('cube.glb', {owner = owner}))
        giveUp('gltf.readAsync', 'cancel', gltf.readAsync('cube.glb', {cancel = cancellation}))
        giveUp('gltf.encodeAsync', 'owner', gltf.encodeAsync(document, {owner = owner}))
        giveUp('gltf.encodeAsync', 'cancel', gltf.encodeAsync(document, {cancel = cancellation}))
        giveUp('gltf.writeAsync', 'owner', gltf.writeAsync(document, 'owned.glb', {owner = owner}))
        giveUp('gltf.writeAsync', 'cancel', gltf.writeAsync(document, 'cancelled.glb', {cancel = cancellation}))
        giveUp('document:decodeImageAsync', 'owner', document:decodeImageAsync(document.images[1], {owner = owner}))
        giveUp('document:decodeImageAsync', 'cancel', document:decodeImageAsync(document.images[1], {cancel = cancellation}))
        owner = nil
        collectgarbage()
        cancellation:cancel()
    )");
    // clang-format on

    EXPECT_EQ(check.settle(), "");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_NE(fixture.lua("gltf.readAsync('cube.glb', {owners = {}})").find("Unknown option \"owners\"."), std::string::npos);
    EXPECT_NE(fixture.lua("document:decodeImageAsync(document.images[1], {owners = {}})").find("Unknown option \"owners\"."), std::string::npos);
}

} // namespace haylen::lua::gltf
