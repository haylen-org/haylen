#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/ScopedConnection.hpp"
#include "haylen/io/PackageWatcher.hpp"
#include "haylen/platform/DevelopmentSession.hpp"
#include "haylen/platform/HotReloadPlugin.hpp"
#include "haylen/platform/ReloadHandlerProvider.hpp"
#include "haylen/platform/ReloadHandlersClient.hpp"
#include "support/EngineFixture.hpp"
#include "support/Owners.hpp"

namespace haylen::platform {

class ReloadHandlersTest : public ::testing::Test {
  protected:
    // A handler of C++, such as one of the runtime of another language, which answers what the test asks and keeps the files it reloaded.
    class Compiler final : public HotReloadPlugin::Handler {
      public:
        [[nodiscard]] Result reload(core::Engine&, const std::string& path) override {
            reloaded.push_back(path);
            if (failure) {
                throw std::runtime_error("The script does not compile.");
            }

            return answer;
        }

        Result answer{.change = HotReloadPlugin::Change::InPlace, .reason = "The script compiled in place."};
        bool failure = false;
        std::vector<std::string> reloaded;
    };

    // A handler of a plugin of any language, through the contract.
    class Shaders final : public ReloadHandlerProvider {
      public:
        [[nodiscard]] ReloadHandlerClient::Result reload(std::string_view path) override {
            reloaded.emplace_back(path);
            return {.change = core::ApplicationClient::Change::NextLoad, .reason = "The next material that reads the shader takes it."};
        }

        std::vector<std::string> reloaded;
    };

    // Hands the paths to hot reload as a scan of the session does and returns the report of the batch.
    core::Json apply(const std::vector<std::string>& paths) {
        core::Json report;
        const core::ScopedConnection connection(fixture.engine().getService<HotReloadPlugin>().reloaded.connect([&report](const HotReloadPlugin::Report& value) { report = value.toJson(); }));
        fixture.developmentSession().addChanges(paths, ++revision);
        fixture.engine().frame(1.0 / 60.0);
        return report;
    }

    test::EngineFixture fixture{{{"source/main.lua", ""}, {"source/scripts/player.cs", "class Player {}"}, {"source/notes.txt", "Notes"}}, nullptr, {.development = true}};
    std::int64_t revision = 0;
};

// A handler takes the files of its folder and extension before the rules of hot reload, which never read a file under "source" that is not Lua, and they go back to those rules once it leaves.
TEST_F(ReloadHandlersTest, AHandlerDecidesHowTheFilesOfItsFolderAndExtensionReload) {
    HotReloadPlugin& plugin = fixture.engine().getService<HotReloadPlugin>();
    const auto compiler = std::make_shared<Compiler>();
    core::Connection connection = plugin.addHandler({.folder = "source/scripts", .extension = ".cs"}, compiler);

    core::Json report = apply({"source/scripts/player.cs", "source/notes.txt"});
    ASSERT_EQ(report.at("files").size(), 2U);
    EXPECT_EQ(report.at("files").at(0).at("path"), "source/notes.txt");
    EXPECT_EQ(report.at("files").at(0).at("change"), "ignored");
    EXPECT_EQ(report.at("files").at(1).at("change"), "inPlace");
    EXPECT_EQ(report.at("files").at(1).at("reason"), "The script compiled in place.");
    EXPECT_EQ(report.at("outcome"), "applied");
    EXPECT_EQ(compiler->reloaded, std::vector<std::string>{"source/scripts/player.cs"});

    compiler->failure = true;
    report = apply({"source/scripts/player.cs"});
    EXPECT_EQ(report.at("outcome"), "rejected");
    EXPECT_EQ(report.at("files").at(0).at("change"), "rejected");
    EXPECT_NE(report.at("files").at(0).at("reason").get<std::string>().find("The script does not compile."), std::string::npos);

    compiler->failure = false;
    connection.disconnect();
    report = apply({"source/scripts/player.cs"});
    EXPECT_EQ(report.at("files").at(0).at("change"), "ignored");
    EXPECT_EQ(compiler->reloaded.size(), 2U);
}

TEST_F(ReloadHandlersTest, AHandlerThatAnswersARestartRestartsTheAppForTheWholeBatch) {
    const auto compiler = std::make_shared<Compiler>();
    compiler->answer = {.change = HotReloadPlugin::Change::Restart, .reason = "The script changed a type, so the app restarts."};
    const core::Connection connection = fixture.engine().getService<HotReloadPlugin>().addHandler({.folder = "", .extension = ".cs"}, compiler);

    const core::Json report = apply({"source/scripts/player.cs"});
    EXPECT_EQ(report.at("outcome"), "restart");
    EXPECT_EQ(report.at("reason"), "The script changed a type, so the app restarts.");
    EXPECT_TRUE(fixture.engine().isRestartRequested());
}

TEST_F(ReloadHandlersTest, RefusesARuleWithoutAFolderOrAnExtensionOrOutsideThePackage) {
    HotReloadPlugin& plugin = fixture.engine().getService<HotReloadPlugin>();
    const auto compiler = std::make_shared<Compiler>();
    EXPECT_THROW(static_cast<void>(plugin.addHandler({}, compiler)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(plugin.addHandler({.folder = "native/web", .extension = ""}, compiler)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(plugin.addHandler({.folder = "", .extension = "cs"}, compiler)), std::invalid_argument);
    EXPECT_TRUE(io::PackageWatcher::isPackageFolder("plugins/maps/content/shaders"));
    EXPECT_FALSE(io::PackageWatcher::isPackageFolder("plugins/maps/android"));
}

// A plugin of any language adds a handler through the contract, whose files go back to the rules of hot reload once its owner ends.
TEST_F(ReloadHandlersTest, APluginAddsAHandlerThroughTheContractUntilItsOwnerEnds) {
    const auto lifetimes = fixture.engine().getClient<core::LifetimesClient>();
    const auto handlers = fixture.engine().getClient<ReloadHandlersClient>();
    const HaylenOwner owner = lifetimes.create({});
    Shaders shaders;
    const HaylenHandle handler = handlers.add("content/shaders", ".wgsl", shaders.getClient(), owner);
    EXPECT_THROW(handlers.add("", "", shaders.getClient(), test::Owners::make(fixture.engine())), core::ContractError);

    core::Json report = apply({"content/shaders/water.wgsl"});
    EXPECT_EQ(report.at("files").at(0).at("change"), "nextLoad");
    EXPECT_EQ(report.at("files").at(0).at("reason"), "The next material that reads the shader takes it.");
    EXPECT_EQ(shaders.reloaded, std::vector<std::string>{"content/shaders/water.wgsl"});

    lifetimes.end(owner);
    report = apply({"content/shaders/water.wgsl"});
    EXPECT_NE(report.at("files").at(0).at("reason"), "The next material that reads the shader takes it.");
    EXPECT_EQ(shaders.reloaded.size(), 1U);
    EXPECT_THROW(handlers.remove(handler), core::ContractError);
}

} // namespace haylen::platform
