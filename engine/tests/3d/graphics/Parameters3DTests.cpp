#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <map>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "gpu/NullDevice.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/Parameters3D.hpp"
#include "haylen/3d/graphics/Parameters3DClient.hpp"
#include "haylen/3d/graphics/PostMaterial3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/ShaderValues.hpp"
#include "haylen/math/Color.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"
#include "support/MaterialShaders.hpp"

namespace haylen::graphics3d {

// The numbers that many materials share, which the blocks `scene_<collection>` and `view_<collection>` of their shaders read from the renderer and from the camera of each view.
class Parameters3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        ASSERT_TRUE(fixture.readShaders3D());
        camera.position = {0.0F, 0.0F, 4.0F};
    }

    [[nodiscard]] Renderer3D& getRenderer() {
        return fixture.engine().getService<Renderer3D>();
    }

    // The surface shader of the test data, `shaders/surface-parameters.glsl`, whose blocks are `scene_ground`, `scene_look` and `view_reveal`.
    [[nodiscard]] static graphics::Shader makeSurface() {
        return graphics::Shader::parse(test::MaterialShaders::read("surface-parameters"));
    }

    [[nodiscard]] static std::size_t findBlock(const graphics::Shader& shader, std::string_view name) {
        const std::vector<graphics::Shader::Block>& blocks = shader.getBlocks();
        for (std::size_t index = 0; index < blocks.size(); ++index) {
            if (blocks[index].name == name) {
                return index;
            }
        }

        throw std::invalid_argument("The test shader lacks the block that a test names.");
    }

    [[nodiscard]] static std::vector<std::byte> pack(const Parameters3D& parameters, const graphics::Shader& shader, std::string_view block) {
        const std::size_t index = findBlock(shader, block);
        std::vector<std::byte> bytes(shader.getBlocks()[index].size);
        parameters.pack(shader, index, bytes);
        return bytes;
    }

    template <typename Number> [[nodiscard]] static Number readNumber(std::span<const std::byte> bytes, std::size_t offset) {
        Number number{};
        std::memcpy(&number, bytes.data() + offset, sizeof(number));
        return number;
    }

    // What the camera reveals in full, so its block packs.
    static void setReveal(Parameters3D& parameters, float radius) {
        parameters.set("reveal", "test_reveal", std::array{0.0F, 1.0F, 0.0F, radius});
        parameters.set("reveal", "test_rings", std::array{0.1F, 0.2F, 0.3F, 0.4F});
        parameters.set("reveal", "test_steps", std::array{2.0F});
    }

    // Draws the world through the camera every frame.
    void renderWorldEachFrame() {
        // clang-format off
        fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([this](core::Engine& engine) {
            engine.getService<Renderer3D>().render(world, camera);
        }));
        // clang-format on
    }

    // The bytes that the last draw of the surface in the last frame gave the slot. Only its draws fill the slot of its color, while the passes over the whole view after it fill the first slots with blocks of their own.
    [[nodiscard]] std::vector<std::byte> getLastBlock(int slot) {
        std::vector<std::byte> last;
        for (const gpu::NullDevice::DrawRecord& draw : fixture.device().getGpu().getLastDraws()) {
            const std::map<int, std::vector<std::byte>> blocks(draw.uniforms.begin(), draw.uniforms.end());
            if (blocks.contains(kLookSlot)) {
                last = blocks.at(slot);
            }
        }

        return last;
    }

    static constexpr int kGroundSlot = 1;
    static constexpr int kLookSlot = 6;
    static constexpr int kRevealSlot = 7;

    test::EngineFixture fixture;
    Camera3D camera;
    std::shared_ptr<RenderWorld3D> world = std::make_shared<RenderWorld3D>();
};

