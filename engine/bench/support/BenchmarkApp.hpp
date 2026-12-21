#pragma once

#include <filesystem>
#include <functional>
#include <memory>
#include <span>

#include "haylen/core/AppPlugins.hpp"
#include "haylen/core/Application.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/platform/native/NativeLibraries.hpp"
#include "platform/Process.hpp"
#include "platform/headless/HeadlessDevice.hpp"

namespace haylen::bench {

// An app that a benchmark plays on the headless device through the player of a process of its own, the way the headless player plays an app, so the benchmark times the engine that every platform runs. The benchmark drives the frames of the engine itself, so it times only what it measures.
class BenchmarkApp final {
  public:
    using ApplicationMaker = std::function<std::unique_ptr<core::Application>()>;

    // A device whose apps keep their user data in the folder.
    explicit BenchmarkApp(std::filesystem::path dataDirectory);

    // The device, which takes its GPU device maker before the app plays.
    [[nodiscard]] platform::HeadlessDevice& getDevice() noexcept {
        return device;
    }

    // Plays the package with the application that the maker makes and returns its engine once it started. Throws `std::runtime_error` when the process or the app could not start, and `std::logic_error` for a second app.
    core::Engine& play(std::shared_ptr<io::Package> package, ApplicationMaker maker);

  private:
    static void configureProcess(core::PluginSet& set);
    [[nodiscard]] static std::span<const core::AppPlugins::Entry> getAppPlugins();
    static void addNativeLibraries(platform::NativeLibraries& libraries);

    platform::HeadlessDevice device;
    std::unique_ptr<platform::Process> process;
};

} // namespace haylen::bench
