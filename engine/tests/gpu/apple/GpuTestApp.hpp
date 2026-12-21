#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace haylen::test {

// Runs the program of the test app of an iOS or tvOS device, the GPU tests or a benchmark, since a device starts no plain executable. The program runs once the scene of the app is active, because Metal takes no work from an app in the background, with the arguments that the app was launched with, and the app quits with its status. An app launched with `--show-results <file>` first, as a UI test runner launches it on a farm of devices whose hosts read no container of an app, keeps running instead and shows the status and the text of that file of its output folder in its window, where the runner reads them through the accessibility tree.
class GpuTestApp final {
  public:
    // The program that the app runs, which takes the arguments of a `main` function and returns the status of the app.
    using Program = int (*)(int argc, char** argv);

    // What the window of an app that shows its results shows once the program returned.
    struct Results {
        int status = 0;
        std::string text;
    };

    static constexpr std::string_view kShowResults = "--show-results";

    GpuTestApp() = delete;

    static int run(int argc, char* argv[], Program start);

    // Runs the program and quits with its status, or returns what the app shows when it was launched with `--show-results`.
    [[nodiscard]] static Results runProgram();

  private:
    static inline std::vector<char*> arguments;
    static inline Program program = nullptr;
    static inline std::optional<std::string> shownFile;
};

} // namespace haylen::test
