#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <numeric>
#include <optional>
#include <set>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "haylen/3d/animation/Animation3DPlugin.hpp"
#include "haylen/3d/animation/Animator3D.hpp"
#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/3d/gltf/GltfNode3D.hpp"
#include "haylen/3d/gltf/GltfReader3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Copies3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/MapTexture3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/Model3D.hpp"
#include "haylen/3d/graphics/ModelData3D.hpp"
#include "haylen/3d/graphics/ModelExport3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/3d/lighting/LightProbeGrid3D.hpp"
#include "haylen/3d/lighting/ReflectionProbe3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeProperties3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/ImageDecoders.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/World.hpp"
#include "support/EngineFixture.hpp"
#include "support/GltfFiles.hpp"

namespace haylen::graphics3d {

// Places a model of the glTF test files in a world, writes it into a GLB file and places the model of that file in a world of its own, so a test compares the two.
class ModelExport3DTest : public ::testing::Test {
  protected:
    static constexpr float kNear = 1e-3F;

    // A copy of a model alone in a world, by the root of the copy.
    struct Placed {
        std::shared_ptr<nodes::World> world;
        nodes3d::Node3D root{};
    };

    // The glTF test files with an app that adds the encoder of Draco.
    [[nodiscard]] static std::map<std::string, std::string> getFiles() {
        std::map<std::string, std::string> files = test::GltfFiles::getPackageFiles();
        files["haylen.json"] = R"({"name": "Export", "identifier": "com.haylen.app.export", "engine": {"add": ["haylen.gltf.draco"]}})";
        return files;
    }

    [[nodiscard]] Graphics3DPlugin& graphics() {
        return app.engine().getService<Graphics3DPlugin>();
    }

    // The world draws from the start, so the meshes of the copy show in it from the next frame on.
    [[nodiscard]] Placed place(const Model3D& model, nodes3d::NodeProperties3D properties = {}) {
        std::shared_ptr<nodes::World> world = app.engine().getService<nodes::NodesPlugin>().createWorld();
        static_cast<void>(graphics().getRenderWorld(*world));
        const nodes3d::Node3D root = graphics().instantiate(model, *world->getTree<nodes3d::NodeTree3D>(), {}, std::move(properties));
        return {.world = std::move(world), .root = root};
    }

    [[nodiscard]] Placed placeFile(const std::string& path, nodes3d::NodeProperties3D properties = {}) {
        return place(app.engine().getAssets().load<Model3D>("model3d", path, core::Json{{"keepData", true}}), std::move(properties));
    }

    // Writes the copy into a file and reads it back.
    [[nodiscard]] gltf::GltfDocument3D write(const Placed& source, const ModelExport3D& options = {}) {
        std::optional<std::vector<std::uint8_t>> file;
        std::string failure;
        bool done = false;
        // clang-format off
        graphics().encodeModel(app.engine(), std::span(&source.root, 1), options, [&](core::Result<std::vector<std::uint8_t>> bytes) {
            if (bytes.isOk()) {
                file = std::move(bytes).getValue();
            } else {
                failure = bytes.getFailure().message;
            }
            done = true;
        }, lifetime.getLifetime());
        // clang-format on
        if (!app.frameUntil([&done] { return done; }) || !file) {
            throw std::runtime_error("The export wrote no file. " + failure);
        }

        return gltf::GltfReader3D::read(*file, "export.glb");
    }

    // Writes the copy into a file and places the model that the file gives.
    [[nodiscard]] Placed writeAndPlace(const Placed& source, const ModelExport3D& options = {}) {
        const graphics::ImageDecoders decoders;
        const gltf::GltfDocument3D document = write(source, options);
        return place(graphics().createModel(app.engine().getGraphics(), ModelData3D::fromGltf(document, app.engine().getGraphics().getGpu().getCapabilities(), decoders, {})));
    }

