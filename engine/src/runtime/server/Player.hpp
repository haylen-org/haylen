#pragma once

#include <chrono>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "runtime/server/Options.hpp"

namespace haylen::io {
class Package;
}

namespace haylen::platform::server {

// Runs an app as a dedicated server: without a window that a person sees, a GPU or an audio device, through the player on the headless device, as the runtime `haylen.platform.server` of a process of its own, at a fixed tick rate. Every tick hands the app the same time step, a tick that ends late lets the next ones run back to back until the server catches up, and a server that falls more than `kMaxBehind` behind drops the backlog and counts it. The app starts with the launch reason `server`. The first stop signal posts a quit request, which the app hears as `appQuitRequested` to end its matches before it quits, the server stops once the app quit or the stop time passed, and a second signal stops it at once. The health checks and the metrics answer on the port that the options name. The exit status is the status the app quit with, or 1 when an error stopped the app or the server stopped it.
class Player final {
  public:
    static constexpr std::string_view kLaunchReason = "server";
    static constexpr int kDefaultTickRate = 30;

    // The time that a server catches up at most, which covers the pauses that a busy machine or the timers of its system give a process now and then, since the players of a match go on by the real time and every dropped tick leaves them ahead of the server.
    static constexpr std::chrono::milliseconds kMaxBehind{250};

    // The entry of the program, which checks the processor, reads the options from the command line and the environment and plays the app.
    static int main(int argc, char** argv);

    // A package that cannot open, an app that cannot start and options that the server cannot take stop the run with their message.
    static int run(const Options& options);

  private:
    static constexpr std::string_view kUsage = "Usage: \"haylen-server [<app folder or zip>] [--tick-rate <ticks>] [--health-port <port>] [--health-host <address>] [--stop-seconds <seconds>] [--data <folder>] [--log-format text|jsonLines] [--dev] [--dev-server <address>] [--plugins <list>] [-- <arguments of the app>]\".\n";

    static int play(const Options& options);
    [[nodiscard]] static std::shared_ptr<io::Package> openBundledPackage(const std::filesystem::path& dataDirectory);
    [[nodiscard]] static std::vector<std::string> getCommandLine(const Options& options);
    [[nodiscard]] static int getTickRate(const Options& options, int appFrameRate) noexcept;
};

} // namespace haylen::platform::server
