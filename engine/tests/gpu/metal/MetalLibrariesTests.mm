#import <Metal/Metal.h>

#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

#include "core/EmbeddedFiles.hpp"
#include "gpu/support/GpuFixture.hpp"
#include "graphics/ShaderPackage.hpp"
#include "graphics/ShaderResource.hpp"
#include "haylen/graphics/Shader.hpp"
#include "support/TestFiles.hpp"
#include "support/TestPaths.hpp"

namespace haylen::gpu {

class GpuMetalLibrariesTest : public test::GpuFixture {
  protected:
    // Whether the package holds a Metal library next to the source of the stage that Metal loads and that has the entry point of the stage.
    static ::testing::AssertionResult loads(id<MTLDevice> metal, const graphics::ShaderPackage& package, std::size_t source, std::string_view entry) {
        const graphics::ShaderPackage::SourceBytes bytes = package.getSource(source);
        if (bytes.library.empty()) {
            return ::testing::AssertionFailure() << "The package holds no library for the source " << source << ".";
        }

        dispatch_data_t code = dispatch_data_create(bytes.library.data(), bytes.library.size(), nil, DISPATCH_DATA_DESTRUCTOR_DEFAULT);
        NSError* failure = nil;
        id<MTLLibrary> loaded = [metal newLibraryWithData:code error:&failure];
        if (loaded == nil) {
            return ::testing::AssertionFailure() << "Metal does not load the library of the source " << source << ": " << (failure == nil ? "no reason" : failure.localizedDescription.UTF8String);
        }

        NSString* function = [[NSString alloc] initWithBytes:entry.data() length:entry.size() encoding:NSUTF8StringEncoding];
        if ([loaded newFunctionWithName:function] == nil) {
            return ::testing::AssertionFailure() << "The library of the source " << source << " has no function \"" << entry << "\".";
        }

        return ::testing::AssertionSuccess();
    }
};

// Every stage of every program of the renderer, the embedded packages of 2D and the packages of 3D of the build, loads from a Metal library of its package, so no app compiles the Metal source of the renderer when it starts.
TEST_P(GpuMetalLibrariesTest, HoldsALibraryForEveryStageOfTheRenderer) {
    if (GetParam() != gpu::Api::Metal) {
        GTEST_SKIP() << "Only the Metal device loads Metal libraries.";
    }

    std::vector<std::vector<std::uint8_t>> packages;
    for (const std::span<const std::uint8_t> bytes : {core::EmbeddedFiles::getSpriteShader(), core::EmbeddedFiles::getTextShader(), core::EmbeddedFiles::getMeshShader(), core::EmbeddedFiles::getBlendShader(), core::EmbeddedFiles::getCompositeShader(), core::EmbeddedFiles::getLightShader(), core::EmbeddedFiles::getMetaballShader(), core::EmbeddedFiles::getRecolorShader(), core::EmbeddedFiles::getEffectShader(), core::EmbeddedFiles::getShapeShader(), core::EmbeddedFiles::getBackdropShader(), core::EmbeddedFiles::getGlassShader(), core::EmbeddedFiles::getFilterShader(), core::EmbeddedFiles::getProgressiveShader()}) {
        packages.emplace_back(bytes.begin(), bytes.end());
    }

    for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(test::TestPaths::getShaders() / "haylen-shaders")) {
        packages.push_back(test::TestFiles::read(entry.path()));
    }

    const auto language = static_cast<std::size_t>(device().getLanguage());
    id<MTLDevice> metal = MTLCreateSystemDefaultDevice();
    ASSERT_NE(metal, nil);

    int stages = 0;
    for (const std::vector<std::uint8_t>& bytes : packages) {
        const graphics::Shader shader = graphics::Shader::parse(bytes);
        const std::shared_ptr<graphics::ShaderResource>& resource = shader.getResource();
        for (const auto& [name, info] : resource->programs) {
            ASSERT_TRUE(info.targets[language].has_value()) << "The program \"" << resource->name << "/" << name << "\" has no Metal code.";
            const graphics::ShaderResource::Target& target = *info.targets[language];
            const graphics::ShaderResource::InterfaceInfo& interface = resource->interfaces[target.interfaceIndex];
            EXPECT_TRUE(loads(metal, *resource->package, target.vertex, interface.vertexEntry)) << "In the vertex stage of \"" << resource->name << "/" << name << "\".";
            EXPECT_TRUE(loads(metal, *resource->package, target.fragment, interface.fragmentEntry)) << "In the fragment stage of \"" << resource->name << "/" << name << "\".";
            stages += 2;
        }
    }

    EXPECT_GT(stages, 0);
}

INSTANTIATE_TEST_SUITE_P(Devices, GpuMetalLibrariesTest, ::testing::ValuesIn(test::GpuFixture::getTestedApis()), test::GpuFixture::nameApi);
GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(GpuMetalLibrariesTest);

} // namespace haylen::gpu