    [[nodiscard]] RenderWorld3D::Instances getInstances(const Placed& placed) {
        return graphics().getRenderWorld(*placed.world)->getInstances();
    }

    // A room whose light is baked: a wall and two crates with their places in the lightmap of their material, a lamp with its shadows in the mask, and a node with light probes and a reflection probe.
    [[nodiscard]] static test::GltfFiles::File makeBakedRoom() {
        const std::string packed = getFiles().at("content/image-light.glb");
        test::GltfFiles::File file = test::GltfFiles::unpack(std::vector<std::uint8_t>(packed.begin(), packed.end()));
        std::vector<float> light(std::size_t{8} * 9 * 3);
        std::iota(light.begin(), light.end(), 0.0F);
        const std::size_t harmonics = test::GltfFiles::addAccessor(file, light, "VEC3", light.size() / 3);
        const std::size_t weights = test::GltfFiles::addAccessor(file, std::array<float, 8>{1.0F, 0.0F, 1.0F, 1.0F, 1.0F, 1.0F, 1.0F, 0.5F}, "SCALAR", 8);
        const std::size_t stands = test::GltfFiles::addAccessor(file, std::array<float, 6>{1.0F, 0.0F, 0.0F, 2.0F, 0.0F, 0.0F}, "VEC3", 2);
        const std::size_t places = test::GltfFiles::addAccessor(file, std::array<float, 8>{0.0F, 0.5F, 0.25F, 0.25F, 0.25F, 0.5F, 0.25F, 0.25F}, "VEC4", 2);

        core::Json& document = file.document;
        document["extensionsUsed"] = {"EXT_lights_image_based", "EXT_mesh_gpu_instancing", "HAYLEN_light_probes", "HAYLEN_lightmap", "HAYLEN_reflection_probe", "KHR_lights_punctual"};
        document["extensions"]["KHR_lights_punctual"] = {{"lights", {{{"type", "point"}}}}};
        document["meshes"][0]["primitives"][0]["attributes"]["TEXCOORD_1"] = 3;
        document["meshes"][0]["primitives"][0]["material"] = 0;
        // clang-format off
        document["textures"] = core::Json::parse(R"([{"source": 0}, {"source": 1}, {"source": 2}])");
        document["materials"] = core::Json::parse(R"([{"extensions": {"HAYLEN_lightmap": {
            "lightMapTexture": {"index": 0, "texCoord": 1}, "range": 4.5, "bicubic": true,
            "directionTexture": {"index": 1, "texCoord": 1}, "shadowMaskTexture": {"index": 2, "texCoord": 1}
        }}}])");
        document["nodes"] = core::Json::parse(R"([
            {"name": "Wall", "mesh": 0, "extensions": {"HAYLEN_lightmap": {"place": [0.5, 0.25, 0.5, 0.75]}}},
            {"name": "Crates", "mesh": 0},
            {"name": "Lamp", "extensions": {"KHR_lights_punctual": {"light": 0}, "HAYLEN_lightmap": {"shadowMask": 2}}},
            {"name": "Room", "extensions": {
                "HAYLEN_light_probes": {"size": [4, 3, 5], "counts": [2, 2, 2], "blendDistance": 0.25},
                "HAYLEN_reflection_probe": {"size": [4, 3, 5], "captureOffset": [0.5, 0, -1], "blendDistance": 0.25, "resolution": 16, "faces": [0, 1, 2, 3, 4, 5], "intensity": 1.5}
            }}
        ])");
        // clang-format on
        document["nodes"][1]["extensions"]["EXT_mesh_gpu_instancing"]["attributes"] = {{"TRANSLATION", stands}, {"_HAYLEN_LIGHTMAP", places}};
        document["nodes"][3]["extensions"]["HAYLEN_light_probes"]["harmonics"] = harmonics;
        document["nodes"][3]["extensions"]["HAYLEN_light_probes"]["weights"] = weights;
        document["scenes"][0]["nodes"] = {0, 1, 2, 3};
        return file;
    }

    // Plays the clip of the copy to a time and holds it there.
    void hold(const Placed& placed, const std::string& clip, float time) {
        animation3d::Animator3D animator(placed.root.findComponent(app.engine().getService<animation3d::Animation3DPlugin>().getAnimatorType()));
        animator.setClip(clip);
        animator.setPaused(true);
        animator.setTime(time);
    }

    static void expectNear(std::span<const float> actual, std::span<const float> expected, float distance = kNear) {
        ASSERT_EQ(actual.size(), expected.size());
        for (std::size_t place = 0; place < expected.size(); ++place) {
            EXPECT_NEAR(actual[place], expected[place], distance) << "at " << place;
        }
    }

    // The sums of the values of the three corners of each triangle, which stay the same while a codec turns the corners. The joints of a corner count by their weights.
    [[nodiscard]] static std::vector<float> sumCorners(const MeshData3D& mesh) {
        using Semantic = MeshData3D::Semantic;
        std::vector<float> sums;
        for (std::size_t triangle = 0; triangle < mesh.getIndexCount() / 3; ++triangle) {
            for (const Semantic semantic : {Semantic::Position, Semantic::Normal, Semantic::Tangent, Semantic::Uv0, Semantic::Color, Semantic::Weights}) {
                std::array<float, 4> sum{};
                for (std::size_t corner = triangle * 3; mesh.has(semantic) && corner < triangle * 3 + 3; ++corner) {
                    const std::array<float, 4> value = mesh.getValue(semantic, mesh.getCorner(corner));
                    std::ranges::transform(sum, value, sum.begin(), std::plus<>());
                }

                sums.insert(sums.end(), sum.begin(), sum.end());
            }

            float moved = 0.0F;
            for (std::size_t corner = triangle * 3; mesh.has(Semantic::Joints) && corner < triangle * 3 + 3; ++corner) {
                const std::array<float, 4> joints = mesh.getValue(Semantic::Joints, mesh.getCorner(corner));
                const std::array<float, 4> weights = mesh.getValue(Semantic::Weights, mesh.getCorner(corner));
                moved = std::inner_product(joints.begin(), joints.end(), weights.begin(), moved);
            }

            sums.push_back(moved);
        }

        return sums;
    }

    // Expects the triangles of the expected mesh in any order, since a codec may give them another one.
    static void expectSameTriangles(const MeshData3D& actual, const MeshData3D& expected, float distance) {
        const std::vector<float> sums = sumCorners(actual);
        const std::vector<float> expectedSums = sumCorners(expected);
        ASSERT_EQ(sums.size(), expectedSums.size());
        const std::size_t triangles = expected.getIndexCount() / 3;
        const std::size_t width = expectedSums.size() / triangles;
        std::vector<bool> taken(triangles, false);
        for (std::size_t triangle = 0; triangle < triangles; ++triangle) {
            const std::span<const float> source = std::span(expectedSums).subspan(triangle * width, width);
            bool found = false;
            for (std::size_t place = 0; place < triangles && !found; ++place) {
                const std::span<const float> copy = std::span(sums).subspan(place * width, width);
                found = !taken[place] && std::ranges::equal(copy, source, [distance](float left, float right) { return std::abs(left - right) <= distance; });
                taken[place] = taken[place] || found;
            }

            EXPECT_TRUE(found) << "The file lost triangle " << triangle << ".";
        }
    }

    static void expectNear(const math::Color& actual, const math::Color& expected) {
        expectNear(std::vector<float>{actual.r, actual.g, actual.b, actual.a}, std::vector<float>{expected.r, expected.g, expected.b, expected.a});
    }

    // Expects the nodes to have the same names, besides those that name a node by its place in its file, and the same places, data, cameras, lights, copies and morph weights, with those of their children.
    void expectSame(const nodes3d::Node3D& actual, const nodes3d::Node3D& expected) {
        SCOPED_TRACE(expected.getPath());
        const std::string& name = expected.getName();
        EXPECT_TRUE(name.starts_with("/nodes/") ? actual.getName().starts_with("/nodes/") : actual.getName() == name) << actual.getName();
        EXPECT_EQ(actual.getData(), expected.getData());
        EXPECT_EQ(actual.isVisible(), expected.isVisible());
        expectNear(actual.getWorldMatrix().values, expected.getWorldMatrix().values);
        expectSameCamera(actual.findComponent(graphics().getCameraType()), expected.findComponent(graphics().getCameraType()));
        expectSameLight(actual.findComponent(graphics().getLightType()), expected.findComponent(graphics().getLightType()));
        expectSameMesh(actual.findComponent(graphics().getMeshType()), expected.findComponent(graphics().getMeshType()));

        const std::vector<nodes3d::Node3D> children = actual.getChildren();
        const std::vector<nodes3d::Node3D> expectedChildren = expected.getChildren();
        ASSERT_EQ(children.size(), expectedChildren.size());
        for (std::size_t child = 0; child < children.size(); ++child) {
            expectSame(children[child], expectedChildren[child]);
        }
    }

    void expectSameCamera(const nodes::Component& actual, const nodes::Component& expected) {
        ASSERT_EQ(actual.isValid(), expected.isValid());
        if (!expected.isValid()) {
            return;
        }

        const Camera3D camera = graphics().getCamera(actual);
        const Camera3D source = graphics().getCamera(expected);
        EXPECT_EQ(camera.projection, source.projection);
        EXPECT_FLOAT_EQ(camera.fieldOfView, source.fieldOfView);
        EXPECT_FLOAT_EQ(camera.orthographicSize, source.orthographicSize);
        EXPECT_FLOAT_EQ(camera.nearPlane, source.nearPlane);
        EXPECT_FLOAT_EQ(camera.farPlane, source.farPlane);
    }

    void expectSameLight(const nodes::Component& actual, const nodes::Component& expected) {
        ASSERT_EQ(actual.isValid(), expected.isValid());
        if (!expected.isValid()) {
            return;
        }

        const lighting3d::Light3D light = graphics().getLight(actual);
        const lighting3d::Light3D source = graphics().getLight(expected);
        EXPECT_EQ(light.type, source.type);
        EXPECT_FLOAT_EQ(light.intensity, source.intensity);
        EXPECT_FLOAT_EQ(light.range, source.range);
        EXPECT_FLOAT_EQ(light.innerConeAngle, source.innerConeAngle);
        EXPECT_FLOAT_EQ(light.outerConeAngle, source.outerConeAngle);
        expectNear(light.color, source.color);
    }

    void expectSameMesh(const nodes::Component& actual, const nodes::Component& expected) {
        ASSERT_EQ(actual.isValid(), expected.isValid());
        if (!expected.isValid()) {
            return;
        }

        expectNear(graphics().getMorphWeights(actual), graphics().getMorphWeights(expected));
        ASSERT_EQ(graphics().isBatched(actual), graphics().isBatched(expected));
        if (!graphics().isBatched(expected)) {
            return;
        }

        const std::span<const math::Mat4> copies = graphics().getBatch(actual);
        const std::span<const math::Mat4> sources = graphics().getBatch(expected);
        ASSERT_EQ(copies.size(), sources.size());
        for (std::size_t copy = 0; copy < copies.size(); ++copy) {
            expectNear(copies[copy].values, sources[copy].values);
        }
    }

    test::EngineFixture app{getFiles()};
    core::LifetimeSource lifetime;
};

