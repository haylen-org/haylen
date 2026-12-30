#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <set>
#include <string>
#include <vector>

#include "gpu/PipelineKey.hpp"
#include "haylen/gpu/Device.hpp"

namespace haylen::gpu {

class PipelineKeyTest : public ::testing::Test {
  protected:
    // The parts of a program and of a pipeline that a test changes one at a time, which hold the memory that their descriptions point to.
    struct Parts {
        std::string vertex = "vertex";
        std::string fragment = "fragment";
        std::uint64_t constants = 1;
        std::vector<Device::Attribute> names{{.location = 0, .name = "position"}};
        std::vector<Device::VertexBufferLayout> buffers{{.stride = 16}};
        std::vector<Device::VertexAttribute> attributes{{.location = 0, .buffer = 0, .offset = 0, .format = Device::VertexFormat::Float2}};
        std::vector<Device::ColorTarget> colors{Device::ColorTarget{}};
        Device::PipelineDesc desc{};
        int views = 1;
    };

    using Change = std::function<void(Parts&)>;

    [[nodiscard]] static PipelineKey makeKey(Parts& parts) {
        const PipelineKey program = PipelineKey::ofProgram({.vertex = {.source = parts.vertex}, .fragment = {.source = parts.fragment}, .attributes = parts.names, .views = parts.views, .constants = parts.constants});
        parts.desc.buffers = parts.buffers;
        parts.desc.attributes = parts.attributes;
        parts.desc.colors = parts.colors;
        return PipelineKey::ofPipeline(program, parts.desc);
    }

    [[nodiscard]] static PipelineKey makeKey(const Change& change) {
        Parts parts;
        change(parts);
        return makeKey(parts);
    }
};

// The keys name files that outlive the process, so a key holds no address, no label and no order of creation, only what the pipeline is made from.
TEST_F(PipelineKeyTest, NamesTheSamePipelineByTheSameKeyInEveryRun) {
    Parts first;
    Parts second;
    second.desc.label = "Another label";
    second.desc.program = {.id = 7};
    EXPECT_EQ(makeKey(first), makeKey(second));
}

// Every part of a program and of a pipeline that changes what the driver compiles changes the key, so no pipeline ever draws with the code of another.
TEST_F(PipelineKeyTest, ChangesWithEveryPartThatTheDriverCompiles) {
    const std::vector<Change> changes{
        // clang-format off
        [](Parts&) {},
        [](Parts& parts) { parts.vertex = "vertex2"; },
        [](Parts& parts) { parts.fragment = "fragment2"; },
        [](Parts& parts) { parts.constants = 2; },
        [](Parts& parts) { parts.views = 2; },
        [](Parts& parts) { parts.names[0].name = "normal"; },
        [](Parts& parts) { parts.names[0].location = 1; },
        [](Parts& parts) { parts.buffers[0].stride = 20; },
        [](Parts& parts) { parts.buffers[0].perInstance = true; },
        [](Parts& parts) { parts.attributes[0].location = 1; },
        [](Parts& parts) { parts.attributes[0].offset = 4; },
        [](Parts& parts) { parts.attributes[0].format = Device::VertexFormat::Float3; },
        [](Parts& parts) { parts.attributes.clear(); },
        [](Parts& parts) { parts.colors[0].format = Device::PixelFormat::Rgba16Float; },
        [](Parts& parts) { parts.colors[0].blend.enabled = !parts.colors[0].blend.enabled; },
        [](Parts& parts) { parts.colors.push_back({}); },
        [](Parts& parts) { parts.colors.clear(); },
        [](Parts& parts) { parts.desc.primitive = Device::Primitive::Lines; },
        [](Parts& parts) { parts.desc.depthStencil.format = Device::PixelFormat::Depth32Float; },
        [](Parts& parts) { parts.desc.depthStencil.format = Device::PixelFormat::Rgba8; },
        [](Parts& parts) { parts.desc.depthStencil.depthWrite = !parts.desc.depthStencil.depthWrite; },
        [](Parts& parts) { parts.desc.depthStencil.stencilEnabled = true; },
        [](Parts& parts) { parts.desc.depthStencil.stencilFront.pass = Device::StencilOperation::Replace; },
        [](Parts& parts) { parts.desc.depthStencil.stencilBack.pass = Device::StencilOperation::Replace; },
        [](Parts& parts) { parts.desc.depthStencil.depthBias = 1.0F; },
        [](Parts& parts) { parts.desc.depthStencil.depthBiasSlope = 1.0F; },
        [](Parts& parts) { parts.desc.cullMode = Device::CullMode::Front; },
        [](Parts& parts) { parts.desc.sampleCount = 4; },
        [](Parts& parts) { parts.desc.alphaToCoverage = true; },
        [](Parts& parts) { parts.desc.swapchain = true; },
        [](Parts& parts) { parts.desc.colorOnly = true; },
        // clang-format on
    };

    std::set<PipelineKey> keys;
    for (std::size_t index = 0; index < changes.size(); ++index) {
        EXPECT_TRUE(keys.insert(makeKey(changes[index])).second) << "The change " << index << " leaves the key of another one.";
    }
}

} // namespace haylen::gpu
