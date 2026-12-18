#pragma once

#include <filesystem>
#include <memory>
#include <utility>

#include "TestPortAudioOutput.hpp"
#include "TestPortWindow.hpp"
#include "haylen/core/EmbeddingClient.hpp"

namespace haylen::platform {

// The runtime of the test port, which holds the entry point, starts the process with the services of the port and its audio output, drives the player through `haylen.core.Embedding` alone, plays the app that the command line names, or the one that `haylen_add_app` built for the port, on the device of the first graphics API that starts, reads a period of its sound after each frame, and ends with the status the app quit with, or fails when the app played no sound through the output of the port.
class TestPortRuntime final {
  public:
    // The frames an app has to quit within, after which the run fails.
    static constexpr int kMaxFrames = 600;
    static constexpr double kFrameSeconds = 1.0 / 60.0;

    [[nodiscard]] static int run(int argc, char* argv[]);

    // Asks the app to quit as a request of the platform does, which closes the window once the app heard it.
    void requestClose() noexcept {
        closeRequested = true;
    }

    void close() noexcept {
        closing = true;
    }

    [[nodiscard]] TestPortWindow& getWindow() noexcept {
        return window;
    }

  private:
    explicit TestPortRuntime(std::shared_ptr<TestPortAudioOutput> output) noexcept : audio(std::move(output)) {}

    [[nodiscard]] int play(const core::EmbeddingClient& embedding);

    std::shared_ptr<TestPortAudioOutput> audio;
    TestPortWindow window;
    bool closeRequested = false;
    bool closing = false;
};

} // namespace haylen::platform
