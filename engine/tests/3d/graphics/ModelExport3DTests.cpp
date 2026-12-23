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
#include "haylen/3d/gltf/Document.hpp"
#include "haylen/3d/gltf/Node.hpp"
#include "haylen/3d/gltf/Reader.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/Model3D.hpp"
#include "haylen/3d/graphics/ModelData3D.hpp"
#include "haylen/3d/graphics/ModelExport3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeProperties3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/graphics/ImageDecoders.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Mat4.hpp"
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
    [[nodiscard]] gltf::Document write(const Placed& source, const ModelExport3D& options = {}) {
        std::optional<std::vector<std::uint8_t>> file;
        std::string failure;
        bool done = false;
        // clang-format off
        graphics().encodeModel(app.engine(), std::span(&source.root, 1), options, [&](std::optional<std::vector<std::uint8_t>> bytes, const std::string& error) {
            file = std::move(bytes);
            failure = error;
            done = true;
        }, lifetime.getLifetime());
        // clang-format on
        if (!app.frameUntil([&done] { return done; }) || !file) {
            throw std::runtime_error("The export wrote no file. " + failure);
        }

        return gltf::Reader::read(*file, "export.glb");
    }

    // Writes the copy into a file and places the model that the file gives.
    [[nodiscard]] Placed writeAndPlace(const Placed& source, const ModelExport3D& options = {}) {
        const graphics::ImageDecoders decoders;
        const gltf::Document document = write(source, options);
        return place(graphics().createModel(app.engine().getGraphics(), ModelData3D::fromGltf(document, app.engine().getGraphics().getGpu().getCapabilities(), decoders, {})));
    }

    [[nodiscard]] RenderWorld3D::Instances getInstances(const Placed& placed) {
        return graphics().getRenderWorld(*placed.world)->getInstances();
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
            const gltf::Document document = write(source, entry.options);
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
    const gltf::Document document = write(source);
    const auto held = std::ranges::find(document.nodes, "Sword", &gltf::Node::name);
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
