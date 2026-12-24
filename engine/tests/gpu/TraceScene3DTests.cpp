#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <iterator>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "3d/graphics/TraceMeshes3D.hpp"
#include "3d/graphics/TraceScene3D.hpp"
#include "core/EmbeddedFiles.hpp"
#include "gpu/support/GpuFixture.hpp"
#include "gpu/support/Renderer3DFixture.hpp"
#include "haylen/3d/graphics/Copies3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/MeshInstance3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/graphics/Buffer.hpp"
#include "haylen/graphics/ComputeProgram.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/PipelineWaits.hpp"
#include "haylen/graphics/RenderGraph.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Random.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"
#include "support/DrawingScene.hpp"

namespace haylen::graphics3d {

// The rays of the compute programs that follow light, which stop on the device of each graphics API where a search through every triangle of the world stops.
class GpuTraceScene3DTest : public test::Renderer3DFixture {
  protected:
    // A triangle in the world with the color that a ray finds on it. A masked one shows only where both of its texture coordinates lie below the half.
    struct Triangle {
        std::array<math::Vec3, 3> corners{};
        std::array<math::Vec2, 3> uvs{};
        math::Color color{};
        bool masked = false;
    };

    struct Stop {
        float distance = -1.0F;
        math::Color color = math::Color::black();
    };

    static constexpr std::size_t kRays = 2048;
    static constexpr int kMaskSide = 8;
    static constexpr std::size_t kRaysSlot = 6;
    static constexpr std::size_t kResultsSlot = 7;

    // Both numbers count in lengths of the ray, which runs about 8 meters.
    static constexpr float kDistanceTolerance = 2e-4F;
    static constexpr float kColorTolerance = 1e-3F;

    void addTriangles(const MeshData3D& data, const std::vector<Material3D>& materials, const math::Mat4& transform, math::Color tint) {
        std::vector<MeshData3D::Submesh> parts = data.submeshes;
        if (parts.empty()) {
            parts.push_back({.indexCount = static_cast<std::uint32_t>(data.indices.size())});
        }

        for (const MeshData3D::Submesh& part : parts) {
            const Material3D::Options& material = materials[part.material].getOptions();
            const math::Color base = material.baseColor.getLinear() * tint.getLinear();
            for (std::uint32_t index = part.firstIndex; index < part.firstIndex + part.indexCount; index += 3) {
                Triangle triangle{.color = base, .masked = material.alphaMode == Material3D::AlphaMode::Mask};
                for (std::size_t corner = 0; corner < 3; ++corner) {
                    const std::uint32_t vertex = data.indices[index + corner];
                    triangle.corners[corner] = transform.apply(data.positions[vertex]);
                    triangle.uvs[corner] = data.uv0[vertex];
                }

                triangles.push_back(triangle);
            }
        }
    }

    MeshInstance3D add(const MeshData3D& data, std::vector<Material3D> materials, const math::Mat4& transform, math::Color tint = math::Color::white()) {
        addTriangles(data, materials, transform, tint);
        return world->add({.mesh = Mesh3D::create(fixture->engine().getGraphics(), data), .materials = std::move(materials), .transform = transform, .tint = tint});
    }

    // The share of the mask at texture coordinates, which the filter of the texture blends over one texel around the half.
    [[nodiscard]] static float getMask(math::Vec2 uv) noexcept {
        const auto side = static_cast<float>(kMaskSide);
        return std::clamp(0.5F + (0.5F - uv.x) * side, 0.0F, 1.0F) * std::clamp(0.5F + (0.5F - uv.y) * side, 0.0F, 1.0F);
    }

    // The nearest triangle that the ray meets, or nothing for a ray that crosses the mask too close to its cutoff to tell.
    [[nodiscard]] std::optional<Stop> search(const math::Ray3D& ray) const {
        Stop nearest;
        for (const Triangle& triangle : triangles) {
            const math::Vec3 across = triangle.corners[1] - triangle.corners[0];
            const math::Vec3 along = triangle.corners[2] - triangle.corners[0];
            const math::Vec3 sideways = math::Vec3::cross(ray.direction, along);
            const float determinant = math::Vec3::dot(across, sideways);
            if (determinant == 0.0F) {
                continue;
            }

            const math::Vec3 offset = ray.origin - triangle.corners[0];
            const float second = math::Vec3::dot(offset, sideways) / determinant;
            const math::Vec3 turned = math::Vec3::cross(offset, across);
            const float third = math::Vec3::dot(ray.direction, turned) / determinant;
            const float distance = math::Vec3::dot(along, turned) / determinant;
            if (second < 0.0F || third < 0.0F || second + third > 1.0F || distance <= 0.0F) {
                continue;
            }

            if (triangle.masked) {
                const float share = getMask(triangle.uvs[0] * (1.0F - second - third) + triangle.uvs[1] * second + triangle.uvs[2] * third);
                if (std::abs(share - 0.5F) < 0.1F) {
                    return std::nullopt;
                }

                if (share < 0.5F) {
                    continue;
                }
            }

            if (nearest.distance < 0.0F || distance < nearest.distance) {
                nearest = {.distance = distance, .color = triangle.color};
            }
        }

        return nearest;
    }