// The file of a copy gives back its nodes with their places, their data, their cameras and lights, the copies of a batch and the morph weights, under the name of the root of the copy.
TEST_F(ModelExport3DTest, KeepsTheNodesWithWhatTheyHold) {
    for (const char* const path : {"hierarchy.glb", "camera-light.gltf", "instancing.glb", "morph.glb"}) {
        SCOPED_TRACE(path);
        const Placed source = placeFile(path, {.position = {1.0F, 2.0F, 3.0F}});
        source.root.getChildren()[0].setData({{"price", 120}, {"fabric", "Linen"}});
        source.root.getChildren()[0].setVisible(false);
        const Placed copy = writeAndPlace(source);
        const std::vector<nodes3d::Node3D> roots = copy.root.getChildren();
        ASSERT_EQ(roots.size(), 1U);
        expectSame(roots[0], source.root);
    }
}

// A copy that the app squashes flat, as one that grows out of the ground starts, stays flat at its place and keeps nothing else out of the file.
TEST_F(ModelExport3DTest, KeepsTheCopiesThatAreSquashedFlat) {
    const Placed source = placeFile("instancing.glb");
    const nodes::Component batch = source.root.getChildren().at(0).findComponent(graphics().getMeshType());
    Copies3D copies;
    for (const math::Vec3 scale : {math::Vec3{2.0F, 0.0F, 3.0F}, math::Vec3{0.0F, 4.0F, 0.0F}, math::Vec3{}, math::Vec3{1.0F, 2.0F, 3.0F}}) {
        copies.transforms.push_back(math::Mat4::compose({1.0F, 2.0F, 3.0F}, math::Quat::fromAxisAngle({0.6F, 0.0F, 0.8F}, 0.7F), scale));
    }

    graphics().setBatch(batch, copies);
    const Placed copy = writeAndPlace(source);
    expectSame(copy.root.getChildren().at(0), source.root);
}

