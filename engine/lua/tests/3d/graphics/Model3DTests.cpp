#include <gtest/gtest.h>

#include <cmath>
#include <complex>
#include <cstddef>
#include <memory>
#include <mutex>
#include <numbers>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/audio/Audio.hpp"
#include "haylen/audio/Mixer.hpp"
#include "haylen/audio/Tap.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/VideoPlugin.hpp"
#include "haylen/io/PackageReader.hpp"
#include "runtime/headless/Device.hpp"
#include "support/FakeVideoDecoder.hpp"
#include "support/GiveUpCheck.hpp"
#include "support/GltfFiles.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::graphics3d {

// Loads the glTF test files as models of `haylen.graphics3d` from Lua on the headless engine and places them in a tree of 3D nodes.
class Model3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        // clang-format off
        fixture.runLua(R"(
            assets = require('haylen.assets')
            async = require('async')
            graphics3d = require('haylen.graphics3d')
            m = require('haylen.math')
            nodes3d = require('haylen.nodes3d')
            tree = nodes3d.tree(require('haylen.nodes').newWorld())
        )");
        // clang-format on
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    // The levels of the tones of the sounds of `audio-graph.glb`: the two of its engine, at 200 and 2000 hertz, and the one of its horn, at 1000 hertz.
    struct Tones {
        float engine = 0.0F;
        float whine = 0.0F;
        float horn = 0.0F;
    };

    // Plays seven frames of the app, which mix more than a tenth of a second, and measures the tones in the left channel of the first tenth, which holds a whole number of periods of every tone.
    [[nodiscard]] Tones hear() {
        haylen::audio::Mixer& mixer = fixture.engine().getService<haylen::audio::Audio>().getMixer();
        const std::size_t frames = mixer.getSampleRate() / 10;
        const std::size_t channels = mixer.getChannels();
        const std::shared_ptr<haylen::audio::Tap> tap = mixer.tapMaster(mixer.getSampleRate());
        fixture.frames(7);
        std::vector<float> samples(frames * channels);
        EXPECT_EQ(tap->read(samples), frames);
        tap->close();

        // clang-format off
        const auto measure = [&samples, frames, channels](double periods) {
            std::complex<double> sum;
            for (std::size_t frame = 0; frame < frames; ++frame) {
                const double turn = static_cast<double>(frame) / static_cast<double>(frames);
                sum += static_cast<double>(samples[frame * channels]) * std::polar(1.0, 2.0 * std::numbers::pi * periods * turn);
            }

            return static_cast<float>(2.0 * std::abs(sum) / static_cast<double>(frames));
        };
        // clang-format on
        return {.engine = measure(20.0), .whine = measure(200.0), .horn = measure(100.0)};
    }

    test::LuaFixture fixture{test::GltfFiles::getPackageFiles()};
};

// The asset of a glTF file is a model with its meshes, materials, skeleton and clips, which every load of the file shares, and counts the primitives and channels that it leaves out.
TEST_F(Model3DTest, LoadsAModelAsAnAsset) {
    fixture.runLua("character = assets.load('character.glb') modes = assets.load('primitive-modes.gltf')");
    EXPECT_EQ(lua("return character.file .. ' ' .. #character.meshes .. ' ' .. #character.materials .. ' ' .. character.skeleton.boneCount .. ' ' .. character.clips[1].name"), "character.glb 1 0 5 Wave");
    EXPECT_EQ(lua("return tostring(assets.load('character.glb') == character) .. ' ' .. modes.skippedPrimitives .. ' ' .. tostring(modes.skeleton)"), "true 0 nil");
    EXPECT_EQ(lua("local glow = assets.load('animation-pointer.glb') return glow.skippedChannels .. ' ' .. character.skippedChannels"), "1 0");
}

