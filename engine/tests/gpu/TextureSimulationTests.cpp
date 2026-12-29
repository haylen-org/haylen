#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "core/EmbeddedFiles.hpp"
#include "gpu/support/GpuFixture.hpp"
#include "gpu/support/Renderer3DFixture.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TextureSimulation.hpp"

namespace haylen::graphics {

// Simulations in fragment programs on the device of each graphics API, those without compute programs among them, whose states match the same steps on the CPU and move the vertices of a mesh of 3D.
class GpuTextureSimulationTest : public test::Renderer3DFixture {
  protected:
    static constexpr int kSide = 8;
    static constexpr std::size_t kValues = static_cast<std::size_t>(kSide) * kSide * 4;
    static constexpr float kSeconds = 1.0F / 60.0F;
    static constexpr float kPull = 9.0F;

    void SetUp() override {
        Renderer3DFixture::SetUp();
        if (IsSkipped() || HasFatalFailure()) {
            return;
        }

        const std::array<TextureSimulation::State, 1> states{{{.name = "position"}}};
        if (const std::optional<std::string> refusal = TextureSimulation::getRefusal(fixture->engine().getGraphics(), states)) {
            GTEST_SKIP() << *refusal;
        }
    }

    [[nodiscard]] FrameComposer& getComposer() {
        return fixture->engine().getFrameComposer();
    }

    [[nodiscard]] TextureSimulation makeSimulation() {
        TextureSimulation simulation(getComposer(), {.shader = Shader::parse(core::EmbeddedFiles::getSimulationShader()), .width = kSide, .height = kSide, .states = {{.name = "position"}, {.name = "velocity"}}});
        simulation.set("spring", std::array{kSeconds, kPull, 0.0F, 0.0F});
        return simulation;
    }

    // Plays frames until the programs of the simulation compiled and every step that waited for them ran, so a read of its states sees them all.
    void awaitSteps(const TextureSimulation& simulation) {
        ASSERT_TRUE(fixture->frameUntil([&] { return simulation.isReady(getComposer()); }));
    }

    [[nodiscard]] Texture makeTexture(std::span<const float> values) {
        const std::array<std::span<const std::byte>, 1> levels{std::as_bytes(values)};
        return fixture->engine().getGraphics().createTexture({.width = kSide, .height = kSide, .format = gpu::Device::PixelFormat::Rgba32Float, .levels = levels}, {.filter = Texture::Filter::Nearest});
    }

    [[nodiscard]] std::vector<float> readState(const Texture& texture) {
        std::optional<Device::TargetLight> light;
        std::string failure;
        bool done = false;
        const core::LifetimeSource reading;
        // clang-format off
        fixture->engine().getGraphics().readTextureLight(texture, {}, [&](core::Result<Device::TargetLight> read) {
            if (read.isOk()) {
                light = std::move(read).getValue();
            } else {
                failure = read.getFailure().message;
            }

            done = true;
        }, reading.getLifetime());
        // clang-format on
        EXPECT_TRUE(fixture->frameUntil([&done] { return done; })) << "The read of the state never finished.";
        EXPECT_TRUE(light.has_value()) << failure;
        return light ? std::move(light->values) : std::vector<float>(kValues);
    }
};

// Bodies on springs that start at different places move as the same steps move them on the CPU, over calls of one frame and of several, and a step that names a state and its program updates that state alone.
TEST_P(GpuTextureSimulationTest, StepsTheStatesAsTheCpuDoes) {
    std::vector<float> positions(kValues);
    std::vector<float> velocities(kValues);
    for (std::size_t index = 0; index < kValues; ++index) {
        positions[index] = static_cast<float>(index) / 32.0F - 4.0F;
    }

    TextureSimulation simulation = makeSimulation();
    simulation.write(getComposer(), "position", makeTexture(positions));
    simulation.step(getComposer(), 7);
    simulation.step(getComposer());
    fixture->frames(1);
    simulation.step(getComposer(), 12);
    for (int step = 0; step < 20; ++step) {
        for (std::size_t index = 0; index < kValues; ++index) {
            const float position = positions[index];
            positions[index] += velocities[index] * kSeconds;
            velocities[index] -= position * kPull * kSeconds;
        }
    }

    const std::array<TextureSimulation::Update, 1> halt{{{.state = "velocity", .program = "halt"}}};
    awaitSteps(simulation);
    const std::vector<float> moving = readState(simulation.getTexture("velocity"));
    simulation.step(getComposer(), 1, halt);
    awaitSteps(simulation);
    const std::vector<float> halted = readState(simulation.getTexture("velocity"));
    const std::vector<float> moved = readState(simulation.getTexture("position"));
    ASSERT_EQ(moved.size(), kValues);
    ASSERT_EQ(moving.size(), kValues);
    for (std::size_t index = 0; index < kValues; ++index) {
        ASSERT_NEAR(moved[index], positions[index], 1e-4F) << "The position " << index;
        ASSERT_NEAR(moving[index], velocities[index], 1e-3F) << "The velocity " << index;
    }

    EXPECT_EQ(halted, std::vector<float>(kValues));
}

// The vertices of a mesh of 3D read the last step of a state, so a square stands where its texel of the simulation says and nowhere else.
TEST_P(GpuTextureSimulationTest, MovesTheVerticesOfAMeshByAState) {
    std::vector<float> places(kValues);
    places[0] = -1.0F;
    TextureSimulation simulation = makeSimulation();
    simulation.write(getComposer(), "velocity", makeTexture(places));
    simulation.set("spring", std::array{1.0F, 0.0F, 0.0F, 0.0F});
    simulation.step(getComposer());
    awaitSteps(simulation);

    graphics3d::MeshData3D square;
    square.positions = {{-0.5F, -0.5F, 0.0F}, {0.5F, -0.5F, 0.0F}, {0.5F, 0.5F, 0.0F}, {-0.5F, 0.5F, 0.0F}};
    square.normals.assign(4, {0.0F, 0.0F, 1.0F});
    square.uv0.assign(4, {0.0F, 0.0F});
    square.indices = {0, 1, 2, 0, 2, 3};
    graphics3d::Material3D::Options options{.model = graphics3d::Material3D::Model::Unlit};
    options.shader = Shader::parse(core::EmbeddedFiles::getRawStatesShader());
    graphics3d::Material3D material = graphics3d::Material3D::create(options);
    material.setTexture("places", simulation.getTexture("position"));
    static_cast<void>(world->add({.mesh = graphics3d::Mesh3D::create(fixture->engine().getGraphics(), square), .materials = {material}}));

    const Image image = readScene(1);
    EXPECT_GT(image.getPixel(kSize / 4, kSize / 2).r, 0.9F) << "The square stands a meter left of the middle.";
    EXPECT_LT(image.getPixel(kSize * 3 / 4, kSize / 2).r, 0.1F);
}

INSTANTIATE_TEST_SUITE_P(Devices, GpuTextureSimulationTest, ::testing::ValuesIn(test::GpuFixture::getTestedApis()), test::GpuFixture::nameApi);
GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(GpuTextureSimulationTest);

} // namespace haylen::graphics