// A mesh without texture coordinates shows the first texel of every map, and its file holds the coordinates that glTF asks for, so it opens again.
TEST_F(ModelExport3DTest, OpensTheFileOfAMeshThatLacksTheCoordinatesOfItsMaps) {
    graphics::Device& device = app.engine().getGraphics();
    const Placed source = placeFile("instancing.glb");
    const nodes3d::Node3D single = source.root.find("Single");
    ASSERT_TRUE(single.isValid());

    const graphics::Image coat(1, 1, std::vector<std::uint8_t>(4, 255));
    const std::array<const graphics::Image*, 1> layers{&coat};
    Material3D::Options options;
    options.mapTexture = MapTexture3D::create(device, layers);
    options.clearcoat = 1.0F;
    options.clearcoatMap.layer = 0;
    MeshData3D triangle;
    triangle.positions = {{0.0F, 0.0F, 0.0F}, {1.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F}};
    graphics().setMesh(single.findComponent(graphics().getMeshType()), Mesh3D::create(device, triangle, {.keepData = true}), {Material3D::create(options)});

    const gltf::GltfDocument3D document = write({.world = source.world, .root = single});
    EXPECT_TRUE(document.meshes.at(0).primitives.at(0).findAttribute("TEXCOORD_0"));
}

// The mesh of a file keeps its triangles, its levels of detail and the options and images of its material, whatever files hold the images.
TEST_F(ModelExport3DTest, KeepsTheMeshesAndTheirMaterials) {
    struct Case {
        const char* path;
        ModelExport3D options{};
    };

    const std::vector<Case> cases{{.path = "lod.glb"}, {.path = "textured-materials.glb"}, {.path = "textured-materials.glb", .options = {.images = ModelExport3D::Images::Jpeg, .quality = 80}}, {.path = "textured-materials.glb", .options = {.images = ModelExport3D::Images::Ktx2}}, {.path = "transmission-volume.glb"}};
    for (const Case& entry : cases) {
        SCOPED_TRACE(entry.path);
        const Placed source = placeFile(entry.path);
        const Placed copy = writeAndPlace(source, entry.options);
        app.frames(1);
        ASSERT_EQ(getInstances(copy).meshes.size(), 1U);

        const RenderWorld3D::Instances copied = getInstances(copy);
        const RenderWorld3D::Instances placed = getInstances(source);
        const Mesh3D& mesh = copied.meshes[0];
        const Mesh3D& expected = placed.meshes[0];
        EXPECT_EQ(mesh.getIndexCount(), expected.getIndexCount());
        EXPECT_EQ(mesh.getBox(), expected.getBox());
        ASSERT_EQ(mesh.getLods().size(), expected.getLods().size());
        for (std::size_t level = 0; level < mesh.getLods().size(); ++level) {
            EXPECT_FLOAT_EQ(mesh.getLods()[level].screenSize, expected.getLods()[level].screenSize);
        }

        const Material3D::Options& material = copied.materials[0].at(0).getOptions();
        const Material3D::Options& options = placed.materials[0].at(0).getOptions();
        expectNear(material.baseColor, options.baseColor);
        EXPECT_FLOAT_EQ(material.metallic, options.metallic);
        EXPECT_FLOAT_EQ(material.roughness, options.roughness);
        EXPECT_FLOAT_EQ(material.transmission, options.transmission);
        EXPECT_FLOAT_EQ(material.thickness, options.thickness);
        EXPECT_FLOAT_EQ(material.attenuationDistance, options.attenuationDistance);
        EXPECT_EQ(material.baseColorTexture.isValid(), options.baseColorTexture.isValid());
        EXPECT_EQ(material.baseColorTexture.getWidth(), options.baseColorTexture.getWidth());
        EXPECT_EQ(material.normalTexture.getWidth(), options.normalTexture.getWidth());
        EXPECT_EQ(material.mapTexture.getLayers(), options.mapTexture.getLayers());
    }
}

