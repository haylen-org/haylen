#include <gtest/gtest.h>

#include <optional>
#include <utility>

#include "haylen/core/AppError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/platform/DevelopmentSession.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::platform {

class HotReloadPluginTest : public ::testing::Test {
  protected:
    // The failure of a shader that the development server could not compile, as the connection reads it from the server.
    [[nodiscard]] static core::AppError makeShaderFailure() {
        core::AppError failure("content/shaders/glow.glsl:12: The name is unknown.", {.message = "The name is unknown.", .file = "content/shaders/glow.glsl", .line = 12});
        failure.setCode(core::AppError::Code::Syntax);
        return failure;
    }

    // Hands hot reload how the sources that the server builds turned out and plays a frame.
    void build(std::optional<core::AppError> failure) {
        fixture.developmentSession().addBuildResult(std::move(failure));
        fixture.engine().frame(1.0 / 60.0);
    }

    test::EngineFixture fixture{{{"source/main.lua", ""}}, nullptr, {.development = true}};
};

// A shader that does not compile shows on the error screen at its file and line, and the app resumes once every shader compiled again.
TEST_F(HotReloadPluginTest, ShowsAShaderThatDoesNotCompileUntilItCompilesAgain) {
    build(makeShaderFailure());
    const core::AppError* shown = fixture.engine().getError();
    ASSERT_NE(shown, nullptr);
    EXPECT_EQ(shown->getFile(), "content/shaders/glow.glsl");
    EXPECT_EQ(shown->getLine(), 12);
    EXPECT_EQ(shown->getMessage(), "The name is unknown.");
    EXPECT_EQ(shown->getCode(), core::AppError::Code::Syntax);

    build(std::nullopt);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// Shaders that compile again leave the error screen of another error as it is, since only a fix of that error resumes the app.
TEST_F(HotReloadPluginTest, KeepsAnotherErrorWhenTheShadersCompileAgain) {
    fixture.engine().reportError("The scene failed.");
    build(makeShaderFailure());
    build(std::nullopt);
    const core::AppError* shown = fixture.engine().getError();
    ASSERT_NE(shown, nullptr);
    EXPECT_EQ(shown->getMessage(), "The scene failed.");
}

} // namespace haylen::platform
