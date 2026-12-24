#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace haylen::platform::headless {

// Runs an app package without a window, GPU or audio device through the player on the headless device, as the runtime `haylen.platform.headless` of a process of its own, with the application that `core::Application::create` of the program makes, such as the Lua application of the `haylen-headless` player, at the refreshes of the display of the headless device, 60 a second of real time, whose frames the frame driver of the process starts, so asynchronous work finishes the way it does on a device. The app runs until it quits, until an error stops an app that is not recoverable, or for the number of frames that `--frames` allows. Every other option of its command line is one of `LaunchOptions`, which it reads as every player does, such as `--dev`, `--native` and `--plugins`, and every argument after `--` reaches the app as its launch arguments. The exit status is the status the app quit with, or 1 when an error was reported or the app did not quit in time, which suits automatic runs such as continuous integration.
class Player final {
  public:
    // The command line that the player reads, which starts with the name of the program, without the count of the frames, and the list of the libraries of the plugins that it names, which the process loads before it launches.
    struct Options {
        std::vector<std::string> commandLine;
        std::filesystem::path plugins{};
        std::optional<long long> frames{};
        std::optional<std::filesystem::path> dataDirectory{};
    };

    // Reads a command line that starts with the name of the program, and returns nothing for one without a package, with an argument that no option takes or with a count of frames that is not above 0.
    [[nodiscard]] static std::optional<Options> parse(std::vector<std::string> commandLine);

    // A package that cannot open or an app that cannot start stops the run with its message, while a launched app that cannot start fails the run and starts the app that launched it again.
    static int run(const Options& options);

  private:
    static int play(const Options& options);
};

} // namespace haylen::platform::headless
