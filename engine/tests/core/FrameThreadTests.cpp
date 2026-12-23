#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <future>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Buffer.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec3.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::core {

class FrameThreadTest : public ::testing::Test {
  protected:
    static constexpr std::string_view kNodes = "The nodes of a scene change only on the frame thread, and this call came from another thread. Finish the work of that thread first and make the change once its result is back on the frame thread.";
    static constexpr std::string_view kGpuObjects = "The textures, render targets and buffers of the GPU are made, changed and read only on the frame thread, and this call came from another thread. Finish the work of that thread first and make the change once its result is back on the frame thread.";

    static constexpr std::string_view kRenderWorld = "The render world of a scene changes only on the frame thread, and this call came from another thread. Finish the work of that thread first and make the change once its result is back on the frame thread.";

    // A call that a worker makes and the sentence that refuses it.
    struct Call {
        std::string_view name;
        std::string_view refusal;
        std::function<void()> run;
    };

    // Runs the call on a thread of its own and returns the sentence it threw, or an empty text when it passed.
    [[nodiscard]] static std::string runOnWorker(const std::function<void()>& call) {
        // clang-format off
        std::future<std::string> refusal = std::async(std::launch::async, [&call]() -> std::string {
            try {
                call();
            } catch (const std::logic_error& error) {
                return error.what();
            }

            return {};
        });
        // clang-format on
        return refusal.get();
    }

    test::EngineFixture fixture{};
};

// A job that touches the scene, its render world or the GPU would race the frame, so each call fails on its own thread before it changes anything.
TEST_F(FrameThreadTest, RefusesChangesOfNodesRenderWorldsAndObjectsOfTheGpuFromAWorker) {
    graphics::Device& graphics = fixture.engine().getGraphics();
    const graphics::Texture texture = graphics.createDynamicTexture(1, 1, math::Color::white());
    const std::shared_ptr<nodes3d::NodeTree3D> tree = nodes3d::NodeTree3D::create();
    nodes3d::Node3D node = tree->add({.name = "crate", .position = {1.0F, 0.0F, 0.0F}});
    tree->update();

    graphics3d::RenderWorld3D world;
    const std::array<std::byte, 4> bytes{};
    const std::array<std::uint8_t, 4> pixels{};
    // clang-format off
    const std::vector<Call> calls{
        {"add", kNodes, [&] { static_cast<void>(tree->add({.name = "barrel"})); }},
        {"move", kNodes, [&] { node.setPosition({2.0F, 0.0F, 0.0F}); }},
        {"rename", kNodes, [&] { node.setName("box"); }},
        {"destroy", kNodes, [&] { node.destroy(); }},
        {"texture", kGpuObjects, [&] { static_cast<void>(graphics.createTexture(graphics::Image(1, 1, math::Color::white()))); }},
        {"pixels", kGpuObjects, [&] { graphics.updateTexture(texture, pixels); }},
        {"target", kGpuObjects, [&] { static_cast<void>(graphics.createRenderTarget(1, 1)); }},
        {"buffer", kGpuObjects, [&] { static_cast<void>(graphics.createBuffer(bytes, {})); }},
        {"light", kRenderWorld, [&] { static_cast<void>(world.addLight({})); }},
    };
    // clang-format on

    for (const Call& call : calls) {
        EXPECT_EQ(runOnWorker(call.run), call.refusal) << call.name;
    }

    EXPECT_EQ(world.getLightCount(), 0U);

    // The jobs of a frame still read nodes that are up to date, and a read that would bring the tree up to date changes it.
    math::Vec3 seen{};
    EXPECT_EQ(runOnWorker([&] { seen = node.getWorldPosition(); }), "");
    EXPECT_EQ(seen, math::Vec3(1.0F, 0.0F, 0.0F));
    EXPECT_EQ(tree->size(), 1U);
    EXPECT_EQ(node.getName(), "crate");
    node.setPosition({3.0F, 0.0F, 0.0F});
    EXPECT_EQ(runOnWorker([&] { seen = node.getWorldPosition(); }), kNodes);
    EXPECT_EQ(node.getWorldPosition(), math::Vec3(3.0F, 0.0F, 0.0F));
}

} // namespace haylen::core