// A model places itself at the root of a tree or under a node, with the properties of its root node, and its nodes keep their names.
TEST_F(Model3DTest, PlacesAModelInATree) {
    fixture.runLua("family = assets.load('hierarchy.glb') holder = tree:add({name = 'Holder'}) root = family:instantiate(holder, {name = 'Family', position = m.vec3(0, 2, 0)})");
    EXPECT_EQ(lua("return root.name .. ' ' .. root.parent.name .. ' ' .. root.y .. ' ' .. root:find('Root/Turned/Leaf').name"), "Family Holder 2.0 Leaf");
    EXPECT_EQ(lua("return assets.load('character.glb'):instantiate(tree).name .. ' ' .. #family:instantiate(tree):children()"), "character.glb 2");
    EXPECT_NE(lua("family:instantiate(tree, {colour = 1})").find("Unknown option \"colour\"."), std::string::npos);
    EXPECT_NE(lua("family:instantiate('tree')").find("haylen.Node3D"), std::string::npos);
}

TEST_F(Model3DTest, PlacesAModelOfTheMeshesOfTheApp) {
    // clang-format off
    EXPECT_EQ(lua(R"(
        local box = graphics3d.newMesh(graphics3d.primitives.box())
        local paint = graphics3d.newMaterial({})
        local fence = graphics3d.newModel({name = 'fence', nodes = {
            {name = 'post', mesh = box, materials = {paint}},
            {name = 'gate', parent = 1, position = m.vec3(2, 0, 0), mesh = box, materials = {paint}},
        }})
        local root = fence:instantiate(tree)
        root.position = m.vec3(1, 0, 0)
        return ('%s %d %g'):format(fence.file, #fence.meshes, root:find('post/gate').worldPosition.x)
    )"), "fence 1 3");
    // clang-format on
    EXPECT_NE(lua("graphics3d.newModel({nodes = {{parent = 1}}})").find("The \"parent\" of the item 1 of \"nodes\" of a model must be the place of an item before it"), std::string::npos);
}

// A model names the scenes of its file and the one it shows, and a copy places the scene that it asks for.
TEST_F(Model3DTest, PlacesASceneOfItsFileByItsName) {
    fixture.runLua("family = assets.load('hierarchy.glb')");
    EXPECT_EQ(lua("return table.concat(family.scenes, ' ') .. ' ' .. family.scene"), "Solo Family Family");
    EXPECT_EQ(lua("local solo = family:instantiate(tree, {scene = 'Solo'}) return #solo:children() .. ' ' .. solo:children()[1].name"), "1 Alone");
    EXPECT_NE(lua("family:instantiate(tree, {scene = 'Crowd'})").find("The model \"hierarchy.glb\" has no scene \"Crowd\". Pick one of the names of its \"scenes\"."), std::string::npos);
}

// A model keeps the packet of metadata of its file, such as its license, and nil for a file without one.
TEST_F(Model3DTest, KeepsTheMetadataOfItsFile) {
    EXPECT_EQ(lua("local boxes = assets.load('node-metadata.glb') return boxes.metadata['xmpRights:UsageTerms'] .. ' ' .. tostring(assets.load('cube.glb').metadata)"), "MIT License nil");
}

// A model gives the image-based light of its file as an environment, and nil for a file without one.
TEST_F(Model3DTest, GivesTheImageLightOfItsFileAsAnEnvironment) {
    EXPECT_EQ(lua("local sky = assets.load('image-light.glb').environment return sky.sky .. ' ' .. sky.ambient .. ' ' .. sky.intensity .. ' ' .. sky.resolution .. ' ' .. #sky.faces .. ' ' .. tostring(assets.load('cube.glb').environment)"), "faces harmonics 2.0 16 6 nil");
}

// A model lists the variants of its materials, and a copy of it shows one of them by its name, or the materials of the file for nil.
TEST_F(Model3DTest, ShowsTheVariantsOfTheMaterialsOfACopy) {
    fixture.runLua("box = assets.load('material-variants.glb') copy = box:instantiate(tree)");
    EXPECT_EQ(lua("return table.concat(box.materialVariants, ' ') .. ' ' .. tostring(graphics3d.materialVariant(copy))"), "Red Blue Green nil");
    fixture.runLua("graphics3d.setMaterialVariant(copy, 'Green')");
    EXPECT_EQ(lua("return graphics3d.materialVariant(copy)"), "Green");
    fixture.runLua("graphics3d.setMaterialVariant(copy, nil)");
    EXPECT_EQ(lua("return tostring(graphics3d.materialVariant(copy))"), "nil");
    EXPECT_NE(lua("graphics3d.setMaterialVariant(copy, 'Purple')").find("The model \"material-variants.glb\" has no variant \"Purple\" of its materials."), std::string::npos);
}

// The names of the materials of a file find the slot that shows one, so a copy takes a paint of its own there and the other copies keep the one of the file.
TEST_F(Model3DTest, RepaintsAMaterialOfACopyByItsName) {
    fixture.runLua("box = assets.load('manifold.glb') copy = box:instantiate(tree)");
    EXPECT_EQ(lua("return table.concat(box.materialNames, ' ') .. ' ' .. box:findMaterial('Top') .. ' ' .. tostring(box:findMaterial('Door'))"), "Sides Top 2 nil");
    EXPECT_EQ(lua("return box:findMaterialSlot(1, 'Top') .. ' ' .. tostring(box:findMaterialSlot(1, 'Door')) .. ' ' .. tostring(box:meshMaterials(1)[2] == box.materials[2])"), "2 nil true");
    // clang-format off
    fixture.runLua(R"(
        red = graphics3d.newMaterial({baseColor = '#FF0000'})
        local slots = box:meshMaterials(1)
        slots[box:findMaterialSlot(1, 'Top')] = red
        for _, child in ipairs(copy:children()) do
            graphics3d.setMesh(child:component('mesh3d'), box.meshes[1], slots)
        end
    )");
    // clang-format on
    EXPECT_EQ(lua("return tostring(box:meshMaterials(1)[2] == red)"), "false");
    EXPECT_EQ(lua("local sofa = assets.load('material-variants.glb') return tostring(sofa:meshMaterials(1, 'Green')[1] == sofa.materials[sofa:findMaterial('Green')])"), "true");
    EXPECT_NE(lua("box:meshMaterials(2)").find("The model \"manifold.glb\" has no mesh 2. Pass the place of one of its 1 \"meshes\", counted from 1."), std::string::npos);
}

// The cameras and lights of a file become `camera3d` and `light3d` components of their nodes, whose cameras the views draw with and whose lights reach the render world of the tree, and a camera of a node rides on its node.
TEST_F(Model3DTest, PlacesTheCamerasAndLightsOfAFile) {
    // clang-format off
    fixture.runLua(R"(
        lit = require('haylen.nodes').newWorld()
        shown = graphics3d.renderWorld(lit)
        root = assets.load('camera-light.gltf'):instantiate(nodes3d.tree(lit), {position = m.vec3(1, 0, 0)})
        lens = root:children()[1]:component('camera3d')
        lamp = root:find('Lamp'):component('light3d')
        reused = graphics3d.newCamera()
    )");
    // clang-format on

    EXPECT_EQ(lua("local camera = graphics3d.camera(lens) return camera.projection .. ' ' .. string.format('%.1f %.1f', camera.fieldOfView, camera.position.z)"), "perspective 0.8 5.0");
    EXPECT_EQ(lua("return tostring(graphics3d.camera(lens, reused) == reused) .. ' ' .. lamp:get('type') .. ' ' .. lamp:get('range')"), "true point 12.0");
    EXPECT_EQ(lua("local camera = graphics3d.camera(lens) camera.fieldOfView = 1 graphics3d.setCamera(lens, camera) return graphics3d.camera(lens).fieldOfView"), "1.0");
    fixture.frames(1);
    EXPECT_EQ(lua("return shown.lightCount"), "3");
    EXPECT_NE(lua("graphics3d.camera(lamp)").find("A camera of a node needs a component of the type \"camera3d\"."), std::string::npos);
}

// A script reads and replaces the morph weights that a mesh of a model starts from through its component.
TEST_F(Model3DTest, ChangesTheMorphWeightsOfAMesh) {
    // clang-format off
    fixture.runLua(R"(
        shapes = require('haylen.nodes').newWorld()
        face = assets.load('morph.glb'):instantiate(nodes3d.tree(shapes)):children()[1]:component('mesh3d')
    )");
    // clang-format on

    EXPECT_EQ(lua("local weights = graphics3d.morphWeights(face) return weights[1] .. ' ' .. weights[2]"), "0.25 0.75");
    EXPECT_EQ(lua("graphics3d.setMorphWeights(face, {1, 0}) local weights = graphics3d.morphWeights(face) return weights[1] .. ' ' .. weights[2]"), "1.0 0.0");
    EXPECT_NE(lua("graphics3d.setMorphWeights(face, {1})").find("The mesh of the component takes one morph weight for each of its 2 targets, while 1 were given."), std::string::npos);
}

// The copies of a node of a file are the batch of its mesh component, which a script reads, replaces and clears.
TEST_F(Model3DTest, ChangesTheCopiesOfAMesh) {
    // clang-format off
    fixture.runLua(R"(
        collections = require('haylen.collections')
        fence = assets.load('instancing.glb'):instantiate(tree):find('Fence'):component('mesh3d')
    )");
    // clang-format on

    EXPECT_EQ(lua("local copies = graphics3d.batch(fence) return #copies .. ' ' .. copies[13] .. ' ' .. copies[16 + 13]"), "48 0.0 2.0");
    EXPECT_EQ(lua("local one = collections.newFloatBuffer(16) one[1] = 1 one[6] = 1 one[11] = 1 one[16] = 1 graphics3d.setBatch(fence, one) return #graphics3d.batch(fence)"), "16");
    EXPECT_EQ(lua("graphics3d.clearBatch(fence) return tostring(graphics3d.batch(fence))"), "nil");
    EXPECT_NE(lua("graphics3d.setBatch(fence, collections.newFloatBuffer(15))").find("A batch takes 16 floats for each copy, and 15 floats are no whole number of copies."), std::string::npos);
    EXPECT_NE(lua("graphics3d.setBatch(fence, collections.newFloatBuffer(16), {customData = collections.newFloatBuffer(3)})").find("A batch takes 4 floats of custom data for each copy or none, 3 floats against 1 copies."), std::string::npos);
    EXPECT_EQ(lua("graphics3d.setAttributes(fence, {require('haylen.math').vec4(7, 0, 0, 0)}) return #graphics3d.attributes(fence) .. ' ' .. graphics3d.attributes(fence)[1].x"), "1 7.0");
}

// A script outlines a whole model through its root, reads the outline back and takes it away.
TEST_F(Model3DTest, OutlinesAModel) {
    fixture.runLua("ship = assets.load('instancing.glb'):instantiate(tree)");
    EXPECT_EQ(lua("graphics3d.setOutline(ship, {width = 3, pulse = 1}) local outline = graphics3d.outline(ship:find('Fence')) return outline.width .. ' ' .. outline.pulse"), "3.0 1.0");
    EXPECT_EQ(lua("graphics3d.setOutline(ship, nil) return tostring(graphics3d.outline(ship))"), "nil");
}

// A model made from the bytes of a file reads them on the workers and makes its meshes on the frame thread, and a file that is no glTF rejects the promise.
TEST_F(Model3DTest, MakesAModelFromBytesOnTheWorkers) {
    // clang-format off
    fixture.runLua(R"(
        assets.addType({name = 'raw', load = function(bytes) return bytes end})
        done = false
        async.spawn(function()
            local bytes = assets.load('character.glb', 'raw').value
            local model = graphics3d.newModelAsync(bytes, {name = 'hero.glb'}):await()
            local _, failure = graphics3d.newModelAsync('not a model'):await()
            result = model.file .. ' ' .. #model.meshes .. ' ' .. tostring(failure ~= nil)
            done = true
        end)
    )");
    // clang-format on

    ASSERT_TRUE(fixture.frameUntil([this] { return lua("return done") == "true"; }));
    EXPECT_EQ(lua("return result"), "hero.glb 1 true");
    EXPECT_NE(lua("graphics3d.newModelAsync('', {file = 'x.glb'})").find("Unknown option \"file\"."), std::string::npos);
}

// Either way of loading a model takes the limits of its file, which only refuse one, so loads that differ in them alone share the model.
TEST_F(Model3DTest, RefusesAFilePastTheLimitsOfItsLoad) {
    // clang-format off
    fixture.runLua(R"(
        assets.addType({name = 'raw', load = function(bytes) return bytes end})
        done = false
        async.spawn(function()
            local _, failure = graphics3d.newModelAsync(assets.load('character.glb', 'raw').value, {limits = {maxObjects = 3}}):await()
            result = tostring(failure)
            done = true
        end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([this] { return lua("return done") == "true"; }));
    EXPECT_NE(lua("return result").find("past the limit \"maxObjects\" of 3."), std::string::npos);

    EXPECT_NE(lua("assets.load('character.glb', nil, {limits = {maxObjects = 3}})").find("past the limit \"maxObjects\" of 3."), std::string::npos);
    EXPECT_NE(lua("assets.load('character.glb', nil, {limits = {maxObject = 3}})").find("maxObject"), std::string::npos);
    EXPECT_EQ(lua("local wide = assets.load('character.glb', nil, {limits = {maxObjects = 100000}}) return tostring(assets.load('character.glb') == wide)"), "true");
}

// A script reads the vertices of a model that it loaded with the option, on either way of loading it, and a copy that it changes leaves the mesh as it was.
TEST_F(Model3DTest, ReadsTheDataOfTheMeshesOfAModelThatKeepsIt) {
    // clang-format off
    fixture.runLua(R"(
        assets.addType({name = 'raw', load = function(bytes) return bytes end})
        kept = assets.load('character.glb', nil, {keepData = true}).meshes[1]
        plain = assets.load('character.glb').meshes[1]
        done = false
        async.spawn(function()
            local bytes = assets.load('character.glb', 'raw').value
            fromBytes = graphics3d.newModelAsync(bytes, {keepData = true}):await().meshes[1]
            done = true
        end)
    )");
    // clang-format on

    ASSERT_TRUE(fixture.frameUntil([this] { return lua("return done") == "true"; }));
    EXPECT_EQ(lua("return kept:data().vertexCount == plain.vertexCount and fromBytes:data().vertexCount == plain.vertexCount"), "true");
    EXPECT_EQ(lua("return tostring(kept.keepData) .. ' ' .. tostring(plain.keepData)"), "true false");
    EXPECT_EQ(lua("local lined = assets.load('character.glb', nil, {keepData = true, barycentrics = true}).meshes[1]:data() return #lined:attribute('barycentric') == lined.vertexCount and lined.indexCount == kept.indexCount and not kept:data():attribute('barycentric')"), "true");
    EXPECT_NE(lua("plain:data()").find("The mesh keeps no data on the CPU. Make it, or load its model, with the option \"keepData\" to read its data."), std::string::npos);
    EXPECT_NE(lua("assets.load('character.glb', nil, {keepDatas = true})").find("keepDatas"), std::string::npos);
}

// The copies of a model share the videos of its textures, which play without sound once the first copy is placed, follow the animation of a copy that moves their playhead and close with the last copy.
TEST_F(Model3DTest, PlaysTheVideosOfItsTextures) {
    const auto log = std::make_shared<test::FakeVideoDecoder::Log>();
    // clang-format off
    fixture.device().setVideoOpener([log](const std::shared_ptr<haylen::io::PackageReader>&, std::string_view) -> std::unique_ptr<haylen::platform::NativeVideoDecoder> {
        {
            const std::scoped_lock lock(log->mutex);
            ++log->opened;
        }
        return std::make_unique<test::FakeVideoDecoder>(test::FakeVideoDecoder::Settings{}, log);
    });
    fixture.runLua(R"(
        television = assets.load('texture-video.glb')
        first = television:instantiate(tree)
        second = television:instantiate(tree)
        screen, panel = table.unpack(graphics3d.modelVideos(first))
    )");
    // clang-format on
    EXPECT_EQ(lua("return tostring(graphics3d.modelVideos(second)[1] == screen) .. ' ' .. tostring(screen.muted) .. ' ' .. screen.texture.width .. ' ' .. #graphics3d.modelVideos(assets.load('cube.glb'):instantiate(tree))"), "true true 8 0");
    ASSERT_TRUE(fixture.frameUntil([this] { return lua("return screen.frameCount > 2 and panel.frameCount > 0") == "true"; }));
    EXPECT_EQ(lua("return screen.texture.width .. ' ' .. tostring(screen.playing) .. ' ' .. tostring(panel.playing) .. ' ' .. panel.time"), "4 true false 0.25");
    {
        const std::scoped_lock lock(log->mutex);
        EXPECT_EQ(log->opened, 2);
    }

    fixture.runLua("require('haylen.animation3d').animator(first:component('animator3d')).clip = 'Lesson'");
    ASSERT_TRUE(fixture.frameUntil([this] { return lua("return panel.time > 0.5") == "true"; }));

    const haylen::graphics::VideoPlugin& videos = fixture.engine().getService<haylen::graphics::VideoPlugin>();
    fixture.runLua("first:destroy()");
    fixture.frames(2);
    EXPECT_EQ(videos.getVideoCount(), 2U);
    fixture.runLua("second:destroy()");
    fixture.frames(2);
    EXPECT_EQ(videos.getVideoCount(), 0U);
}

// A copy sounds what its file says: the audio graph filters and halves the source that plays from the start, an animation moves the gain of a node of the graph, and the app plays the source that waits from its node.
TEST_F(Model3DTest, PlaysTheSoundsOfItsFileThroughItsAudioGraph) {
    fixture.runLua("copy = assets.load('audio-graph.glb'):instantiate(tree) sounds = graphics3d.modelSounds(copy)");
    EXPECT_EQ(lua("return table.concat(sounds.sources, ' ') .. ' ' .. sounds:state('Engine') .. ' ' .. sounds:state('Horn') .. ' ' .. tostring(graphics3d.modelSounds(assets.load('cube.glb'):instantiate(tree)))"), "Engine Horn playing stopped nil");
    // clang-format off
    EXPECT_TRUE(fixture.frameUntil([this] {
        const Tones heard = hear();
        return std::abs(heard.engine - 0.194F) < 0.01F && std::abs(heard.whine - 0.008F) < 0.004F && heard.horn < 0.001F;
    }));
    // clang-format on

    fixture.runLua("sounds:play('Horn') require('haylen.animation3d').animator(copy:component('animator3d')).clip = 'Quiet'");
    // clang-format off
    EXPECT_TRUE(fixture.frameUntil([this] {
        const Tones heard = hear();
        return heard.engine < 0.001F && heard.horn > 0.1F;
    }));
    // clang-format on

    EXPECT_EQ(lua("sounds.volume = 0.5 sounds.bus = 'music' return sounds.volume .. ' ' .. sounds.bus"), "0.5 music");

    fixture.runLua("copy:destroy()");
    EXPECT_TRUE(fixture.frameUntil([this] { return hear().horn < 0.001F; }));
}

// A video that the platform does not decode leaves the image of its texture in place, and the app plays on.
TEST_F(Model3DTest, KeepsTheImageOfATextureWhoseVideoDoesNotPlay) {
    // clang-format off
    fixture.device().setVideoOpener([](const std::shared_ptr<haylen::io::PackageReader>&, std::string_view) -> std::unique_ptr<haylen::platform::NativeVideoDecoder> {
        throw std::runtime_error("The file is no video this platform decodes.");
    });
    // clang-format on
    fixture.runLua("copy = assets.load('texture-video.glb'):instantiate(tree) screen = graphics3d.modelVideos(copy)[1]");
    ASSERT_TRUE(fixture.frameUntil([this] { return lua("return screen.state") == "failed"; }));
    EXPECT_EQ(lua("return screen.texture.width"), "8");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// A script writes nodes with the data of their tables into the bytes of a GLB file, whose model loads again, or into the user storage, and hears why a node does not go into a file.
TEST_F(Model3DTest, WritesNodesIntoAFile) {
    // clang-format off
    fixture.runLua(R"(
        storage = require('haylen.storage')
        box = assets.load('material-variants.glb', nil, {keepData = true}):instantiate(tree, {name = 'Chair'})
        box.data.price = 120
        family = assets.load('hierarchy.glb', nil, {keepData = true}):instantiate(tree)
        async.spawn(function()
            local file = graphics3d.encodeModelAsync({box, family}, {images = 'jpeg', quality = 80, animations = false}):await()
            graphics3d.writeModelAsync(box, 'exports/chair.glb'):await()
            local copy = graphics3d.newModelAsync(file):await():instantiate(tree)
            done = copy:children()[1].name .. ' ' .. copy:children()[1].data.price .. ' ' .. #copy:children() .. ' ' .. tostring(storage.exists('exports/chair.glb'))
        end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([this] { return lua("return done") != "nil" || fixture.engine().getError() != nullptr; }));
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    EXPECT_EQ(lua("return done"), "Chair 120 2 true");
    EXPECT_NE(lua("graphics3d.encodeModelAsync(assets.load('cube.glb'):instantiate(tree))").find("keeps no triangles in memory, which the export of a model writes. Make the mesh with the option \"keepData\", or load its model with it."), std::string::npos);
    EXPECT_NE(lua("graphics3d.encodeModelAsync({})").find("The export of a model takes at least one node."), std::string::npos);
    EXPECT_NE(lua("graphics3d.encodeModelAsync({box, 'chair'})").find("haylen.Node3D"), std::string::npos);
    EXPECT_NE(lua("graphics3d.encodeModelAsync(box, {quality = 80})").find("The option \"quality\" belongs to \"jpeg\" images, and \"png\" images do not take it."), std::string::npos);
    EXPECT_NE(lua("graphics3d.encodeModelAsync(box, {compress = 'draco'})").find("The value \"draco\" of the option \"compress\" needs the plugin \"haylen.gltf.draco\", which is off by default. Add it to \"engine.add\" in \"haylen.json\" to use it."), std::string::npos);

    test::GiveUpCheck check(fixture);
    // clang-format off
    fixture.runLua(R"(
        giveUp('graphics3d.encodeModelAsync', 'owner', graphics3d.encodeModelAsync(box, {owner = owner}))
        giveUp('graphics3d.writeModelAsync', 'cancel', graphics3d.writeModelAsync(box, 'exports/cancelled.glb', {cancel = cancellation}))
        owner = nil
        collectgarbage()
        cancellation:cancel()
    )");
    // clang-format on
    EXPECT_EQ(check.settle(), "");
    fixture.frames(5);
    EXPECT_EQ(lua("return storage.exists('exports/cancelled.glb')"), "false");
}

// Both ways of loading a model take the option that joins its meshes that never move.
TEST_F(Model3DTest, JoinsTheMeshesThatNeverMove) {
    test::GltfFiles::File file = test::GltfFiles::triangle();
    file.document["meshes"].push_back(file.document["meshes"][0]);
    file.document["nodes"].push_back({{"mesh", 1}, {"translation", {2, 0, 0}}});
    file.document["scenes"][0]["nodes"] = {0, 1};
    fixture.package().setFile("content/pair.glb", test::GltfFiles::glb(file));
    fixture.runLua("async.spawn(function() joined = #graphics3d.newModelAsync(assets.bytes('pair.glb'), {mergeStatic = true}):await().meshes end)");

    ASSERT_TRUE(fixture.frameUntil([this] { return lua("return joined ~= nil") == "true"; }));
    EXPECT_EQ(lua("return joined .. ' ' .. #assets.load('pair.glb', nil, {mergeStatic = true}).meshes .. ' ' .. #assets.load('pair.glb').meshes"), "1 1 2");
}

// The option `anisotropy` reaches the texture of a slot and the map texture of the layers in both ways of loading, two loads with different values keep textures of their own, and samples past the device fail as those of a texture do.
TEST_F(Model3DTest, SamplesTheTexturesOfAModelByItsAnisotropy) {
    fixture.runLua("async.spawn(function() made = graphics3d.newModelAsync(assets.bytes('texture-basisu.glb'), {anisotropy = 2}):await() end)");
    ASSERT_TRUE(fixture.frameUntil([this] { return lua("return made ~= nil") == "true"; }));
    fixture.runLua("function samples(model) local material = model.materials[1] return material.baseColorTexture.anisotropy .. ' ' .. material.mapTexture.anisotropy end");
    EXPECT_EQ(lua("local few, most = assets.load('texture-basisu.glb', nil, {anisotropy = 4}), assets.load('texture-basisu.glb') return samples(few) .. ' ' .. samples(most) .. ' ' .. samples(made)"), "4 4 16 16 2 2");
    EXPECT_NE(lua("return assets.load('texture-basisu.glb', nil, {anisotropy = 32})").find("The texture option \"anisotropy\" takes from 1 to 16 samples on this device, not 32."), std::string::npos);
}

} // namespace haylen::lua::graphics3d
