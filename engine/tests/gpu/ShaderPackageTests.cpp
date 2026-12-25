#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>
#include <set>
#include <span>
#include <string>
#include <vector>

#include "core/EmbeddedFiles.hpp"
#include "gpu/support/GpuFixture.hpp"
#include "graphics/ResourceGraveyard.hpp"
#include "graphics/ShaderResource.hpp"
#include "haylen/graphics/Shader.hpp"

namespace haylen::gpu {

class GpuShaderPackageTest : public test::GpuFixture {
  protected:
    // Makes a pipeline that hands the program every vertex input and color target of its reflection, whose bindings the graphics API then checks against the code. The borders of the sides of a box are the inputs of 2D that hold whole numbers.
    void makePipeline(const Device::Program program, const graphics::ShaderResource::LayoutInfo& layout) {
        std::vector<Device::VertexAttribute> attributes;
        int stride = 0;
        for (const graphics::ShaderResource::Attribute& attribute : layout.attributes) {
            const bool whole = attribute.name.starts_with("box_side_");
            attributes.push_back({.location = attribute.location, .offset = stride, .format = whole ? Device::VertexFormat::UInt : Device::VertexFormat::Float4});
            stride += whole ? 4 : 16;
        }

        const std::array<Device::VertexBufferLayout, 1> buffers{{{.stride = stride}}};
        const std::vector<Device::ColorTarget> colors(static_cast<std::size_t>(layout.outputs));
        const Device::Pipeline pipeline = device().makePipeline({.program = program, .buffers = std::span(buffers).first(attributes.empty() ? 0 : 1), .attributes = attributes, .colors = colors, .label = "haylen-test-reflection"});
        EXPECT_TRUE(pipeline.isValid());
        device().destroy(pipeline);
    }
};

// The code that the shader compiler writes for the language of each device compiles, links and fits the bindings of the device for every program and variant of the renderer, including the ones no reference scene draws, besides those of cube arrays on a device without them, and the graphics API makes a pipeline of one program of each reflection from what the package says of its inputs, bindings and outputs.
TEST_P(GpuShaderPackageTest, MakesEveryProgramOfTheRenderer) {
    const std::array<std::span<const std::uint8_t>, 18> packages{
        core::EmbeddedFiles::getSpriteShader(), core::EmbeddedFiles::getTextShader(), core::EmbeddedFiles::getMeshShader(), core::EmbeddedFiles::getBlendShader(), core::EmbeddedFiles::getCompositeShader(), core::EmbeddedFiles::getLightShader(), core::EmbeddedFiles::getMetaballShader(), core::EmbeddedFiles::getFieldShader(), core::EmbeddedFiles::getProgressiveShader(), core::EmbeddedFiles::getRecolorShader(), core::EmbeddedFiles::getEffectShader(), core::EmbeddedFiles::getShapeShader(), core::EmbeddedFiles::getBoxShader(), core::EmbeddedFiles::getBackdropShader(), core::EmbeddedFiles::getGlassShader(), core::EmbeddedFiles::getFilterShader(), core::EmbeddedFiles::getStreamShader(), core::EmbeddedFiles::getTexelsShader(),
    };
    const auto programGraveyard = std::make_shared<graphics::ResourceGraveyard>();
    int programs = 0;
    for (const std::span<const std::uint8_t> bytes : packages) {
        const graphics::Shader shader = graphics::Shader::parse(bytes);
        const std::shared_ptr<graphics::ShaderResource>& resource = shader.getResource();
        resource->graveyard = programGraveyard;
        std::set<const graphics::ShaderResource::LayoutInfo*> reflections;
        for (const auto& [name, info] : resource->programs) {
            const graphics::ShaderResource::LayoutInfo& layout = resource->getLayout(name, device());
            const bool samplesCubeArrays = std::ranges::find(layout.textures, Device::TextureType::CubeArray, &graphics::ShaderResource::TextureInfo::type) != layout.textures.end();
            if (samplesCubeArrays && !capabilities().cubeArrays) {
                continue;
            }

            const std::string label = "The program \"" + resource->name + "/" + std::string(name) + "\" did not make.";
            EXPECT_NO_THROW(static_cast<void>(resource->getProgram(device(), getPreparations(), name))) << label;
            ++programs;

            if (!info.compute && reflections.insert(&layout).second) {
                EXPECT_NO_THROW(makePipeline(resource->getProgram(device(), getPreparations(), name).program.get(), layout)) << label;
            }
        }
    }

    collect(device(), *programGraveyard);
    device().commit();
    EXPECT_GT(programs, 0);
}

INSTANTIATE_TEST_SUITE_P(Devices, GpuShaderPackageTest, ::testing::ValuesIn(test::GpuFixture::getTestedApis()), test::GpuFixture::nameApi);
GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(GpuShaderPackageTest);

} // namespace haylen::gpu
