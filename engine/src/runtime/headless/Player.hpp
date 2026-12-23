#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace haylen::platform::headless {

// Runs an app package without a window, GPU or audio device through the player on the headless device, as the runtime `haylen.platform.headless` of a process of its own, with the application that `core::Application::create` of the program makes, such as the Lua application of the `haylen-headless` player, at the refreshes of the display of the headless device, 60 a second of real time, whose frames the frame driver of the process starts, so asynchronous work finishes the way it does on a device. The app runs until it quits, until an error stops an app that is not recoverable, or for the number of frames that `--frames` allows, `--dev` runs it in development with hot reload of its folder, like the player, `--plugins` names the list of the libraries of the plugins of the app, as for the player, and every argument after `--` reaches the app as its launch arguments. The exit status is the status the app quit with, or 1 when an error was reported or the app did not quit in time, which suits automatic runs such as continuous integration.
class Player final {
  public:
    struct Options {
        std::filesystem::path package;
        std::optional<long long> frames;
        bool development = false;
        std::optional<std::filesystem::path> plugins{};
        std::optional<std::filesystem::path> dataDirectory;
        std::vector<std::string> arguments{};
    };

    [[nodiscard]] static std::optional<Options> parse(int argc, char** argv);

    // A package that cannot open or an app that cannot start stops the run with its message, while a launched app that cannot start fails the run and starts the app that launched it again.
    static int run(const Options& options);

  private:
    static int play(const Options& options);
    [[nodiscard]] static std::vector<std::string> getCommandLine(const Options& options);
};

} // namespace haylen::platform::headless
