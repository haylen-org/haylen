#include <gtest/gtest.h>

#include <cstddef>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/AppError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/debug/DebugPlugin.hpp"
#include "haylen/platform/DevelopmentSession.hpp"
#include "haylen/platform/HotReloadPlugin.hpp"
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

    // The hot reload of the code of a language that reloads nothing.
    class EmptyScripts final : public HotReloadPlugin::Scripts {
      public:
        [[nodiscard]] bool isLoaded(std::string_view) const override {
            return false;
        }
        [[nodiscard]] std::string findRestartReason(core::Engine&, const std::string&) const override {
            return {};
        }
        void remove(core::Engine&, const std::string&) override {}
        [[nodiscard]] bool reload(core::Engine&, const std::vector<std::string>&, HotReloadPlugin::Report&, std::string&) override {
            return true;
        }
    };

    // The development tools of a language that debug nothing.
    class EmptyExtension final : public DevelopmentSession::Extension {
      public:
        [[nodiscard]] bool isHalted() const noexcept override {
            return false;
        }
        void receive(core::Json) override {}
        void disconnect() override {}
    };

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

// A second language never takes the debugger, the reload or the memory of the first one, and a language that stopped leaves its place.
TEST_F(HotReloadPluginTest, KeepsTheFirstLanguageThatFillsAHook) {
    DevelopmentSession& session = fixture.developmentSession();
    session.setExtension(std::make_unique<EmptyExtension>());
    const DevelopmentSession::Extension* first = session.getExtension();
    EXPECT_THROW(session.setExtension(std::make_unique<EmptyExtension>()), std::logic_error);
    EXPECT_EQ(session.getExtension(), first);

    HotReloadPlugin& reload = fixture.engine().getService<HotReloadPlugin>();
    EmptyScripts scripts;
    EmptyScripts others;
    reload.setScripts(&scripts);
    EXPECT_THROW(reload.setScripts(&others), std::logic_error);
    reload.setScripts(nullptr);
    reload.setScripts(&others);
    reload.setScripts(nullptr);

    debug::DebugPlugin& debug = fixture.engine().getService<debug::DebugPlugin>();
    debug.setScriptMemory([] { return std::size_t{1}; });
    EXPECT_THROW(debug.setScriptMemory([] { return std::size_t{2}; }), std::logic_error);
    EXPECT_EQ(debug.getScriptMemory(), 1U);
}

} // namespace haylen::platform
