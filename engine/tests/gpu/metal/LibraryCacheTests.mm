#import <Metal/Metal.h>

#include <gtest/gtest.h>

#include <cstddef>
#include <format>
#include <functional>
#include <string>
#include <vector>

#include "gpu/metal/LibraryCache.hpp"
#include "gpu/support/GpuFixture.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/SerialQueue.hpp"

namespace haylen::gpu {

class GpuLibraryCacheTest : public test::GpuFixture {
  protected:
    // A source of a fragment stage of its own, which no library of the build holds.
    static std::string makeSource(int index) {
        return std::format("#include <metal_stdlib>\nusing namespace metal;\nfragment float4 shade{}() {{ return float4({}.0 / 8.0); }}\n", index, index);
    }

    id<MTLDevice> metal = MTLCreateSystemDefaultDevice();
    core::JobSystem compileJobs{[](const std::string& error) { ADD_FAILURE() << error; }};
    core::SerialQueue compileQueue{compileJobs, core::JobSystem::Pool::Task};
};

// Prepared sources go to the compiler service of Metal, which compiles them side by side and calls back, and a program takes the library that the callback made and shares it with the next program of the same source.
TEST_P(GpuLibraryCacheTest, HandsProgramsTheLibrariesThatTheCompilerServiceMade) {
    if (GetParam() != gpu::Api::Metal) {
        GTEST_SKIP() << "Only the Metal device compiles libraries in the compiler service of Metal.";
    }

    ASSERT_NE(metal, nil);
    metal::LibraryCache cache(metal);
    std::vector<std::string> sources;
    std::vector<std::function<bool()>> checks;
    for (int index = 0; index < 8; ++index) {
        sources.push_back(makeSource(index));
        checks.push_back(cache.prepare(sources.back(), {}, compileQueue));
    }

    ASSERT_EQ(compileQueue.drain(), nullptr);
    for (std::size_t index = 0; index < sources.size(); ++index) {
        std::string error;
        id<MTLLibrary> library = cache.acquire(sources[index], {}, error);
        ASSERT_NE(library, nil) << error;
        EXPECT_TRUE(checks[index]());
        EXPECT_NE([library newFunctionWithName:@(std::format("shade{}", index).c_str())], nil);
        EXPECT_EQ(cache.acquire(sources[index], {}, error), library);
        cache.release(library);
        cache.release(library);
    }
}

// A prepared source that does not compile hands the program the reason of Metal, and leaves the cache, so the next program compiles it again.
TEST_P(GpuLibraryCacheTest, ReportsTheReasonOfAPreparedSourceThatDoesNotCompile) {
    if (GetParam() != gpu::Api::Metal) {
        GTEST_SKIP() << "Only the Metal device compiles libraries in the compiler service of Metal.";
    }

    ASSERT_NE(metal, nil);
    metal::LibraryCache cache(metal);
    const std::string broken = "fragment float4 shade() { return undeclared; }\n";
    const std::function<bool()> check = cache.prepare(broken, {}, compileQueue);
    ASSERT_EQ(compileQueue.drain(), nullptr);

    std::string error;
    EXPECT_EQ(cache.acquire(broken, {}, error), nil);
    EXPECT_TRUE(check()) << "A source that does not compile keeps no program waiting.";
    EXPECT_NE(error.find("undeclared"), std::string::npos) << error;

    std::string again;
    EXPECT_EQ(cache.acquire(broken, {}, again), nil);
    EXPECT_NE(again.find("undeclared"), std::string::npos) << again;
}

INSTANTIATE_TEST_SUITE_P(Devices, GpuLibraryCacheTest, ::testing::ValuesIn(test::GpuFixture::getTestedApis()), test::GpuFixture::nameApi);
GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(GpuLibraryCacheTest);

} // namespace haylen::gpu