// A room keeps its baked light in the file, in the names of extensions that no program has to know: the lightmaps of its material with the place of each mesh and each copy in them, the channel of the shadows of its lamp, and its probes with the scales that the app gave them.
TEST_F(ModelExport3DTest, KeepsTheBakedLight) {
    app.package().setFile("content/room.glb", test::GltfFiles::glb(makeBakedRoom()));
    const Placed source = placeFile("room.glb");
    const nodes3d::Node3D room = source.root.find("Room");
    lighting3d::LightProbeGrid3D grid = graphics().getLightProbeGrid(room.findComponent(graphics().getLightProbeGridType()));
    lighting3d::ReflectionProbe3D probe = graphics().getReflectionProbe(room.findComponent(graphics().getReflectionProbeType()));
    grid.intensity = 2.0F;
    probe.intensity = 0.5F;
    graphics().setLightProbeGrid(room.findComponent(graphics().getLightProbeGridType()), grid);
    graphics().setReflectionProbe(room.findComponent(graphics().getReflectionProbeType()), probe);

    for (const ModelExport3D& options : {ModelExport3D{}, ModelExport3D{.images = ModelExport3D::Images::Jpeg, .quantize = true, .compress = ModelExport3D::Compression::Meshopt}}) {
        SCOPED_TRACE(options.quantize);
        const gltf::GltfDocument3D document = write(source, options);
        for (const char* const extension : {"HAYLEN_light_probes", "HAYLEN_lightmap", "HAYLEN_reflection_probe"}) {
            EXPECT_EQ(std::ranges::count(document.extensionsUsed, extension), 1) << extension;
            EXPECT_EQ(std::ranges::count(document.extensionsRequired, extension), 0) << extension;
        }

        const Placed copy = writeAndPlace(source, options);
        app.frames(1);
        const RenderWorld3D::Instances instances = getInstances(copy);
        const RenderWorld3D::Instances expected = getInstances(source);
        ASSERT_EQ(instances.meshes.size(), 2U);
        for (std::size_t instance = 0; instance < instances.meshes.size(); ++instance) {
            EXPECT_EQ(instances.lightMapPlaces[instance], expected.lightMapPlaces[instance]);
            EXPECT_EQ(instances.batches[instance].copies.lightMapPlaces, expected.batches[instance].copies.lightMapPlaces);
        }

        const Material3D::Options& material = instances.materials[0].at(0).getOptions();
        EXPECT_EQ(material.lightMapRange, 4.5F);
        EXPECT_TRUE(material.lightMapBicubic);
        EXPECT_EQ(material.mapTexture.getLayers(), 3);
        for (const Material3D::Map* const map : {&material.lightMap, &material.lightMapDirection, &material.shadowMask}) {
            EXPECT_GE(map->layer, 0);
            EXPECT_EQ(map->transform.texCoord, 1);
        }

        const nodes3d::Node3D root = copy.root.getChildren().at(0);
        EXPECT_EQ(graphics().getLight(root.find("Lamp").findComponent(graphics().getLightType())).shadowMask, lighting3d::Light3D::ShadowMask::Blue);

        const lighting3d::LightProbeGrid3D baked = graphics().getLightProbeGrid(root.find("Room").findComponent(graphics().getLightProbeGridType()));
        EXPECT_EQ(baked.size, grid.size);
        EXPECT_EQ(baked.blendDistance, grid.blendDistance);
        ASSERT_TRUE(baked.probes);
        EXPECT_EQ(baked.probes->getHarmonics()[1].colors[2], (math::Vec3{66.0F, 68.0F, 70.0F}));
        EXPECT_TRUE(std::ranges::equal(baked.probes->getWeights(), grid.probes->getWeights()));

        const lighting3d::ReflectionProbe3D mirrored = graphics().getReflectionProbe(root.find("Room").findComponent(graphics().getReflectionProbeType()));
        EXPECT_EQ(mirrored.size, probe.size);
        EXPECT_EQ(mirrored.captureOffset, probe.captureOffset);
        EXPECT_EQ(mirrored.blendDistance, probe.blendDistance);
        ASSERT_TRUE(mirrored.environment);
        EXPECT_FLOAT_EQ(mirrored.environment->getOptions().intensity, 0.75F);
        EXPECT_EQ(mirrored.environment->getOptions().faces[5].getWidth(), 16);
    }
}

