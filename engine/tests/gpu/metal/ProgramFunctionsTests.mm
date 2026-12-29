#import <Metal/Metal.h>

#include <gtest/gtest.h>

#include <array>
#include <chrono>
#include <future>
#include <memory>
#include <stdexcept>

#include "gpu/metal/ProgramFunctions.hpp"

namespace haylen::gpu::metal {

class ProgramFunctionsTest : public testing::Test {
  protected:
    // A fragment function that takes a constant beside one that takes none.
    static constexpr const char* kSource = "#include <metal_stdlib>\nusing namespace metal;\nconstant bool bright [[function_constant(3)]];\nfragment float4 shade() { return float4(bright ? 1.0 : 0.5); }\nfragment float4 plain() { return float4(1.0); }\n";

    void SetUp() override {
        NSError* error = nil;
        library = [MTLCreateSystemDefaultDevice() newLibraryWithSource:@(kSource) options:nil error:&error];
        ASSERT_NE(library, nil) << error.localizedDescription.UTF8String;
    }

    std::shared_ptr<ProgramFunctions> make(const char* entry) {
        const std::array<ProgramFunctions::Stage, 1> stages{{{.library = library, .entry = entry}}};
        return std::make_shared<ProgramFunctions>(stages, 1ULL << 3U, "glow", "glow");
    }

    id<MTLLibrary> library = nil;
};

// The first pipeline that compiles in the background sets the constants on the threads of Metal, and one that compiles at once meanwhile waits for them instead of setting them twice.
TEST_F(ProgramFunctionsTest, SetsTheConstantsOnceForEveryPipelineOfTheProgram) {
    const std::shared_ptr<ProgramFunctions> functions = make("shade");
    std::promise<void> done;
    functions->prepare([&done] { done.set_value(); });
    id<MTLFunction> taken = functions->get(0);
    ASSERT_NE(taken, nil);
    EXPECT_EQ(taken.functionType, MTLFunctionTypeFragment);
    ASSERT_EQ(done.get_future().wait_for(std::chrono::seconds(30)), std::future_status::ready);
    EXPECT_EQ(functions->get(0), taken);

    bool again = false;
    functions->prepare([&again] { again = true; });
    EXPECT_TRUE(again);
}

TEST_F(ProgramFunctionsTest, TakesAFunctionWithoutConstantsAsItsLibraryHoldsItAndRefusesAnUnknownName) {
    bool ready = false;
    const std::shared_ptr<ProgramFunctions> functions = make("plain");
    functions->prepare([&ready] { ready = true; });
    EXPECT_TRUE(ready);
    EXPECT_NE(functions->get(0), nil);
    EXPECT_THROW(make("missing"), std::runtime_error);
}

} // namespace haylen::gpu::metal
