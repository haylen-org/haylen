#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "gpu/NullDevice.hpp"
#include "haylen/3d/animation/Clip3D.hpp"
#include "haylen/3d/animation/Pose3D.hpp"
#include "haylen/3d/animation/PoseSampler3D.hpp"
#include "haylen/3d/animation/SkinWeights3D.hpp"
#include "haylen/3d/animation/Track3D.hpp"
#include "haylen/3d/gltf/GltfReader3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/MeshTools3D.hpp"
#include "haylen/3d/graphics/ModelData3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/3d/graphics/VertexAnimation3D.hpp"
#include "haylen/3d/graphics/VertexAnimationBaker3D.hpp"
#include "haylen/3d/graphics/VertexAnimationData3D.hpp"
#include "haylen/animation/Interpolation.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"
#include "support/GltfFiles.hpp"

namespace haylen::graphics3d {

// Bakes the clips of models into the frames that the vertex stage of a crowd reads, keeps them in files and gives them to the materials and the instances that play them.
class VertexAnimation3DTest : public ::testing::Test {
  protected:
    using Track = animation3d::Track3D;

    [[nodiscard]] static ModelData3D read(const std::string& path) {
        const std::unique_ptr<io::Package> files = io::Package::openDirectory(test::GltfFiles::getFolder());
        return ModelData3D::fromGltfWithoutImages(gltf::GltfReader3D::read(*files, path));
    }

    // A triangle on the plane of `z` whose corners stand one meter apart, with normals toward the viewer.
    [[nodiscard]] static MeshData3D triangle() {
        MeshData3D mesh;
        mesh.positions = {{0.0F, 0.0F, 0.0F}, {1.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F}};
        mesh.normals.assign(3, {0.0F, 0.0F, 1.0F});
        mesh.indices = {0, 1, 2};
        mesh.recomputeBounds();
        return mesh;
    }

    // A model of a body that stands still, a hat over it that the clip `Lift` raises by two meters in one second and a flag that the clip hides in its second half, where the hat and the body share the material 1 and the flag has none.
    [[nodiscard]] static ModelData3D person() {
        ModelData3D model;
        model.file = "models/person.glb";
        model.meshes = {{.data = triangle(), .materials = {1}}, {.data = triangle(), .materials = {std::nullopt}}};
        model.nodes = {
            {.name = "Person", .children = {1, 2, 3}, .transform = {.position = {10.0F, 0.0F, 0.0F}}},
            {.name = "Body", .parent = 0, .mesh = 0},
            {.name = "Flag", .parent = 0, .transform = {.position = {0.0F, 0.0F, 3.0F}}, .mesh = 1},
            {.name = "Hat", .parent = 0, .transform = {.position = {0.0F, 1.0F, 0.0F}}, .mesh = 0},
        };
        model.scenes = {{.name = "scene 0", .roots = {0}}};
        const Track lift({.target = "Hat", .property = "position", .type = Track::Type::Vec3, .times = {0.0F, 1.0F}, .values = {0.0F, 1.0F, 0.0F, 0.0F, 3.0F, 0.0F}});
        const Track hide({.target = "Flag", .property = "visible", .type = Track::Type::Boolean, .interpolation = animation::Interpolation::Step, .times = {0.0F, 0.5F}, .values = {1.0F, 0.0F}});
        const Track turn({.target = "Person", .property = "scale", .type = Track::Type::Vec3, .times = {0.0F, 0.5F}, .values = {1.0F, 1.0F, 1.0F, 2.0F, 2.0F, 2.0F}});
        model.clips = {std::make_shared<const animation3d::Clip3D>(animation3d::Clip3D({.name = "Lift", .tracks = {lift, hide}})), std::make_shared<const animation3d::Clip3D>(animation3d::Clip3D({.name = "Grow", .tracks = {turn}}))};
        return model;
    }