TEST_F(Parameters3DTest, KeepsTheUniformsOfACollectionThatASetLeavesOut) {
    Parameters3D parameters;
    parameters.set("wind", "strength", std::array{0.5F});
    parameters.set("wind", "color", math::Color{0.1F, 0.2F, 0.3F, 0.4F});
    parameters.set("wind", "strength", std::array{0.75F});

    const Parameters3D::Collection* wind = parameters.find("wind");
    ASSERT_NE(wind, nullptr);
    ASSERT_EQ(wind->values.size(), 2U);
    EXPECT_EQ(wind->values[0].name, "strength");
    EXPECT_EQ(wind->values[0].numbers, std::vector<float>{0.75F});
    EXPECT_EQ(wind->values[1].numbers, (std::vector<float>{0.1F, 0.2F, 0.3F, 0.4F}));
    EXPECT_TRUE(wind->values[1].color);

    EXPECT_EQ(parameters.find("rain"), nullptr);
    EXPECT_FALSE(parameters.remove("rain"));
    EXPECT_TRUE(parameters.remove("wind"));
    EXPECT_EQ(parameters.find("wind"), nullptr);
}

TEST_F(Parameters3DTest, RefusesNamesThatNoBlockHoldsAndNumbersThatAreNotFinite) {
    Parameters3D parameters;
    EXPECT_THROW(parameters.set("", "strength", std::array{1.0F}), std::invalid_argument);
    EXPECT_THROW(parameters.set("strong wind", "strength", std::array{1.0F}), std::invalid_argument);
    EXPECT_THROW(parameters.set("wind", "wind.strength", std::array{1.0F}), std::invalid_argument);
    EXPECT_THROW(parameters.set("wind", "strength", std::span<const float>()), std::invalid_argument);
    EXPECT_THROW(parameters.set("wind", "strength", std::array{std::numeric_limits<float>::infinity()}), std::invalid_argument);
    EXPECT_TRUE(parameters.getCollections().empty()) << "A refused value starts no collection.";
}

// The numbers land where the block lays them out: the elements of an array 16 bytes apart, an integer as an integer and the first three numbers of a color in a uniform of three.
TEST_F(Parameters3DTest, PacksTheBlockOfAShaderFromItsCollection) {
    const graphics::Shader shader = makeSurface();
    Parameters3D parameters;
    for (const std::byte byte : pack(parameters, shader, "view_reveal")) {
        EXPECT_EQ(byte, std::byte{0}) << "A collection that was never set reads as zeros.";
    }

    setReveal(parameters, 3.0F);
    const std::vector<std::byte> reveal = pack(parameters, shader, "view_reveal");
    EXPECT_EQ(readNumber<float>(reveal, 4), 1.0F);
    EXPECT_EQ(readNumber<float>(reveal, 12), 3.0F);
    EXPECT_EQ(readNumber<float>(reveal, 16), 0.1F);
    EXPECT_EQ(readNumber<float>(reveal, 36), 0.4F);
    EXPECT_EQ(readNumber<std::int32_t>(reveal, 48), 2);

    parameters.set("look", "test_paint", math::Color{0.25F, 0.5F, 0.75F, 1.0F});
    const std::vector<std::byte> look = pack(parameters, shader, "scene_look");
    EXPECT_EQ(readNumber<float>(look, 0), 0.25F);
    EXPECT_EQ(readNumber<float>(look, 8), 0.75F);
}

TEST_F(Parameters3DTest, RefusesACollectionThatDoesNotFitItsBlock) {
    const graphics::Shader shader = makeSurface();
    Parameters3D parameters;
    parameters.set("reveal", "test_reveal", std::array{0.0F, 0.0F, 0.0F, 1.0F});
    EXPECT_THROW(static_cast<void>(pack(parameters, shader, "view_reveal")), std::invalid_argument) << "The collection lacks two uniforms of the block.";

    setReveal(parameters, 1.0F);
    parameters.set("reveal", "test_reveal", std::array{0.0F, 0.0F});
    EXPECT_THROW(static_cast<void>(pack(parameters, shader, "view_reveal")), std::invalid_argument) << "The uniform takes four numbers.";
}