    // What changes in each of so many frames after the scene first stands, from 1, which the scene follows, or nothing for a scene that waits for its world.
    struct Changes {
        int frames = 0;
        std::function<void(int)> make;
    };

    void dispatch(TraceScene3D& scene, const graphics::ComputeProgram& program, const graphics::Buffer& root, const graphics::Buffer& list, const graphics::Buffer& results) {
        graphics::Device& device = fixture->engine().getGraphics();
        graphics::FrameComposer& composer = fixture->engine().getFrameComposer();
        // The rays read the textures in this one frame, so the copies of them compile inside it.
        composer.getPipelineWaits().setPatient(false);
        scene.renderTextures();
        gpu::Device::ComputeBindings bindings;
        scene.bind(bindings);
        bindings.uniformBuffers[0] = {.buffer = root.getGpuBuffer()};
        bindings.storageBuffers[kRaysSlot] = list.getGpuBuffer();
        bindings.storageBuffers[kResultsSlot] = results.getGpuBuffer();
        composer.beginComputePass("haylen-test-rays");
        device.getGpu().applyComputePipeline(program.getPipeline(device));
        device.getGpu().applyComputeBindings(bindings);
        device.getGpu().dispatch(static_cast<int>(kRays) / program.getWorkgroupSize(device)[0], 1, 1);
        composer.endComputePass();
    }

    // Where the rays stop in every frame whose scene stands while the world changes, and at last in the scene that is ready.
    [[nodiscard]] std::vector<std::vector<math::Vec4>> follow(std::span<const math::Vec4> rays, const Changes& changes) {
        core::Engine& engine = fixture->engine();
        graphics::Device& device = engine.getGraphics();
        TraceMeshes3D meshes(device, engine.getJobs());
        TraceScene3D scene(device, engine.getFrameComposer(), engine.getJobs(), engine.getService<Graphics3DPlugin>().getShaders(), meshes);
        const graphics::ComputeProgram program(device, graphics::Shader::parse(core::EmbeddedFiles::getTracedRaysShader()), "traced_rays");
        const graphics::Buffer root = device.createBuffer(gpu::Device::kUniformBufferAlignment, {.usage = {.uniform = true}, .update = graphics::Buffer::Update::Dynamic, .label = "haylen-test-root"});
        const graphics::Buffer list = device.createBuffer(std::as_bytes(rays), {.usage = {.storage = true}, .label = "haylen-test-rays"});
        std::vector<graphics::Buffer> results;

        std::uint64_t frame = 0;
        int changed = 0;
        bool finished = false;
        // clang-format off
        auto drawing = std::make_shared<test::DrawingScene>([&](core::Engine& running) {
            const bool runs = program.isReady(device);
            if (changed < changes.frames && scene.isStanding() && runs) {
                changes.make(++changed);
            }

            const std::array<std::span<const lighting3d::Light3D>, 1> seen{world->getLights()};
            scene.update(*world, seen, changes.frames > 0 && scene.isTouched(*world), changes.frames > 0, ++frame);
            world->clearChanged();
            const bool moves = changed < changes.frames;
            if (finished || !runs || !(moves ? scene.isStanding() : scene.getState() == TraceScene3D::State::Ready)) {
                return;
            }

            finished = !moves;
            const std::array<std::int32_t, 4> first{static_cast<std::int32_t>(scene.getRoot()), 0, 0, 0};
            device.writeBuffer(root, 0, std::as_bytes(std::span(first)));
            const graphics::Buffer& stops = results.emplace_back(device.createBuffer(kRays * sizeof(math::Vec4), {.usage = {.storage = true, .copySource = true}, .update = graphics::Buffer::Update::Dynamic, .label = "haylen-test-stops"}));
            running.getFrameComposer().getRenderGraph().addStep("haylen-test-rays", [&scene, &program, &root, &list, stops, this](const graphics::RenderGraph&) { dispatch(scene, program, root, list, stops); });
        });
        const std::weak_ptr<test::DrawingScene> drawn = drawing;
        engine.getService<core::SceneManager>().replace(std::move(drawing));
        static_cast<void>(fixture->frameUntil([&] { return finished || scene.getState() == TraceScene3D::State::Empty || scene.getState() == TraceScene3D::State::Unsupported; }));

        // The drawing reads what this call holds, so it leaves before the call ends.
        engine.getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([](core::Engine&) {}));
        EXPECT_TRUE(fixture->frameUntil([&drawn] { return drawn.expired(); })) << "The scene that drew the rays never left.";
        // clang-format on
        if (!finished) {
            ADD_FAILURE() << "The rays never ran in a scene that is ready. " << scene.getReason();
            return {};
        }