    // Two clips of the triangle, `Rise`, whose four frames each raise it by one meter and that loops, and `Fall`, whose two frames drop it by two meters and that holds its end.
    [[nodiscard]] static VertexAnimationData3D riseAndFall() {
        const MeshData3D mesh = triangle();
        // clang-format off
        const auto raised = [&mesh](float height) {
            VertexAnimationData3D::Frame frame = VertexAnimationData3D::Frame::fromMesh(mesh);
            for (math::Vec3& position : frame.positions) {
                position.y += height;
            }
            return frame;
        };
        // clang-format on

        const std::vector<VertexAnimationData3D::Sequence> clips{{.name = "Rise", .framesPerSecond = 4.0F, .frames = {raised(0.0F), raised(1.0F), raised(2.0F), raised(3.0F)}}, {.name = "Fall", .framesPerSecond = 2.0F, .loop = false, .frames = {raised(2.0F), raised(0.0F)}}};
        return VertexAnimationData3D::fromFrames(mesh, clips);
    }

    // The bind mesh of a model of one skinned mesh as its skeleton and its morph weights bend it at the seconds of its clip.
    [[nodiscard]] static MeshData3D bend(const ModelData3D& model, float seconds, const std::vector<float>& weights) {
        animation3d::Pose3D pose(model.skeleton);
        const animation3d::PoseSampler3D sampler(model.clips.front(), model.skeleton);
        std::vector<std::size_t> cursors(sampler.getBoundTrackCount());
        sampler.sample(seconds, pose.getLocalTransforms(), cursors);
        pose.computeModelMatrices();
        std::vector<math::Mat4> palette(model.skins.front()->getJointCount());
        model.skins.front()->computePalette(pose, palette);
        return MeshTools3D::pose(model.meshes.front().data, weights, model.meshes.front().skinWeights.value(), palette);
    }

    static void expectNear(math::Vec3 value, math::Vec3 expected, float tolerance) {
        EXPECT_NEAR(value.x, expected.x, tolerance);
        EXPECT_NEAR(value.y, expected.y, tolerance);
        EXPECT_NEAR(value.z, expected.z, tolerance);
    }

    // The message of the invalid argument that a call throws.
    [[nodiscard]] static std::string failure(const std::function<void()>& call) {
        try {
            call();
        } catch (const std::invalid_argument& error) {
            return error.what();
        }

        ADD_FAILURE() << "The call threw no invalid argument.";
        return {};
    }

