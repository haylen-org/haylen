#include <gtest/gtest.h>

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/AppConfig.hpp"
#include "haylen/lua/Application.hpp"
#include "runtime/Config.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua {

class ConfigTest : public ::testing::Test {
  protected:
    static constexpr std::array<std::string_view, 1> kSections{Config::kSection};

    // Returns the message that refuses the `lua` section, or an empty text when the section is valid.
    [[nodiscard]] static std::string refusal(const std::string& section) {
        try {
            static_cast<void>(Config::fromJson(haylen::core::Json::parse(section)));
        } catch (const std::invalid_argument& error) {
            return error.what();
        }

        return {};
    }

    // The order that `pairs` visits the keys of a table of names in, in an app whose `lua.hashSeed` is the seed.
    [[nodiscard]] static std::string visitStringKeys(const std::string& seed) {
        test::LuaFixture fixture({{"haylen.json", R"({"name": "Lua Config", "identifier": "com.haylen.app.tests", "lua": {"hashSeed": )" + seed + "}}"}, {"source/main.lua", ""}});
        return fixture.lua("local keys = {} for _, name in ipairs({'wood', 'stone', 'iron', 'gold', 'food', 'water'}) do keys[name] = #name end "
                           "local order = {} for key in pairs(keys) do order[#order + 1] = key end return table.concat(order, ' ')");
    }
};

TEST_F(ConfigTest, ReadsTheLuaSectionOfTheApp) {
    const haylen::core::AppConfig app = haylen::core::AppConfig::fromJson(haylen::core::Json::parse(R"({"lua": {"autoloads": ["state.player"], "reload": "restart", "executionBudget": 2.5, "memoryBudget": 64, "hashSeed": 4294967295}})"), kSections);
    const Config config = Config::fromConfig(app);

    EXPECT_EQ(config.autoloads, std::vector<std::string>{"state.player"});
    EXPECT_EQ(config.reload, Config::Reload::Restart);
    EXPECT_EQ(config.executionBudget, std::chrono::milliseconds(2500));
    EXPECT_EQ(config.memoryBudget, std::size_t{64} * 1024 * 1024);
    EXPECT_EQ(config.hashSeed, std::optional<std::uint32_t>(4294967295U));
    EXPECT_EQ(Config::fromJson(config.toJson()).toJson(), config.toJson());

    const Config defaults = Config::fromConfig(haylen::core::AppConfig::fromJson(haylen::core::Json::object(), kSections));
    EXPECT_TRUE(defaults.autoloads.empty());
    EXPECT_EQ(defaults.reload, Config::Reload::Module);
    EXPECT_EQ(defaults.executionBudget, std::chrono::milliseconds(5000));
    EXPECT_EQ(defaults.memoryBudget, std::size_t{1024} * 1024 * 1024);
    EXPECT_FALSE(defaults.hashSeed.has_value());
}

TEST_F(ConfigTest, RefusesWrongValuesWithTheirKey) {
    EXPECT_EQ(refusal(R"({"autoload": ["state"]})"), "Unknown key \"autoload\" in the \"lua\" section of \"haylen.json\".");
    EXPECT_EQ(refusal(R"({"autoloads": "state"})"), "The value of \"lua.autoloads\" in \"haylen.json\" must be a list of module names.");
    EXPECT_EQ(refusal(R"({"autoloads": ["state.player", ""]})"), "The \"lua.autoloads\" list in \"haylen.json\" has an empty module name.");
    EXPECT_EQ(refusal(R"({"reload": "always"})"), "The \"lua.reload\" value \"always\" in \"haylen.json\" is unknown. It is \"module\" or \"restart\".");
    EXPECT_EQ(refusal(R"({"executionBudget": 0.05})"), "The \"lua.executionBudget\" value in \"haylen.json\" must be a number of seconds from 0.1 to 600.");
    EXPECT_EQ(refusal(R"({"executionBudget": "5"})"), "The \"lua.executionBudget\" value in \"haylen.json\" must be a number of seconds from 0.1 to 600.");
    EXPECT_EQ(refusal(R"({"memoryBudget": 8192})"), "The \"lua.memoryBudget\" value in \"haylen.json\" must be a number of megabytes from 16 to 4096.");
    EXPECT_EQ(refusal(R"({"hashSeed": 4294967296})"), "The \"lua.hashSeed\" value in \"haylen.json\" must be a whole number from 0 to 4294967295.");
    EXPECT_EQ(refusal(R"({"hashSeed": -1})"), "The \"lua.hashSeed\" value in \"haylen.json\" must be a whole number from 0 to 4294967295.");
    EXPECT_EQ(refusal(R"({"hashSeed": 1.5})"), "The \"lua.hashSeed\" value in \"haylen.json\" must be a whole number from 0 to 4294967295.");
    EXPECT_EQ(refusal("[]"), "Expected the \"lua\" section of \"haylen.json\" to be a JSON object.");
}

// A Lua app reads its section before the engine starts, so a wrong value fails the app with its reason, and scripts read the section with every default filled in.
TEST_F(ConfigTest, TheApplicationValidatesTheSectionAndScriptsReadIt) {
    haylen::core::AppConfig wrong = haylen::core::AppConfig::fromJson(haylen::core::Json::parse(R"({"lua": {"reload": "always"}})"), kSections);
    Application application;
    EXPECT_THROW(application.configure(wrong), std::invalid_argument);

    test::LuaFixture fixture({{"haylen.json", R"({"name": "Lua Config", "identifier": "com.haylen.app.tests", "lua": {"memoryBudget": 256}})"}, {"source/main.lua", ""}});
    EXPECT_EQ(fixture.lua("local lua = require('haylen').config.lua return lua.memoryBudget .. ' ' .. lua.reload .. ' ' .. #lua.autoloads"), "256.0 module 0");
}

// The seed of the hashes of strings sets the order that `pairs` visits string keys in, which is the same on every platform, and another seed visits them in another order.
TEST_F(ConfigTest, TheSeedOfTheHashesOfStringsSetsTheOrderOfPairs) {
    EXPECT_EQ(visitStringKeys("1234"), "wood food stone iron water gold");
    EXPECT_EQ(visitStringKeys("7"), "food water stone iron wood gold");
}

} // namespace haylen::lua