        std::vector<std::vector<math::Vec4>> stops;
        std::ranges::transform(results, std::back_inserter(stops), [this](const graphics::Buffer& result) { return read(result); });
        return stops;
    }

    [[nodiscard]] std::vector<math::Vec4> read(const graphics::Buffer& results) {
        std::vector<math::Vec4> stops(kRays);
        bool done = false;
        const core::LifetimeSource reading;
        // clang-format off
        fixture->engine().getGraphics().readBuffer(results, 0, results.getSize(), [&](const core::Result<std::vector<std::uint8_t>>& bytes) {
            if (bytes.isOk()) {
                std::memcpy(stops.data(), bytes.getValue().data(), bytes.getValue().size());
            } else {
                ADD_FAILURE() << bytes.getFailure().message;
            }

            done = true;
        }, reading.getLifetime());
        // clang-format on
        EXPECT_TRUE(fixture->frameUntil([&done] { return done; })) << "The read never finished.";
        return stops;
    }

    std::vector<Triangle> triangles;
    math::Random random{86};
};

// The world holds a knot of two materials, a squashed and mirrored copy of it, a mesh a hundred times too large that its matrix shrinks, a batch with a hidden copy and a masked square before them.
TEST_P(GpuTraceScene3DTest, StopsEveryRayWhereASearchThroughEveryTriangleDoes) {
    graphics::Device& device = fixture->engine().getGraphics();
    if (!TraceScene3D::canTrace(device.getGpu().getCapabilities())) {
        GTEST_SKIP() << "This device runs no compute programs that bind eight storage buffers.";
    }

    MeshData3D knot = Primitives3D::torusKnot({.radius = 0.8F, .tube = 0.2F, .tubularSegments = 64, .radialSegments = 8});
    const std::uint32_t half = static_cast<std::uint32_t>(knot.indices.size()) / 6 * 3;
    knot.submeshes = {{.indexCount = half}, {.firstIndex = half, .indexCount = static_cast<std::uint32_t>(knot.indices.size()) - half, .material = 1}};
    const std::vector<Material3D> two{Material3D::create({.baseColor = {.r = 0.9F, .g = 0.2F, .b = 0.1F, .a = 1.0F}}), Material3D::create({.baseColor = {.r = 0.1F, .g = 0.4F, .b = 0.9F, .a = 1.0F}})};
    static_cast<void>(add(knot, two, placedAt({-0.4F, 0.2F, 0.0F}, math::Quat::fromAxisAngle({0.6F, 0.8F, 0.0F}, 0.7F)), {.r = 1.0F, .g = 0.5F, .b = 0.7F, .a = 1.0F}));
    static_cast<void>(add(knot, two, math::Mat4::compose({1.1F, -0.3F, -0.5F}, math::Quat::fromAxisAngle({0.0F, 0.6F, 0.8F}, 2.1F), {0.4F, 1.3F, -0.7F})));

    const MeshData3D ball = Primitives3D::sphere({.radius = 60.0F, .widthSegments = 16, .heightSegments = 8});
    static_cast<void>(add(ball, {Material3D::create({.baseColor = {.r = 0.3F, .g = 0.8F, .b = 0.3F, .a = 1.0F}})}, placedAt({0.2F, 1.2F, 0.4F}, math::Quat::identity(), 0.01F)));

    const MeshData3D box = Primitives3D::box({.size = {0.3F, 0.3F, 0.3F}});
    const std::vector<Material3D> yellow{Material3D::create({.baseColor = {.r = 0.8F, .g = 0.7F, .b = 0.1F, .a = 1.0F}})};
    const math::Mat4 around = placedAt({0.0F, -1.2F, 0.0F}, math::Quat::fromAxisAngle({0.0F, 1.0F, 0.0F}, 0.4F));
    const MeshInstance3D batch = world->add({.mesh = Mesh3D::create(device, box), .materials = yellow, .transform = around});
    Copies3D copies;
    for (int copy = 0; copy < 12; ++copy) {
        copies.transforms.push_back(placedAt({static_cast<float>(copy % 4) * 0.5F - 0.75F, 0.0F, static_cast<float>(copy / 4) * 0.6F - 0.6F}, math::Quat::fromAxisAngle({0.0F, 1.0F, 0.0F}, static_cast<float>(copy))));
        copies.tints.push_back({.r = static_cast<float>(copy + 1) / 12.0F, .g = 1.0F, .b = 1.0F, .a = 1.0F});
        copies.visible.push_back(copy == 5 ? 0 : 1);
        if (copies.isVisible(static_cast<std::size_t>(copy))) {
            addTriangles(box, yellow, around * copies.transforms.back(), copies.tints.back());
        }
    }

    world->setBatch(batch, copies);

    // Only the quarter where both texture coordinates start covers what lies behind it. Every texel is white, so the filter blends their alpha alone.
    graphics::Image mask(kMaskSide, kMaskSide, math::Color::white().withAlpha(0.0F));
    for (int y = 0; y < kMaskSide / 2; ++y) {
        for (int x = 0; x < kMaskSide / 2; ++x) {
            mask.setPixel(x, y, math::Color::white());
        }
    }

    MeshData3D square;
    square.positions = {{-1.5F, -1.5F, 0.0F}, {1.5F, -1.5F, 0.0F}, {1.5F, 1.5F, 0.0F}, {-1.5F, 1.5F, 0.0F}};
    square.normals.assign(4, {0.0F, 0.0F, 1.0F});
    square.uv0 = {{0.0F, 1.0F}, {1.0F, 1.0F}, {1.0F, 0.0F}, {0.0F, 0.0F}};
    square.indices = {0, 1, 2, 0, 2, 3};
    static_cast<void>(add(square, {Material3D::create({.baseColorTexture = device.createTexture(mask, {.filter = graphics::Texture::Filter::Linear}), .alphaMode = Material3D::AlphaMode::Mask})}, placedAt({0.0F, 0.0F, 1.6F})));

    std::vector<math::Vec4> rays;
    std::vector<Stop> expected;
    while (expected.size() < kRays) {
        const math::Vec3 origin = random.onSphere(7.0F);
        const math::Ray3D ray{.origin = origin, .direction = random.inSphere(2.0F) - origin};
        if (const std::optional<Stop> stop = search(ray)) {
            expected.push_back(*stop);
            rays.push_back(math::Vec4::fromVec3(ray.origin, 0.0F));
            rays.push_back(math::Vec4::fromVec3(ray.direction, 0.0F));
        }
    }

    const std::vector<std::vector<math::Vec4>> frames = follow(rays, {});
    ASSERT_EQ(frames.size(), 1U);
    const std::vector<math::Vec4>& stops = frames.front();
    for (std::size_t ray = 0; ray < stops.size(); ++ray) {
        ASSERT_NEAR(stops[ray].w, expected[ray].distance, kDistanceTolerance) << "The ray " << ray << " stops at another surface, and -2 tells that a ray that looks for any surface missed it.";
        ASSERT_NEAR(stops[ray].x, expected[ray].color.r, kColorTolerance) << "The ray " << ray;
        ASSERT_NEAR(stops[ray].y, expected[ray].color.g, kColorTolerance) << "The ray " << ray;
        ASSERT_NEAR(stops[ray].z, expected[ray].color.b, kColorTolerance) << "The ray " << ray;
    }
}

