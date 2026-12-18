#pragma once

#include <filesystem>
#include <memory>
#include <utility>

#include "TestPortAudioOutput.hpp"
#include "TestPortWindowService.hpp"
#include "haylen/port/Services.hpp"

namespace haylen::platform {

// The services of the test port, which answers like a console without plugins: a platform with one screen, a window and an audio output, so the engine answers for every other capability. An app that `haylen_add_app` built for the port keeps its package in the folder "app" next to its executable.
class TestPortServices final : public port::PlatformService {
  public:
    explicit TestPortServices(std::filesystem::path folder) noexcept : executableFolder(std::move(folder)) {}

    [[nodiscard]] static port::Services create(std::filesystem::path executableFolder, std::shared_ptr<TestPortAudioOutput> audio, std::shared_ptr<TestPortWindowService> window);

    void initialize() override;
    void shutdown() noexcept override;
    [[nodiscard]] std::shared_ptr<io::Package> openBundledPackage() override;

  private:
    std::filesystem::path executableFolder;
};

} // namespace haylen::platform
