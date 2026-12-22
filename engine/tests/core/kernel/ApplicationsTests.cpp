#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>

#include "TinyLanguage.h"
#include "haylen/core/AppError.hpp"
#include "haylen/core/Application.hpp"
#include "haylen/core/Applications.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "support/DefinedPlugin.hpp"
#include "support/EngineFixture.hpp"
#include "support/LogListener.hpp"
#include "support/TestApplication.hpp"

namespace haylen::core {

// The kinds of apps that language runtimes add to the process, and the apps of such a kind, which the player starts through the runtime of the plugin `c-tiny`, written in C.
class ApplicationsTest : public ::testing::Test {
  protected:
    // The counts of the runtime of the tiny language.
    struct TinyCounts {
        std::uint32_t starts = 0;
        std::uint32_t stops = 0;
        std::uint32_t lines = 0;
    };

    [[nodiscard]] static Applications::Factory makeFactory() {
        return [] { return std::make_unique<test::TestApplication>(nullptr); };
    }

    [[nodiscard]] static TinyCounts getCounts(const Engine& engine) {
        const HaylenObject tiny = engine.findObject(Names::intern(TEST_TINY_SERVICE));
        const auto& table = *static_cast<const TestTinyTable*>(tiny.table);
        return {.starts = table.getStarts(tiny.self), .stops = table.getStops(tiny.self), .lines = table.getLines(tiny.self)};
    }

    // The options of a fixture whose process runs the tiny language.
    [[nodiscard]] static test::EngineFixture::Options withTiny() {
        return {.processPlugins = [](PluginSet& set) { set.add("c-tiny", &haylen_plugin_c_tiny); }};
    }