// A box glides over a floor whose vertices sink in every frame, so the places of both tell which frame the rays saw them in.
TEST_P(GpuTraceScene3DTest, FollowsAWorldThatMovesInWholeScenes) {
    graphics::Device& device = fixture->engine().getGraphics();
    if (!TraceScene3D::canTrace(device.getGpu().getCapabilities())) {
        GTEST_SKIP() << "This device runs no compute programs that bind eight storage buffers.";
    }

    constexpr int kFrames = 32;
    constexpr float kHeight = 2.0F;
    constexpr float kGlide = 0.08F;
    constexpr float kSink = 0.01F;
    constexpr float kFirst = -1.5F;
    constexpr float kHalf = 0.25F;
    const MeshInstance3D box = world->add({.mesh = Mesh3D::create(device, Primitives3D::box({.size = {2.0F * kHalf, 0.5F, 0.5F}})), .materials = {Material3D::create({.baseColor = {.r = 1.0F, .g = 0.0F, .b = 0.0F, .a = 1.0F}})}, .transform = placedAt({kFirst, 1.0F, 0.0F})});
    MeshData3D ground;
    ground.positions = {{-3.0F, 0.0F, 3.0F}, {3.0F, 0.0F, 3.0F}, {3.0F, 0.0F, -3.0F}, {-3.0F, 0.0F, -3.0F}};
    ground.normals.assign(4, {0.0F, 1.0F, 0.0F});
    ground.uv0.assign(4, {});
    ground.indices = {0, 1, 2, 0, 2, 3};
    Mesh3D floor = Mesh3D::create(device, ground, {.dynamic = true});
    static_cast<void>(world->add({.mesh = floor, .materials = {Material3D::create({.baseColor = {.r = 0.0F, .g = 1.0F, .b = 0.0F, .a = 1.0F}})}}));

    std::vector<math::Vec4> rays;
    std::vector<float> across;
    for (std::size_t ray = 0; ray < kRays; ++ray) {
        across.push_back((static_cast<float>(ray) + 0.5F) * 4.0F / static_cast<float>(kRays) - 2.0F);
        rays.push_back({across.back(), kHeight, 0.1F, 0.0F});
        rays.push_back({0.0F, -1.0F, 0.0F, 0.0F});
    }

    // clang-format off
    const std::vector<std::vector<math::Vec4>> frames = follow(rays, {.frames = kFrames, .make = [&](int frame) {
        world->setTransform(box, placedAt({kFirst + kGlide * static_cast<float>(frame), 1.0F, 0.0F}));
        std::ranges::for_each(ground.positions, [&](math::Vec3& position) { position.y = -kSink * static_cast<float>(frame); });
        floor.updateVertices(device, ground, 0);
    }});
    // clang-format on
    std::vector<int> glides;
    std::vector<int> sinks;
    for (const std::vector<math::Vec4>& stops : frames) {
        const auto isBox = [](const math::Vec4& stop) { return stop.x > 0.5F; };
        const auto first = std::ranges::find_if(stops, isBox);
        const auto count = std::ranges::count_if(stops, isBox);
        ASSERT_NE(first, stops.end()) << "No ray meets the box in the frame " << glides.size() << ".";
        const float left = across[static_cast<std::size_t>(first - stops.begin())];
        glides.push_back(static_cast<int>(std::lround((left + kHalf - kFirst) / kGlide)));
        sinks.push_back(static_cast<int>(std::lround((stops.front().w - kHeight) / kSink)));
        const float start = kFirst + kGlide * static_cast<float>(glides.back()) - kHalf;
        const float depth = kHeight + kSink * static_cast<float>(sinks.back());
        ASSERT_NEAR(left, start, 0.004F) << "The box stands where no frame put it.";
        ASSERT_NEAR(static_cast<float>(count) * 4.0F / static_cast<float>(kRays), 2.0F * kHalf, 0.006F) << "The rays see the box at more than one place, or a part of it alone.";
        for (std::size_t ray = 0; ray < stops.size(); ++ray) {
            ASSERT_NEAR(stops[ray].w, isBox(stops[ray]) ? kHeight - 1.25F : depth, kDistanceTolerance * kHeight) << "The ray " << ray << " of the frame " << glides.size() << " stops where no surface of its scene lies.";
        }
    }

    EXPECT_TRUE(std::ranges::is_sorted(glides) && std::ranges::is_sorted(sinks)) << "An older scene came back.";
    ASSERT_FALSE(glides.empty());
    EXPECT_LT(glides.front(), glides[glides.size() / 2]) << "The scene waited for the box to stop.";
    EXPECT_LT(sinks.front(), sinks[sinks.size() / 2]) << "The scene waited for the floor to stop.";
    EXPECT_EQ(glides.back(), kFrames);
    EXPECT_EQ(sinks.back(), kFrames);
}

INSTANTIATE_TEST_SUITE_P(Devices, GpuTraceScene3DTest, ::testing::ValuesIn(test::GpuFixture::getTestedApis()), test::GpuFixture::nameApi);
GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(GpuTraceScene3DTest);

} // namespace haylen::graphics3d