// A uniform of a shared block belongs to its collection, so no material sets it for itself.
TEST_F(Parameters3DTest, KeepsMaterialsFromSettingTheUniformsOfACollection) {
    Material3D material = Material3D::create({.shader = makeSurface()});
    EXPECT_THROW(material.set("test_paint", math::Color::white()), std::invalid_argument);
    EXPECT_THROW(material.set("test_reveal", std::array{0.0F, 0.0F, 0.0F, 1.0F}), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(material.get("test_paint")), std::invalid_argument);

    const graphics::Shader wash = graphics::Shader::parse(test::MaterialShaders::read("post-parameters"));
    PostMaterial3D post(fixture.engine().getGraphics(), {.shader = wash});
    EXPECT_NO_THROW(post.set("share", std::array{1.0F}));
    EXPECT_THROW(post.set("wash", math::Color::white()), std::invalid_argument);
    graphics::ShaderValues values;
    values.set(wash, "lens", math::Color::white());
    EXPECT_THROW(post.setValues(values), std::invalid_argument);
}

// Every material of the shader draws with the numbers of the scene and of the camera of its view, and a change reaches them in the next frame.
TEST_F(Parameters3DTest, GivesEveryMaterialTheNumbersOfTheSceneAndOfTheCamera) {
    const Mesh3D box = Mesh3D::create(fixture.engine().getGraphics(), Primitives3D::box({}));
    static_cast<void>(world->add({.mesh = box, .materials = {Material3D::create({.model = Material3D::Model::Unlit, .shader = makeSurface()})}}));
    getRenderer().setParameters("ground", "test_shift", std::array{0.5F, 0.0F, 0.0F});
    getRenderer().setParameters("look", "test_paint", std::array{0.25F, 0.5F, 0.75F});
    setReveal(camera.parameters, 3.0F);
    renderWorldEachFrame();
    fixture.device().getGpu().setRecordingDraws(true);
    ASSERT_NO_THROW(fixture.frames(2));
    EXPECT_EQ(readNumber<float>(getLastBlock(kGroundSlot), 0), 0.5F);
    EXPECT_EQ(readNumber<float>(getLastBlock(kLookSlot), 4), 0.5F);
    EXPECT_EQ(readNumber<float>(getLastBlock(kRevealSlot), 12), 3.0F);

    getRenderer().setParameters("ground", "test_shift", std::array{1.5F, 0.0F, 0.0F});
    setReveal(camera.parameters, 5.0F);
    ASSERT_NO_THROW(fixture.frames(1));
    EXPECT_EQ(readNumber<float>(getLastBlock(kGroundSlot), 0), 1.5F);
    EXPECT_EQ(readNumber<float>(getLastBlock(kRevealSlot), 12), 5.0F);
}

// An effect of the scene that reads parameters changes the light of a still view when they change, which lets the antialiasing gather its frames again.
TEST_F(Parameters3DTest, SettlesTheViewOfAPostMaterialWhenItsParametersChange) {
    const graphics::Shader shader = graphics::Shader::parse(test::MaterialShaders::read("post-parameters"));
    const auto material = std::make_shared<PostMaterial3D>(fixture.engine().getGraphics(), PostMaterial3D::Options{.shader = shader, .stage = PostEffect3D::Stage::Scene});
    const core::Connection connection = getRenderer().addPostEffect("wash", material);
    static_cast<void>(world->add({.mesh = Mesh3D::create(fixture.engine().getGraphics(), Primitives3D::box({})), .materials = {Material3D::create()}}));
    camera.post.effects = {{"wash"}};
    renderWorldEachFrame();
    fixture.frames(3);
    EXPECT_FALSE(getRenderer().isSettling());

    getRenderer().setParameters("weather", "wash", math::Color{1.0F, 0.5F, 0.5F, 1.0F});
    fixture.frames(1);
    EXPECT_TRUE(getRenderer().isSettling());
}

// Plugins of every language set the parameters of the scene through the contract.
TEST_F(Parameters3DTest, TakesTheParametersOfPluginsThroughTheContract) {
    const Parameters3DClient parameters = fixture.engine().getClient<Parameters3DClient>();
    parameters.set("wind", "strength", std::array{0.5F});
    const Parameters3D::Collection* wind = getRenderer().getParameters().find("wind");
    ASSERT_NE(wind, nullptr);
    EXPECT_EQ(wind->values.front().numbers, std::vector<float>{0.5F});
    EXPECT_THROW(parameters.set("strong wind", "strength", std::array{0.5F}), core::ContractError);
    EXPECT_TRUE(parameters.remove("wind"));
    EXPECT_FALSE(parameters.remove("wind"));
}

} // namespace haylen::graphics3d