    // The files of an app of the kind `tiny` whose entry holds the text.
    [[nodiscard]] static std::map<std::string, std::string> makeTinyApp(std::string entry) {
        return {{"haylen.json", R"({"kind": "tiny"})"}, {"source/tiny/main.tiny", std::move(entry)}};
    }
};

TEST_F(ApplicationsTest, AddsAKindUntilItsConnectionOrItsOwnerEnds) {
    Applications applications;
    LifetimeSource owner;
    Connection added = applications.add("csharp", makeFactory(), owner.getLifetime());
    EXPECT_TRUE(applications.has("csharp"));
    EXPECT_NE(applications.create("csharp"), nullptr);

    added.disconnect();
    EXPECT_FALSE(applications.has("csharp"));
    EXPECT_THROW((void)applications.create("csharp"), std::runtime_error);

    {
        LifetimeSource ending;
        (void)applications.add("tiny2", makeFactory(), ending.getLifetime());
        EXPECT_TRUE(applications.has("tiny2"));
    }

    EXPECT_FALSE(applications.has("tiny2"));
}

TEST_F(ApplicationsTest, RefusesTheKindsOfTheProgramNamesThatAreNoKindAndAKindAddedTwice) {
    Applications applications;
    LifetimeSource owner;
    (void)applications.add("tiny", makeFactory(), owner.getLifetime());

    EXPECT_THROW((void)applications.add(std::string(Applications::kLua), makeFactory(), owner.getLifetime()), std::invalid_argument);
    EXPECT_THROW((void)applications.add(std::string(Applications::kCpp), makeFactory(), owner.getLifetime()), std::invalid_argument);
    EXPECT_THROW((void)applications.add("Tiny", makeFactory(), owner.getLifetime()), std::invalid_argument);
    EXPECT_THROW((void)applications.add("2d", makeFactory(), owner.getLifetime()), std::invalid_argument);
    EXPECT_THROW((void)applications.add("c-sharp", makeFactory(), owner.getLifetime()), std::invalid_argument);
    EXPECT_THROW((void)applications.add("tiny", makeFactory(), owner.getLifetime()), std::invalid_argument);
    EXPECT_THROW((void)applications.add("basic", nullptr, owner.getLifetime()), std::invalid_argument);
}

TEST_F(ApplicationsTest, PlaysAnAppOfTheKindOfALanguageRuntimeThroughItsRuntime) {
    std::string logged;
    test::LogListener listener([&logged](Log::Level, std::string_view message) { logged += message; });
    test::EngineFixture fixture(makeTinyApp("log Hello from tiny\n\nlog Goodbye from tiny\n"), nullptr, withTiny());
    fixture.frames(2);

    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_NE(logged.find("Hello from tiny"), std::string::npos);
    EXPECT_NE(logged.find("Goodbye from tiny"), std::string::npos);
    const TinyCounts first = getCounts(fixture.engine());
    EXPECT_EQ(first.starts, 1U);
    EXPECT_EQ(first.stops, 0U);
    EXPECT_EQ(first.lines, 2U);

    // A restart stops the app through its runtime and starts it again, while the runtime of the process stays.
    fixture.restart();
    fixture.frames(2);
    const TinyCounts second = getCounts(fixture.engine());
    EXPECT_EQ(second.starts, 2U);
    EXPECT_EQ(second.stops, 1U);
    EXPECT_EQ(second.lines, 4U);
}

// A runtime that the program links in as a plugin of the process joins the process before any package opens, with the service that `haylen.json` chooses it for over another plugin of the process that provides the same, and the engine leaves that choice to the process.
TEST_F(ApplicationsTest, StartsTheRuntimeThatTheProgramLinksInForTheProcess) {
    static const std::array<std::string_view, 1> kChooses{TEST_TINY_SERVICE};
    static constexpr int kOtherTable = 0;
    std::map<std::string, std::string> files = makeTinyApp("log Hello from tiny\n");
    files["haylen.json"] = std::string(R"({"kind": "tiny", "engine": {"choose": {")") + TEST_TINY_SERVICE + R"(": "c-tiny"}}})";
    // clang-format off
    const auto other = [](PluginSet& set) {
        set.add(std::make_unique<test::DefinedPlugin>([](PluginDefinition& definition) {
            definition.setId("test.other-tiny");
            definition.setScope(PluginDefinition::Scope::Process);
            definition.provide(TEST_TINY_SERVICE, {&kOtherTable, nullptr});
        }));
    };
    // clang-format on

    test::EngineFixture fixture(std::move(files), nullptr, {.processPlugins = other, .appPlugins = {{.id = "c-tiny", .entry = &haylen_plugin_c_tiny, .scope = PluginDefinition::Scope::Process, .chooses = kChooses}}});
    fixture.frames(2);

    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_EQ(getCounts(fixture.engine()).lines, 1U);
}

TEST_F(ApplicationsTest, ShowsTheErrorOfTheRuntimeWhenTheEntryOfAnAppFails) {
    test::EngineFixture fixture(makeTinyApp("log Starting\nfail The tiny app broke on purpose.\n"), nullptr, withTiny());
    fixture.frames(2);

    const AppError* error = fixture.engine().getError();
    ASSERT_NE(error, nullptr);
    EXPECT_NE(error->getMessage().find("The tiny app broke on purpose."), std::string::npos);
}

TEST_F(ApplicationsTest, ShowsWhichFileAnAppOfTheKindLacks) {
    test::EngineFixture fixture({{"haylen.json", R"({"kind": "tiny"})"}}, nullptr, withTiny());
    fixture.frames(2);

    const AppError* error = fixture.engine().getError();
    ASSERT_NE(error, nullptr);
    EXPECT_NE(error->getMessage().find("source/tiny/main.tiny"), std::string::npos);
}

TEST_F(ApplicationsTest, ShowsTheKindOfAnAppThatNoRuntimeOfTheProcessRuns) {
    test::EngineFixture fixture({{"haylen.json", R"({"kind": "basic"})"}});
    fixture.frames(2);

    const AppError* error = fixture.engine().getError();
    ASSERT_NE(error, nullptr);
    EXPECT_NE(error->getMessage().find("\"basic\""), std::string::npos);
}

} // namespace haylen::core
