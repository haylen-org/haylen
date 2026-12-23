#include <gtest/gtest.h>

#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "runtime/server/Options.hpp"

namespace haylen::platform::server {

class OptionsTest : public ::testing::Test {
  protected:
    // Reads the options of the command line with the variables of the map as the environment.
    [[nodiscard]] Options parse(const std::vector<std::string_view>& commandLine) const {
        // clang-format off
        return Options::parse(commandLine, [this](std::string_view name) -> std::optional<std::string> {
            const auto found = environment.find(std::string(name));
            if (found == environment.end()) {
                return std::nullopt;
            }

            return found->second;
        });
        // clang-format on
    }

    // The sentence of the error that the command line raises, or an empty text when it raises none.
    [[nodiscard]] std::string failure(const std::vector<std::string_view>& commandLine) const {
        try {
            static_cast<void>(parse(commandLine));
        } catch (const std::invalid_argument& error) {
            return error.what();
        }

        return {};
    }

    std::map<std::string, std::string> environment;
};

TEST_F(OptionsTest, RunsTheShippedAppWithTheDefaultsOfEveryOption) {
    const Options options = parse({});
    EXPECT_FALSE(options.package.has_value());
    EXPECT_FALSE(options.tickRate.has_value());
    EXPECT_FALSE(options.healthPort.has_value());
    EXPECT_EQ(options.healthHost, "0.0.0.0");
    EXPECT_EQ(options.stopSeconds, Options::kDefaultStopSeconds);
    EXPECT_EQ(options.dataDirectory, std::filesystem::path("data"));
    EXPECT_EQ(options.logFormat, core::Log::Format::Text);
    EXPECT_FALSE(options.development);
}

TEST_F(OptionsTest, ReadsEveryOptionFromTheCommandLine) {
    const Options options = parse({"game", "--tick-rate", "60", "--health-port", "8081", "--health-host", "127.0.0.1", "--stop-seconds", "20", "--data", "/data", "--log-format", "jsonLines", "--dev", "--dev-server", "ws://127.0.0.1:7000", "--", "--port", "7777"});
    ASSERT_TRUE(options.package.has_value());
    EXPECT_EQ(*options.package, std::filesystem::path("game"));
    EXPECT_EQ(options.tickRate, 60);
    EXPECT_EQ(options.healthPort, 8081);
    EXPECT_EQ(options.healthHost, "127.0.0.1");
    EXPECT_EQ(options.stopSeconds, 20);
    EXPECT_EQ(options.dataDirectory, std::filesystem::path("/data"));
    EXPECT_EQ(options.logFormat, core::Log::Format::JsonLines);
    EXPECT_TRUE(options.development);
    EXPECT_EQ(options.developmentServer, "ws://127.0.0.1:7000");
    EXPECT_EQ(options.arguments, (std::vector<std::string>{"--port", "7777"}));
}

TEST_F(OptionsTest, ReadsTheEnvironmentAndLetsTheCommandLineWin) {
    environment = {{"HAYLEN_SERVER_TICK_RATE", "20"}, {"HAYLEN_SERVER_HEALTH_PORT", "9000"}, {"HAYLEN_SERVER_LOG_FORMAT", "jsonLines"}, {"HAYLEN_SERVER_DATA", "/srv/data"}, {"HAYLEN_SERVER_STOP_SECONDS", "25"}};
    const Options options = parse({"--tick-rate", "64"});
    EXPECT_EQ(options.tickRate, 64);
    EXPECT_EQ(options.healthPort, 9000);
    EXPECT_EQ(options.logFormat, core::Log::Format::JsonLines);
    EXPECT_EQ(options.dataDirectory, std::filesystem::path("/srv/data"));
    EXPECT_EQ(options.stopSeconds, 25);
}

TEST_F(OptionsTest, RefusesValuesItCannotTakeWithASentenceThatNamesThem) {
    EXPECT_EQ(failure({"--tick-rate", "0"}), "The value of \"--tick-rate\" is \"0\", and it takes a whole number from 1 to 1000.");
    EXPECT_EQ(failure({"--health-port", "http"}), "The value of \"--health-port\" is \"http\", and it takes a whole number from 1 to 65535.");
    EXPECT_EQ(failure({"--log-format", "xml"}), "The value of \"--log-format\" is \"xml\", and it takes \"text\" or \"jsonLines\".");
    EXPECT_EQ(failure({"--stop-seconds"}), "The option \"--stop-seconds\" takes a value. Write it after the option.");
    EXPECT_EQ(failure({"--port", "7777"}), "The server has no option \"--port\". Run \"haylen-server --help\" to list its options.");
    EXPECT_EQ(failure({"one", "two"}), "The server plays one app, so it takes one folder or zip file, and \"two\" is a second one.");

    environment = {{"HAYLEN_SERVER_TICK_RATE", "fast"}};
    EXPECT_EQ(failure({}), "The value of \"HAYLEN_SERVER_TICK_RATE\" is \"fast\", and it takes a whole number from 1 to 1000.");
}

} // namespace haylen::platform::server
