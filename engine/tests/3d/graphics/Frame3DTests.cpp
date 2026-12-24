#include <gtest/gtest.h>

#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "haylen/3d/animation/Animation3DPlugin.hpp"
#include "haylen/3d/animation/Animator3D.hpp"
#include "haylen/3d/animation/Clip3D.hpp"
#include "haylen/3d/animation/MorphTargets3D.hpp"
#include "haylen/3d/animation/Pose3D.hpp"
#include "haylen/3d/animation/Skeleton3D.hpp"
#include "haylen/3d/animation/Skin3D.hpp"
#include "haylen/3d/animation/SkinWeights3D.hpp"
#include "haylen/3d/animation/Skinning3D.hpp"
#include "haylen/3d/gltf/AccessorReader3D.hpp"
#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/3d/gltf/GltfMesh3D.hpp"
#include "haylen/3d/gltf/GltfReader3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/MeshInstance3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/3d/physics/Physics3DPlugin.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Scene.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/ComponentType.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "support/AllocationTracker.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"
#include "support/GltfFiles.hpp"

namespace haylen::graphics3d {

// Plays one frame of 3D the way an app runs it through the plugins of 3D together: a tree of nodes whose meshes the scene places in a render world, a skinned character and a quad of morph targets that animators play, boxes of a physics world that move their nodes, and lights that cast shadows, drawn through a camera.
class Frame3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        ASSERT_TRUE(fixture.readShaders3D());
    }

    // The scene of the app: it steps the physics world in the fixed steps and moves the nodes of the boxes to their bodies, bends the meshes of the character and the quad by what the animators played in the update, and places every mesh at its node and draws the world in the render.
    class PlayingScene final : public core::Scene {
      public:
        explicit PlayingScene(Frame3DTest& source) : frame(source) {}

        void fixedUpdate(core::Engine&, float stepSeconds) override {
            frame.step(stepSeconds);
        }
        void update(core::Engine& engine, float) override {
            frame.deform(engine.getGraphics());
        }
        void render(core::Engine& engine) override {
            frame.draw(engine);
        }

      private:
        Frame3DTest& frame;
    };

    // The frames that grow every pool before a measure, and the frames that a measure counts.
    static constexpr int kWarmUpFrames = 60;
    static constexpr int kMeasuredFrames = 10;
    static constexpr int kBoxes = 8;

    // The clips play fast enough that they wrap within the measured frames, so the frames that repeat include the turn of a loop.
    static constexpr float kClipSpeed = 8.0F;

    // Plays the scene until every pool grew, and returns what the frames after that allocate on the frame thread.
    std::size_t measure(std::shared_ptr<core::Scene> scene) {
        fixture.engine().getService<core::SceneManager>().replace(std::move(scene));
        fixture.frames(kWarmUpFrames);
        const test::AllocationTracker tracker;
        fixture.frames(kMeasuredFrames);
        return tracker.getTotal();
    }

    void build() {
        const std::unique_ptr<io::Package> files = io::Package::openDirectory(test::GltfFiles::getFolder());
        nodesWorld = fixture.engine().getService<nodes::NodesPlugin>().createWorld();
        tree = nodesWorld->getTree<nodes3d::NodeTree3D>();
        addBoxes();
        addCharacter(gltf::GltfReader3D::read(*files, "character.glb"));
        addFace(gltf::GltfReader3D::read(*files, "morph.glb"));

        static_cast<void>(world->addLight({.direction = {1.0F, -1.0F, -1.0F}, .castsShadows = true}));
        static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Spot, .position = {0.0F, 4.0F, 3.0F}, .direction = {0.0F, -1.0F, -1.0F}, .castsShadows = true}));
        for (int index = 0; index < 4; ++index) {
            static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Point, .position = {static_cast<float>(index) * 2.0F - 3.0F, 1.5F, 1.0F}, .range = 4.0F}));
        }

        camera.position = {0.0F, 4.0F, 9.0F};
        camera.lookAt({0.0F, 0.5F, 0.0F});
    }

    // A floor without friction, and boxes that spin on it without end, each moving its node from its body.
    void addBoxes() {
        physics3d::Physics3DPlugin& physics = fixture.engine().getService<physics3d::Physics3DPlugin>();
        physicsWorld = physics.createWorld(*nodesWorld, physics.getDefaultSettings());
        const math::Vec3 floorSize{20.0F, 1.0F, 20.0F};
        const std::shared_ptr<const physics3d::CollisionShape3D> floorShape = physics.createShape({.geometry = physics3d::CollisionShape3D::Box{.size = floorSize}});
        static_cast<void>(physicsWorld->addBody({.type = physics3d::Body3D::Type::Static, .shape = floorShape, .position = {0.0F, -0.5F, 0.0F}, .friction = 0.0F}));
        const Mesh3D floorMesh = Mesh3D::create(fixture.engine().getGraphics(), cube(floorSize));
        static_cast<void>(world->add({.mesh = floorMesh, .materials = {material}, .transform = math::Mat4::compose({0.0F, -0.5F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));

        const math::Vec3 boxSize{0.6F, 0.6F, 0.6F};
        const std::shared_ptr<const physics3d::CollisionShape3D> boxShape = physics.createShape({.geometry = physics3d::CollisionShape3D::Box{.size = boxSize}});
        const Mesh3D boxMesh = Mesh3D::create(fixture.engine().getGraphics(), cube(boxSize));
        for (int index = 0; index < kBoxes; ++index) {
            const math::Vec3 position{static_cast<float>(index) - 3.5F, boxSize.y * 0.5F, -2.0F};
            const math::Vec3 spin{0.0F, 1.0F + static_cast<float>(index) * 0.25F, 0.0F};
            bodies.push_back(physicsWorld->addBody({.shape = boxShape, .position = position, .angularVelocity = spin, .linearDamping = 0.0F, .angularDamping = 0.0F, .friction = 0.0F, .frictionCombine = physics3d::Body3D::CombineRule::Minimum, .sleepEnabled = false}));
            boxNodes.push_back(tree->add({.name = "Box", .position = position}));
            place(boxNodes.back(), boxMesh);
        }

        bodyTransforms.resize(bodies.size() * physics3d::PhysicsWorld3D::kTransformFloats);
    }

    // The skinned column of the test files, whose animator plays the clip of the file on its skeleton.
    void addCharacter(const gltf::GltfDocument3D& document) {
        const auto skeleton = std::make_shared<const animation3d::Skeleton3D>(animation3d::Skeleton3D::fromGltf(document, 0));
        skin.emplace(animation3d::Skin3D::fromGltf(document, 0, skeleton));
        skinWeights.emplace(animation3d::SkinWeights3D::fromGltf(document, 0, 0, skin->getJointCount(), 4));
        palette.resize(skin->getJointCount());

        const MeshData3D data = meshOf(document);
        restPositions = data.positions;
        skinned.positions = data.positions;
        characterMesh = Mesh3D::create(fixture.engine().getGraphics(), data, {.dynamic = true});

        // The bounds hold every pose of the clip, so culling never depends on where the bones are.
        characterMesh.setBounds({.min = {-2.0F, -1.0F, -2.0F}, .max = {2.0F, 4.0F, 2.0F}});

        const nodes3d::Node3D node = tree->add({.name = "Character", .position = {-2.0F, 0.0F, 1.0F}});
        character.emplace(node.addComponent(getAnimatorType(), {{"clip", "Wave"}, {"speed", kClipSpeed}}));
        character->setSkeleton(skeleton);
        character->addClip(std::make_shared<const animation3d::Clip3D>(animation3d::Clip3D::fromGltf(document, 0)));
        place(node, characterMesh);
    }

    // The quad of morph targets of the test files, whose animator plays the weights of its unnamed clip under a name of its own.
    void addFace(const gltf::GltfDocument3D& document) {
        const auto clip = std::make_shared<const animation3d::Clip3D>(animation3d::Clip3D::fromGltf(document, 0).renamed("blink"));
        weightsOffset = clip->getValueOffset(clip->findTrack("Quad", "weights").value());
        morph.emplace(animation3d::MorphTargets3D::fromGltf(document, 0, 0));

        const MeshData3D data = meshOf(document);
        basePositions = data.positions;
        baseNormals = data.normals;
        morphed.positions = data.positions;
        morphed.normals = data.normals;
        quadMesh = Mesh3D::create(fixture.engine().getGraphics(), data, {.dynamic = true});
        quadMesh.setBounds({.min = {-1.0F, -1.0F, -1.0F}, .max = {2.0F, 2.0F, 2.0F}});

        const nodes3d::Node3D node = tree->add({.name = "Quad", .position = {2.0F, 1.0F, 1.0F}});
        face.emplace(node.addComponent(getAnimatorType(), {{"clip", "blink"}, {"speed", kClipSpeed}}));
        face->addClip(clip);
        place(node, quadMesh);
    }

    // Adds an instance of the mesh that the scene places at the node in every frame.
    void place(const nodes3d::Node3D& node, const Mesh3D& mesh) {
        const math::Mat4 transform = node.getWorldMatrix();
        placedInstances.push_back(world->add({.mesh = mesh, .materials = {material}, .transform = transform}));
        placedNodes.push_back(node);
        placedMatrices.push_back(transform);
    }

    void step(float stepSeconds) {
        physicsWorld->step(stepSeconds);
        physicsWorld->readTransforms(bodies, bodyTransforms);
        tree->writeTransforms(boxNodes, bodyTransforms);
    }

    void deform(graphics::Device& device) {
        skin->computePalette(*character->getPose(), palette);
        animation3d::Skinning3D::applyLinear(*skinWeights, palette, {.positions = restPositions, .skinnedPositions = skinned.positions});
        characterMesh.updateVertices(device, skinned, 0);

        const std::span<const float> weights = face->getValues().subspan(weightsOffset, morph->getTargetCount());
        morph->apply(weights, {.positions = basePositions, .normals = baseNormals, .morphedPositions = morphed.positions, .morphedNormals = morphed.normals});
        quadMesh.updateVertices(device, morphed, 0);
    }

    void draw(core::Engine& engine) {
        for (std::size_t index = 0; index < placedNodes.size(); ++index) {
            placedMatrices[index] = placedNodes[index].getWorldMatrix();
        }

        world->setTransforms(placedInstances, placedMatrices);
        engine.getService<graphics3d::Renderer3D>().render(world, camera);
    }

    [[nodiscard]] std::shared_ptr<const nodes::ComponentType> getAnimatorType() {
        return fixture.engine().getService<animation3d::Animation3DPlugin>().getAnimatorType();
    }

    [[nodiscard]] Renderer3D& getRenderer() {
        return fixture.engine().getService<graphics3d::Renderer3D>();
    }

    // A box of the size around its center, whose faces share its eight corners.
    [[nodiscard]] static MeshData3D cube(math::Vec3 size) {
        const math::Vec3 half{size.x * 0.5F, size.y * 0.5F, size.z * 0.5F};
        MeshData3D data;
        for (int corner = 0; corner < 8; ++corner) {
            data.positions.push_back({(corner & 1) != 0 ? half.x : -half.x, (corner & 2) != 0 ? half.y : -half.y, (corner & 4) != 0 ? half.z : -half.z});
        }

        data.indices = {0, 2, 1, 1, 2, 3, 4, 5, 6, 5, 7, 6, 0, 1, 4, 1, 5, 4, 2, 6, 3, 3, 6, 7, 0, 4, 2, 2, 4, 6, 1, 3, 5, 3, 7, 5};
        return data;
    }

    // The vertices and triangles of the first primitive of the first mesh of a file, with its normals when it has them.
    [[nodiscard]] static MeshData3D meshOf(const gltf::GltfDocument3D& document) {
        const gltf::GltfMesh3D::Primitive& primitive = document.meshes.at(0).primitives.at(0);
        MeshData3D data;
        data.positions = vectorsOf(gltf::AccessorReader3D::readFloats(document, primitive.findAttribute("POSITION").value()));
        if (const std::optional<std::size_t> normals = primitive.findAttribute("NORMAL")) {
            data.normals = vectorsOf(gltf::AccessorReader3D::readFloats(document, *normals));
        }

        data.indices = gltf::AccessorReader3D::readUnsigned(document, primitive.indices.value());
        return data;
    }

    [[nodiscard]] static std::vector<math::Vec3> vectorsOf(std::span<const float> values) {
        std::vector<math::Vec3> vectors;
        for (std::size_t index = 0; index + 2 < values.size(); index += 3) {
            vectors.push_back({values[index], values[index + 1], values[index + 2]});
        }

        return vectors;
    }

    test::EngineFixture fixture;
    std::shared_ptr<RenderWorld3D> world = std::make_shared<RenderWorld3D>();
    Material3D material = Material3D::create();
    Camera3D camera;
    std::shared_ptr<nodes::World> nodesWorld;
    std::shared_ptr<nodes3d::NodeTree3D> tree;

    // The meshes that follow nodes, with the matrices that each frame reads from the nodes.
    std::vector<nodes3d::Node3D> placedNodes;
    std::vector<MeshInstance3D> placedInstances;
    std::vector<math::Mat4> placedMatrices;

    std::shared_ptr<physics3d::PhysicsWorld3D> physicsWorld;
    std::vector<physics3d::Body3D> bodies;
    std::vector<nodes3d::Node3D> boxNodes;
    std::vector<float> bodyTransforms;

    std::optional<animation3d::Animator3D> character;
    std::optional<animation3d::Skin3D> skin;
    std::optional<animation3d::SkinWeights3D> skinWeights;
    std::vector<math::Mat4> palette;
    std::vector<math::Vec3> restPositions;
    MeshData3D skinned;
    Mesh3D characterMesh;

    std::optional<animation3d::Animator3D> face;
    std::optional<animation3d::MorphTargets3D> morph;
    std::size_t weightsOffset = 0;
    std::vector<math::Vec3> basePositions;
    std::vector<math::Vec3> baseNormals;
    MeshData3D morphed;
    Mesh3D quadMesh;
};

// Once every pool grew, a frame that steps the physics, plays the animators, bends the skinned and morphed meshes, moves the nodes and draws them with lights that cast shadows, as the frame before did, allocates no more than an empty frame.
TEST_F(Frame3DTest, PlaysAFrameOfEveryPartOf3DWithoutAllocating) {
    const std::size_t empty = measure(std::make_shared<test::DrawingScene>([](core::Engine&) {}));
    build();
    ASSERT_NE(character->getPose(), nullptr);
    const std::size_t played = measure(std::make_shared<PlayingScene>(*this));
    EXPECT_EQ(played, empty);

    EXPECT_TRUE(character->isPlaying());
    EXPECT_TRUE(face->isPlaying());
    EXPECT_EQ(physicsWorld->getStats().activeBodies, kBoxes);
    EXPECT_GT(getRenderer().getStats().shadowTiles, 0U);
}

} // namespace haylen::graphics3d