// A file whose vertices take fewer bits and whose data is compressed holds the same triangles, and names what a program needs to read it.
TEST_F(ModelExport3DTest, KeepsTheTrianglesInFewerBytes) {
    struct Case {
        ModelExport3D options{};
        std::set<std::string> required;
        float distance = 0.0F;
    };

    // Three corners each lose at most half a step of a signed byte, or of the ten bits of a normal of Draco.
    constexpr float kLost = 1.5F / 127.0F + kNear;
    const std::vector<Case> cases{{.options = {.quantize = true}, .required = {"KHR_mesh_quantization"}, .distance = kLost}, {.options = {.compress = ModelExport3D::Compression::Meshopt}, .required = {"KHR_meshopt_compression"}}, {.options = {.quantize = true, .compress = ModelExport3D::Compression::Meshopt}, .required = {"KHR_mesh_quantization", "KHR_meshopt_compression"}, .distance = kLost}, {.options = {.compress = ModelExport3D::Compression::Draco}, .required = {"KHR_draco_mesh_compression"}, .distance = kLost}};
    for (const char* const path : {"character-morph.glb", "textured-materials.glb"}) {
        const Placed source = placeFile(path);
        const ModelData3D expected = ModelData3D::fromGltfWithoutImages(write(source));
        for (const Case& entry : cases) {
            SCOPED_TRACE(std::string(path) + " " + *entry.required.rbegin());
            const gltf::GltfDocument3D document = write(source, entry.options);
            EXPECT_EQ(std::set<std::string>(document.extensionsRequired.begin(), document.extensionsRequired.end()), entry.required);
            const ModelData3D model = ModelData3D::fromGltfWithoutImages(document);
            ASSERT_EQ(model.meshes.size(), expected.meshes.size());
            for (std::size_t mesh = 0; mesh < model.meshes.size(); ++mesh) {
                expectSameTriangles(model.meshes[mesh].data, expected.meshes[mesh].data, entry.distance);
            }
        }
    }
}

