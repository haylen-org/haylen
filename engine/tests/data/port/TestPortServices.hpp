#pragma once

#include <filesystem>
#include <memory>

#include "TestPortAudioOutput.hpp"
#include "TestPortWindowService.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/port/Process.hpp"

namespace haylen::platform {

// The services of the test port, which answers like a console without plugins: a platform with one screen, a window and an audio output, so the engine answers for every other capability. The test port follows no theme, battery or languages of a system, so every app hears the defaults of the engine. An app that `haylen_add_app` built for the port keeps its package in the folder "app" next to its executable.
class TestPortServices final {
  public:
    [[nodiscard]] static port::Process::Runtime create(const std::filesystem::path& executableFolder, std::shared_ptr<TestPortAudioOutput> audio, std::shared_ptr<TestPortWindowService> window);

  private:
    [[nodiscard]] static std::shared_ptr<io::Package> openBundledPackage(const std::filesystem::path& executableFolder);
};

} // namespace haylen::platform
