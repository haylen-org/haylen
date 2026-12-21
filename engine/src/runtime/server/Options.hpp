#pragma once

#include <filesystem>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Log.hpp"

namespace haylen::platform::server {

// What the dedicated server runs with, from its command line and its environment, where an option of the command line wins over its variable. Every option has a default, so a server runs with none.
class Options final {
  public:
    // Reads a variable of the environment, or nothing where it is not set.
    using Environment = std::function<std::optional<std::string>(std::string_view name)>;

    static constexpr int kMaxTickRate = 1000;
    static constexpr int kDefaultStopSeconds = 8;
    static constexpr int kMaxStopSeconds = 3600;
    static constexpr std::string_view kDefaultHealthHost = "0.0.0.0";

    // The app package to play, or the package that ships with the server when the command line names none.
    std::optional<std::filesystem::path> package;
    bool help = false;
    bool development = false;
    std::optional<std::string> developmentServer;
    std::optional<std::filesystem::path> plugins;

    // The folder of the user data of the app and of the content store of its release, `--data` or `HAYLEN_SERVER_DATA`.
    std::filesystem::path dataDirectory = "data";

    // The ticks in each second, `--tick-rate` or `HAYLEN_SERVER_TICK_RATE`, or the `window.frameRate` of the app when neither names one.
    std::optional<int> tickRate;

    // Where the health checks and the metrics answer, `--health-host` and `--health-port` or `HAYLEN_SERVER_HEALTH_HOST` and `HAYLEN_SERVER_HEALTH_PORT`, which answer nothing without a port.
    std::string healthHost = std::string(kDefaultHealthHost);
    std::optional<int> healthPort;

    // How long the app may take to quit after the first stop signal, `--stop-seconds` or `HAYLEN_SERVER_STOP_SECONDS`.
    int stopSeconds = kDefaultStopSeconds;

    // The format of the lines of the log, `--log-format` or `HAYLEN_SERVER_LOG_FORMAT`.
    core::Log::Format logFormat = core::Log::Format::Text;

    // Every argument after `--`, which the app reads as its launch arguments.
    std::vector<std::string> arguments{};

    // Reads the options from the arguments after the name of the program and from the environment. Throws `std::invalid_argument` with a sentence that names the option or the variable and what it takes.
    [[nodiscard]] static Options parse(std::span<const std::string_view> commandLine, const Environment& environment);

  private:
    [[nodiscard]] static int readNumber(std::string_view text, std::string_view name, int lowest, int highest);
    [[nodiscard]] static core::Log::Format readFormat(std::string_view text, std::string_view name);
    static void readEnvironment(Options& options, const Environment& environment);
};

} // namespace haylen::platform::server
