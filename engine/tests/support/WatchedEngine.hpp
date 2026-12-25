#pragma once

#include <chrono>
#include <filesystem>
#include <functional>
#include <memory>
#include <thread>
#include <utility>

#include "haylen/core/Application.hpp"
#include "haylen/core/Engine.hpp"
#include "support/EngineFixture.hpp"
#include "support/TestApplication.hpp"

namespace haylen::test {

// Scans run on the I/O pool, so a watched engine runs frames until what a scan found reached it. The player plays the folder in development, as it does with `--dev`, and the frames run on the engine itself, so a test reads a restart that a change asks for before the player acts on it.
class WatchedEngine final {
  public:
    explicit WatchedEngine(const std::filesystem::path& folder, std::unique_ptr<core::Application> application = std::make_unique<TestApplication>(nullptr)) : fixture({}, std::move(application), {.development = true, .folder = folder}) {}

    [[nodiscard]] core::Engine& get() {
        return fixture.engine();
    }

    bool runUntil(const std::function<bool()>& condition) {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
        while (!condition() && std::chrono::steady_clock::now() < deadline) {
            fixture.engine().frame(0.1);
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }

        return condition();
    }

  private:
    EngineFixture fixture;
};

} // namespace haylen::test