// The clip of a file bends the joints and moves the morph targets of a character as the clip of its source does at every time, and what a bone holds hangs from that bone with every level of its detail.
TEST_F(ModelExport3DTest, KeepsTheMotionOfACharacter) {
    const Placed source = placeFile("character-morph.glb");
    const Placed copy = writeAndPlace(source);
    for (const float time : {0.0F, 0.2F, 0.5F, 0.9F}) {
        SCOPED_TRACE(time);
        hold(source, "Wave", time);
        hold(copy, "Wave", time);
        app.frames(1);
        ASSERT_EQ(getInstances(copy).palettes.size(), 1U);
        ASSERT_FALSE(getInstances(source).palettes[0].empty());
        expectNear(getInstances(copy).palettes[0], getInstances(source).palettes[0]);
        expectNear(getInstances(copy).morphWeights[0], getInstances(source).morphWeights[0]);
    }

    const Placed rack = placeFile("lod.glb");
    app.frames(1);
    const Mesh3D blade = getInstances(rack).meshes[0];
    const nodes3d::Node3D sword = source.root.add({.name = "Sword"});
    graphics().setMesh(sword.addComponent(graphics().getMeshType()), blade, getInstances(rack).materials[0]);
    static_cast<void>(sword.addComponent(app.engine().getService<animation3d::Animation3DPlugin>().getBoneAttachmentType(), {{"bone", "Head"}, {"offsetPosition", {0.0F, 0.5F, 0.0F}}}));
    const gltf::GltfDocument3D document = write(source);
    const auto held = std::ranges::find(document.nodes, "Sword", &gltf::GltfNode3D::name);
    ASSERT_NE(held, document.nodes.end());
    ASSERT_TRUE(held->parent);
    EXPECT_EQ(document.nodes[*held->parent].name, "Head");
    EXPECT_EQ(held->translation, (math::Vec3{0.0F, 0.5F, 0.0F}));
    ASSERT_FALSE(held->lods.empty());
    for (const std::size_t level : held->lods) {
        EXPECT_EQ(document.nodes[level].translation, held->translation);
    }
}