    // The step of a place in the box around every frame and the most that a packed place moves.
    static constexpr float kPlace = 1e-3F;
};

// The frames of a character hold its vertices where its skeleton and its morph targets bend them, within the steps of a place and of a direction, and the box holds every frame.
TEST_F(VertexAnimation3DTest, BakesTheSkinAndTheMorphTargetsOfACharacter) {
    for (const auto& [file, weights] : {std::pair{"character.glb", std::vector<float>{}}, std::pair{"character-morph.glb", std::vector<float>{1.0F}}}) {
        SCOPED_TRACE(file);
        const ModelData3D model = read(file);
        const VertexAnimationData3D animation = VertexAnimationBaker3D::bake(model, {.framesPerSecond = 20.0F});
        ASSERT_EQ(animation.getClips().size(), 1U);
        EXPECT_EQ(animation.getClips()[0].name, "Wave");
        EXPECT_NEAR(animation.getClips()[0].getDuration(), model.clips[0]->getDuration(), 1e-4F);

        const MeshData3D bent = bend(model, 0.5F, weights);
        ASSERT_EQ(animation.getMesh().getVertexCount(), bent.getVertexCount());
        for (std::size_t vertex = 0; vertex < bent.getVertexCount(); ++vertex) {
            const VertexAnimationData3D::Vertex sampled = animation.sample(0, 0.5F, vertex);
            expectNear(sampled.position, bent.positions[vertex], kPlace);
            if (!bent.normals.empty()) {
                EXPECT_GT(math::Vec3::dot(sampled.normal, bent.normals[vertex]), 0.999F);
            }

            EXPECT_TRUE(animation.getBox().contains(sampled.position));
        }

        EXPECT_TRUE(animation.getMesh().joints.empty());
        EXPECT_TRUE(animation.getMesh().morphTargets.empty());
    }
}

// A mesh of 8 influences for each vertex, which keeps its weights beside its data, bakes the same frames as the mesh of 4 that it equals, since the file gives each vertex at most three of them in its two sets, which the mesh keeps first, the largest before the others.
TEST_F(VertexAnimation3DTest, BakesAMeshOfEightInfluences) {
    ModelData3D model = read("character.glb");
    const VertexAnimationData3D eight = VertexAnimationBaker3D::bake(model, {.framesPerSecond = 10.0F});

    ModelData3D::Mesh& mesh = model.meshes[0];
    ASSERT_TRUE(mesh.skinWeights.has_value());
    ASSERT_EQ(mesh.skinWeights->getJoints().size(), mesh.data.getVertexCount() * 8);
    for (std::size_t first = 0; first < mesh.skinWeights->getJoints().size(); first += 8) {
        const std::span<const std::uint16_t> joints = mesh.skinWeights->getJoints().subspan(first, 8);
        const std::span<const float> weights = mesh.skinWeights->getWeights().subspan(first, 8);
        ASSERT_NEAR(weights[0] + weights[1] + weights[2], 1.0F, 1e-5F);
        mesh.data.joints.push_back({joints[0], joints[1], joints[2], 0});
        mesh.data.weights.push_back({weights[0], weights[1], weights[2], 0.0F});
    }

    mesh.skinWeights.reset();
    const VertexAnimationData3D four = VertexAnimationBaker3D::bake(model, {.framesPerSecond = 10.0F});
    for (std::size_t vertex = 0; vertex < mesh.data.getVertexCount(); ++vertex) {
        expectNear(eight.sample(0, 0.5F, vertex).position, four.sample(0, 0.5F, vertex).position, kPlace);
    }
}

// The tracks of a clip move, scale and hide the nodes of the model, a hidden mesh shrinks to one point, whose triangles draw nothing, and the triangles of one material draw through one slot.
TEST_F(VertexAnimation3DTest, BakesTheNodesThatAClipMovesAndHides) {
    const VertexAnimationData3D animation = VertexAnimationBaker3D::bake(person(), {.framesPerSecond = 10.0F});
    ASSERT_EQ(animation.getClips().size(), 2U);
    ASSERT_EQ(animation.getMesh().getVertexCount(), 9U);
    constexpr std::size_t kFlag = 3;
    constexpr std::size_t kHat = 6;

    expectNear(animation.sample(0, 0.0F, 0).position, {10.0F, 0.0F, 0.0F}, kPlace);
    expectNear(animation.sample(0, 0.5F, 0).position, {10.0F, 0.0F, 0.0F}, kPlace);
    expectNear(animation.sample(0, 0.0F, kHat).position, {10.0F, 1.0F, 0.0F}, kPlace);
    expectNear(animation.sample(0, 0.55F, kHat).position, {10.0F, 2.1F, 0.0F}, kPlace);
    expectNear(animation.sample(0, 0.4F, kFlag + 1).position, {11.0F, 0.0F, 3.0F}, kPlace);
    for (std::size_t corner = 0; corner < 3; ++corner) {
        expectNear(animation.sample(0, 0.6F, kFlag + corner).position, {10.0F, 0.0F, 3.0F}, kPlace);
    }

    // The second clip scales the root, and every node stays where it rests in what the clip leaves alone.
    expectNear(animation.sample(1, 0.25F, kHat + 1).position, {11.5F, 1.5F, 0.0F}, kPlace);

    ASSERT_EQ(animation.getMesh().submeshes.size(), 2U);
    EXPECT_EQ(animation.getMesh().submeshes[0].indexCount, 6U);
    EXPECT_EQ(animation.getMesh().submeshes[1].indexCount, 3U);
    EXPECT_EQ(std::vector(animation.getMaterials().begin(), animation.getMaterials().end()), (std::vector<std::optional<std::size_t>>{1, std::nullopt}));
}

// One node bakes with the place where it rests as its origin, the clips come in the order of their names and a clip that holds its last frame keeps that frame.
TEST_F(VertexAnimation3DTest, BakesOneNodeWithTheClipsThatItIsAskedFor) {
    const VertexAnimationData3D animation = VertexAnimationBaker3D::bake(person(), {.node = "Hat", .clips = {"Grow", "Lift"}, .heldClips = {"Lift"}, .framesPerSecond = 10.0F});
    ASSERT_EQ(animation.getClips().size(), 2U);
    EXPECT_EQ(animation.getClips()[0].name, "Grow");
    EXPECT_TRUE(animation.getClips()[0].loop);
    EXPECT_EQ(animation.getClips()[0].frameCount, 5U);
    EXPECT_FALSE(animation.getClips()[1].loop);
    EXPECT_EQ(animation.getClips()[1].frameCount, 11U);
    EXPECT_NEAR(animation.getClips()[1].getDuration(), 1.0F, 1e-5F);

    ASSERT_EQ(animation.getMesh().getVertexCount(), 3U);
    expectNear(animation.sample(1, 0.0F, 0).position, {0.0F, 0.0F, 0.0F}, kPlace);
    expectNear(animation.sample(1, 9.0F, 0).position, {0.0F, 2.0F, 0.0F}, kPlace);
}

// The levels of detail of the mesh keep its vertices, so they move with every frame.
TEST_F(VertexAnimation3DTest, AddsLevelsOfDetailThatMoveWithTheFrames) {
    ModelData3D model = person();
    model.meshes[0].data = Primitives3D::sphere({});
    const VertexAnimationData3D plain = VertexAnimationBaker3D::bake(model, {});
    const VertexAnimationData3D levels = VertexAnimationBaker3D::bake(model, {.lods = MeshTools3D::LodOptions{.levels = 1, .maxError = 1.0F}});
    ASSERT_EQ(levels.getMesh().lods.size(), 1U);
    EXPECT_LT(levels.getMesh().lods[0].submeshes[0].indexCount, plain.getMesh().indices.size());
    EXPECT_EQ(levels.getMesh().getVertexCount(), plain.getMesh().getVertexCount());
    EXPECT_EQ(levels.getTexels().size(), plain.getTexels().size());
}

TEST_F(VertexAnimation3DTest, NamesWhatAModelLacksToBake) {
    // clang-format off
    const auto refusal = [](const ModelData3D& model, const VertexAnimationBaker3D::Options& options) {
        return failure([&] { static_cast<void>(VertexAnimationBaker3D::bake(model, options)); });
    };
    // clang-format on

    const ModelData3D model = person();
    EXPECT_EQ(refusal(model, {.node = "Shoe"}), "The model \"models/person.glb\" has no node named \"Shoe\".");
    EXPECT_EQ(refusal(model, {.clips = {"Run"}}), "The model \"models/person.glb\" has no clip named \"Run\".");
    EXPECT_EQ(refusal(model, {.heldClips = {"Run"}}), "The model \"models/person.glb\" has no clip named \"Run\".");
    EXPECT_EQ(refusal(model, {.framesPerSecond = 0.0F}), "A vertex animation bakes at a finite number of frames per second above 0.");
    EXPECT_NE(refusal(model, {.framesPerSecond = 1.0e7F}).find("A vertex animation of 9 vertices holds at most"), std::string::npos);

    ModelData3D still = person();
    still.clips.clear();
    EXPECT_EQ(refusal(still, {}), "The model \"models/person.glb\" has no clips to bake.");
    ModelData3D empty = person();
    empty.nodes[3].mesh.reset();
    EXPECT_EQ(refusal(empty, {.node = "Hat"}), "The node \"Hat\" of the model \"models/person.glb\" holds no mesh to bake.");
}

// A clip blends between its frames, one that loops blends its last frame into its first, at any time before or after, and one that holds stays at its ends.
TEST_F(VertexAnimation3DTest, SamplesBetweenTheFramesOfAClip) {
    const VertexAnimationData3D animation = riseAndFall();
    EXPECT_FLOAT_EQ(animation.getClips()[0].getDuration(), 1.0F);
    EXPECT_FLOAT_EQ(animation.getClips()[1].getDuration(), 0.5F);
    EXPECT_EQ(animation.getClips()[1].firstFrame, 4U);

    EXPECT_NEAR(animation.sample(0, 0.375F, 0).position.y, 1.5F, kPlace);
    EXPECT_NEAR(animation.sample(0, 0.875F, 0).position.y, 1.5F, kPlace);
    EXPECT_NEAR(animation.sample(0, 5.25F, 0).position.y, 1.0F, kPlace);
    EXPECT_NEAR(animation.sample(0, -0.25F, 0).position.y, 3.0F, kPlace);
    EXPECT_NEAR(animation.sample(1, 0.25F, 0).position.y, 1.0F, kPlace);
    EXPECT_NEAR(animation.sample(1, 60.0F, 0).position.y, 0.0F, kPlace);
    EXPECT_NEAR(animation.sample(1, -60.0F, 0).position.y, 2.0F, kPlace);
    expectNear(animation.sample(0, 0.3F, 0).normal, {0.0F, 0.0F, 1.0F}, 0.01F);

    // Seconds whose frames are past the floats still name a frame.
    const float height = animation.sample(0, std::numeric_limits<float>::max(), 0).position.y;
    EXPECT_GE(height, -kPlace);
    EXPECT_LE(height, 3.0F + kPlace);
    EXPECT_THROW(static_cast<void>(animation.sample(2, 0.0F, 0)), std::out_of_range);
    EXPECT_THROW(static_cast<void>(animation.sample(0, 0.0F, 3)), std::out_of_range);
    EXPECT_THROW(static_cast<void>(animation.sample(0, std::numeric_limits<float>::infinity(), 0)), std::invalid_argument);
}

// A direction of any side of the sphere comes back within the steps of its two bytes.
TEST_F(VertexAnimation3DTest, PacksDirectionsOfEverySide) {
    MeshData3D mesh = triangle();
    mesh.tangents.assign(3, {1.0F, 0.0F, 0.0F, -1.0F});
    for (const math::Vec3 direction : {math::Vec3{1.0F, 0.0F, 0.0F}, {0.0F, -1.0F, 0.0F}, {0.0F, 0.0F, -1.0F}, {-0.3F, 0.5F, -0.8F}, {0.6F, -0.6F, 0.2F}, {-0.7F, -0.7F, -0.1F}}) {
        VertexAnimationData3D::Frame frame = VertexAnimationData3D::Frame::fromMesh(mesh);
        frame.normals.assign(3, direction);
        frame.tangents.assign(3, direction);
        const std::vector<VertexAnimationData3D::Sequence> clips{{.name = "Still", .frames = {frame}}};
        const VertexAnimationData3D animation = VertexAnimationData3D::fromFrames(mesh, clips);
        EXPECT_EQ(animation.getVertexTexels(), 3U);
        EXPECT_FLOAT_EQ(animation.getMesh().tangents[0].w, -1.0F);
        const VertexAnimationData3D::Vertex sampled = animation.sample(0, 0.0F, 1);
        EXPECT_GT(math::Vec3::dot(sampled.normal, direction.getNormalized()), 0.999F);
        EXPECT_GT(math::Vec3::dot(sampled.tangent, direction.getNormalized()), 0.999F);
    }
}

TEST_F(VertexAnimation3DTest, NamesTheFramesThatItCannotPack) {
    using Sequence = VertexAnimationData3D::Sequence;
    const MeshData3D mesh = triangle();
    const VertexAnimationData3D::Frame frame = VertexAnimationData3D::Frame::fromMesh(mesh);
    // clang-format off
    const auto refusal = [&mesh](const std::vector<Sequence>& clips, std::vector<std::optional<std::size_t>> materials = {}) {
        return failure([&] { static_cast<void>(VertexAnimationData3D::fromFrames(mesh, clips, std::move(materials))); });
    };
    // clang-format on

    EXPECT_EQ(refusal({}), "A vertex animation takes 1 to 64 clips, not 0.");
    EXPECT_EQ(refusal({{.frames = {frame}}}), "The clip 1 of a vertex animation has no name.");
    EXPECT_EQ(refusal({{.name = "Walk", .frames = {frame}}, {.name = "Walk", .frames = {frame}}}), "A vertex animation has two clips named \"Walk\". Give each clip a name of its own.");
    EXPECT_EQ(refusal({{.name = "Walk"}}), "The clip \"Walk\" of a vertex animation has no frames.");
    EXPECT_EQ(refusal({{.name = "Walk", .framesPerSecond = -1.0F, .frames = {frame}}}), "The clip \"Walk\" of a vertex animation needs a finite number of frames per second above 0.");
    EXPECT_EQ(refusal({{.name = "Walk", .frames = {frame}}}, {0, 1}), "The mesh of a vertex animation has 1 material slots, but 2 materials name theirs.");

    VertexAnimationData3D::Frame shorter = frame;
    shorter.normals.pop_back();
    EXPECT_EQ(refusal({{.name = "Walk", .frames = {shorter}}}), "A frame of the clip \"Walk\" of a vertex animation has other vertices than its mesh. Give every frame the 3 vertices of the mesh, with the normals and the tangents that the mesh has.");
    VertexAnimationData3D::Frame broken = frame;
    broken.positions[1].x = std::numeric_limits<float>::quiet_NaN();
    EXPECT_EQ(refusal({{.name = "Walk", .frames = {broken}}}), "A frame of the clip \"Walk\" of a vertex animation holds a number that is not finite.");
}

// A file gives back the mesh with its levels, the materials, the clips and every frame.
TEST_F(VertexAnimation3DTest, ReadsBackTheFileThatItWrites) {
    MeshData3D mesh = triangle();
    mesh.tangents.assign(3, {1.0F, 0.0F, 0.0F, -1.0F});
    mesh.uv0 = {{0.0F, 0.0F}, {1.0F, 0.0F}, {0.0F, 1.0F}};
    mesh.uv1 = {{0.5F, 0.0F}, {0.25F, 0.0F}, {0.0F, 0.75F}};
    mesh.colors.assign(3, {0.25F, 0.5F, 0.75F, 1.0F});
    mesh.lods = {{.screenSize = 0.25F, .submeshes = {{.firstIndex = 0, .indexCount = 3, .material = 0}}}};
    const std::vector<VertexAnimationData3D::Sequence> clips{{.name = "Walk", .framesPerSecond = 12.0F, .frames = {VertexAnimationData3D::Frame::fromMesh(mesh)}}, {.name = "Sit", .loop = false, .frames = {VertexAnimationData3D::Frame::fromMesh(mesh)}}};
    const VertexAnimationData3D animation = VertexAnimationData3D::fromFrames(mesh, clips, {4});

    const std::vector<std::uint8_t> bytes = animation.encode();
    const VertexAnimationData3D read = VertexAnimationData3D::decode(bytes, "crowd/fan.vertexanimation");
    EXPECT_EQ(std::vector(read.getClips().begin(), read.getClips().end()), std::vector(animation.getClips().begin(), animation.getClips().end()));
    EXPECT_EQ(read.getMaterials()[0], std::optional<std::size_t>{4});
    EXPECT_EQ(read.getMesh().uv1, mesh.uv1);
    EXPECT_EQ(read.getMesh().indices, mesh.indices);
    EXPECT_EQ(read.getMesh().tangents, animation.getMesh().tangents);
    ASSERT_EQ(read.getMesh().lods.size(), 1U);
    EXPECT_FLOAT_EQ(read.getMesh().lods[0].screenSize, 0.25F);
    EXPECT_EQ(read.encode(), bytes);
}

// Every file cut short is damaged, and a file with any byte changed either reads as an animation that samples or is damaged, with a sentence that names it.
TEST_F(VertexAnimation3DTest, RefusesDamagedFiles) {
    const std::vector<std::uint8_t> bytes = riseAndFall().encode();
    for (std::size_t size = 0; size < bytes.size(); ++size) {
        EXPECT_THROW(static_cast<void>(VertexAnimationData3D::decode(std::span(bytes).first(size), "crowd/fan.vertexanimation")), std::runtime_error) << size;
    }

    std::vector<std::uint8_t> longer = bytes;
    longer.push_back(0);
    EXPECT_THROW(static_cast<void>(VertexAnimationData3D::decode(longer, "crowd/fan.vertexanimation")), std::runtime_error);

    std::size_t refused = 0;
    for (std::size_t place = 0; place < bytes.size(); ++place) {
        for (const std::uint8_t mask : {std::uint8_t{0x01}, std::uint8_t{0x80}, std::uint8_t{0xFF}}) {
            std::vector<std::uint8_t> changed = bytes;
            changed[place] ^= mask;
            try {
                const VertexAnimationData3D animation = VertexAnimationData3D::decode(changed, "crowd/fan.vertexanimation");
                for (std::size_t clip = 0; clip < animation.getClips().size(); ++clip) {
                    static_cast<void>(animation.sample(clip, 0.3F, 0));
                }
            } catch (const std::runtime_error& error) {
                ++refused;
                EXPECT_NE(std::string(error.what()).find("crowd/fan.vertexanimation"), std::string::npos);
            }
        }
    }

    EXPECT_GT(refused, 0U);
}

// The custom data of an instance starts its clip at the time that it names whatever the time of the world is, and a material of the surface takes the clips, the frames and the look of the material of the model.
TEST_F(VertexAnimation3DTest, GivesInstancesAndMaterialsWhatTheyPlay) {
    test::EngineFixture app;
    ASSERT_TRUE(app.readShaders3D());
    graphics::Device& device = app.engine().getGraphics();
    const VertexAnimationData3D data = riseAndFall();
    const VertexAnimation3D animation = VertexAnimation3D::create(device, data, "Fan");
    EXPECT_EQ(animation.getTexture().getWidth(), 2048);
    EXPECT_EQ(animation.getTexture().getHeight(), 1);
    EXPECT_EQ(animation.findClip("Fall"), std::optional<std::size_t>{1});
    EXPECT_FALSE(animation.findClip("Run").has_value());

    const math::Vec4 custom = animation.getCustomData({.clip = 1, .speed = 2.0F, .time = 0.25F, .worldTime = 36000.0});
    EXPECT_FLOAT_EQ(custom.x, 0.25F - 72000.0F);
    EXPECT_FLOAT_EQ(custom.y, 2.0F);
    EXPECT_FLOAT_EQ(custom.z, 1.0F);
    EXPECT_FLOAT_EQ(custom.w, 0.0F);
    EXPECT_THROW(static_cast<void>(animation.getCustomData({.clip = 2})), std::out_of_range);
    EXPECT_THROW(static_cast<void>(animation.getCustomData({.speed = std::numeric_limits<float>::infinity()})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(VertexAnimation3D().getMesh()), std::logic_error);

    const Shaders3D& shaders = app.engine().getService<Graphics3DPlugin>().getShaders();
    const graphics::Shader surface = shaders.getSurface("vertexAnimation");
    const Material3D source = Material3D::create({.baseColor = math::Color{1.0F, 1.0F, 1.0F, 0.5F}, .baseColorTexture = device.getWhiteTexture(), .metallic = 0.25F, .roughness = 0.75F, .baseColorTransform = {.offset = {0.5F, 0.25F}, .scale = {2.0F, 4.0F}}, .alphaMode = Material3D::AlphaMode::Mask, .doubleSided = true});
    const std::vector<Material3D> materials = animation.makeMaterials(surface, std::vector{source});
    ASSERT_EQ(materials.size(), 1U);
    const Material3D made = animation.makeMaterial(surface, source);
    EXPECT_EQ(made.getOptions().alphaMode, Material3D::AlphaMode::Mask);
    EXPECT_TRUE(made.getOptions().doubleSided);
    EXPECT_EQ(made.get("crowd_color"), (std::vector<float>{1.0F, 1.0F, 1.0F, 0.5F}));
    EXPECT_FLOAT_EQ(made.get("crowd_settings")[0], 0.75F);
    EXPECT_FLOAT_EQ(made.get("crowd_settings")[1], 0.25F);
    EXPECT_EQ(made.get("crowd_rows"), (std::vector<float>{2.0F, 0.0F, 0.5F, 0.0F, 0.0F, 4.0F, 0.25F, 0.0F}));
    EXPECT_FLOAT_EQ(made.get("vertex_animation_box")[3], 3.0F);
    EXPECT_FLOAT_EQ(made.get("vertex_animation_size")[1], 4.0F);
    const std::vector<float> clips = made.get("vertex_animation_clips");
    EXPECT_EQ(std::vector<float>(clips.begin(), clips.begin() + 8), (std::vector<float>{0.0F, 4.0F, 4.0F, 1.0F, 4.0F, 2.0F, 2.0F, 0.0F}));

    // The slot of a clip of the test names no material of a model, so it takes the default material of glTF.
    EXPECT_FLOAT_EQ(materials[0].get("crowd_settings")[1], 1.0F);

    Material3D foliage = Material3D::create({.shader = shaders.getSurface("foliage")});
    EXPECT_THROW(animation.writeTo(foliage), std::invalid_argument);
    const VertexAnimation3D second = VertexAnimation3D::create(device, VertexAnimationData3D::fromFrames(triangle(), std::vector<VertexAnimationData3D::Sequence>{{.name = "Still", .frames = {VertexAnimationData3D::Frame::fromMesh(triangle())}}}, {1}));
    EXPECT_EQ(failure([&] { static_cast<void>(second.makeMaterials(surface, std::vector{source})); }), "The vertex animation draws with the material 2 of its model, but the list holds 1. Give it the materials of the model that it was baked from.");
}

// Instances that play other clips at other times still draw together, in one draw.
TEST_F(VertexAnimation3DTest, DrawsACrowdInOneDraw) {
    test::EngineFixture app;
    ASSERT_TRUE(app.readShaders3D());
    const VertexAnimation3D animation = VertexAnimation3D::create(app.engine().getGraphics(), riseAndFall());
    const Material3D material = animation.makeMaterial(app.engine().getService<Graphics3DPlugin>().getShaders().getSurface("vertexAnimation"), Material3D::create({.model = Material3D::Model::Unlit}));
    const auto world = std::make_shared<RenderWorld3D>();
    for (std::size_t person = 0; person < 500; ++person) {
        const auto place = static_cast<float>(person);
        const math::Vec4 custom = animation.getCustomData({.clip = person % 2, .speed = 1.0F + (place * 0.001F), .time = place * 0.01F});
        static_cast<void>(world->add({.mesh = animation.getMesh(), .materials = {material}, .transform = math::Mat4::compose({(place * 0.01F) - 2.5F, 0.0F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F}), .customData = custom}));
    }

    Camera3D camera;
    camera.position = {0.0F, 1.0F, 12.0F};
    // clang-format off
    app.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([&](core::Engine& engine) {
        engine.getService<Renderer3D>().render(world, camera);
    }));
    // clang-format on

    app.device().getGpu().setRecordingDraws(true);
    app.frames(2);
    int instances = 0;
    int draws = 0;
    for (const gpu::NullDevice::DrawRecord& draw : app.device().getGpu().getLastDraws()) {
        if (draw.instances > 1) {
            ++draws;
            instances += draw.instances;
        }
    }

    EXPECT_EQ(instances, 500);
    EXPECT_EQ(draws, 1);
}

// A file of the content loads as the asset `vertexAnimation3d`, and a damaged one fails with its name.
TEST_F(VertexAnimation3DTest, LoadsAsAnAsset) {
    test::EngineFixture app;
    const std::vector<std::uint8_t> bytes = riseAndFall().encode();
    app.package().setFile("content/crowd/fan.vertexanimation", bytes);
    app.package().setFile("content/crowd/broken.vertexanimation", {1, 2, 3});
    const VertexAnimation3D animation = app.engine().getAssets().load<VertexAnimation3D>("vertexAnimation3d", "crowd/fan.vertexanimation");
    ASSERT_TRUE(animation.isValid());
    EXPECT_EQ(animation.getClips().size(), 2U);
    EXPECT_EQ(animation.getMesh().getVertexCount(), 3U);
    EXPECT_THROW(static_cast<void>(app.engine().getAssets().load<VertexAnimation3D>("vertexAnimation3d", "crowd/broken.vertexanimation")), std::runtime_error);
}

} // namespace haylen::graphics3d