// The clip of a file moves the light, the camera and the material that the clip of its source moves.
TEST_F(ModelExport3DTest, KeepsTheMotionOfWhatTheNodesHold) {
    const Placed source = placeFile("animation-pointer.glb");
    const Placed copy = writeAndPlace(source);
    hold(copy, "Glow", 0.5F);
    app.frames(1);

    const nodes3d::Node3D root = copy.root.getChildren().at(0);
    EXPECT_FLOAT_EQ(root.find("Sign").getPosition().y, 1.0F);
    EXPECT_FLOAT_EQ(graphics().getLight(root.find("Lamp").findComponent(graphics().getLightType())).intensity, 20.0F);
    EXPECT_FLOAT_EQ(graphics().getCamera(root.find("Lens").findComponent(graphics().getCameraType())).fieldOfView, 1.0F);
    const RenderWorld3D::Instances copied = getInstances(copy);
    ASSERT_EQ(copied.materials.size(), 1U);
    const Material3D::Options& material = copied.materials[0].at(0).getOptions();
    EXPECT_NEAR(material.baseColor.getLinear().r, 0.5F, kNear);
    EXPECT_NEAR(material.baseColor.getLinear().b, 0.5F, kNear);
    EXPECT_FLOAT_EQ(material.baseColorTransform.offset.x, 0.25F);

    hold(copy, "Glow", 1.0F);
    app.frames(1);
    EXPECT_FALSE(root.find("Sign").isVisible());
}

} // namespace haylen::graphics3d
