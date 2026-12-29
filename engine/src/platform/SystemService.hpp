#pragma once

#include <functional>
#include <mutex>
#include <string_view>

#include "haylen/platform/SystemInfo.hpp"
#include "haylen/platform/SystemProvider.hpp"

namespace haylen::platform {

// Provides `haylen.platform.System` for a platform from its name and the functions that read the device, its keyboard and its gestures, such as UIKit on iPhones and the files of `/proc` on Linux. It reads the device once in the process and keeps what it read.
class SystemService final : public SystemProvider {
  public:
    using ReadInfo = std::function<SystemInfo()>;
    using Answer = std::function<bool()>;

    SystemService(std::string_view name, ReadInfo readInfo, Answer pointerDevice, Answer keyRepeats, Answer edgeBack);

    [[nodiscard]] std::string_view getName() noexcept override;
    [[nodiscard]] SystemClient::Info getInfo() override;
    [[nodiscard]] bool hasPointerDevice() noexcept override;
    [[nodiscard]] bool hasKeyRepeats() noexcept override;
    [[nodiscard]] bool hasEdgeBack() noexcept override;

    // The info of the contract for the info of the engine and back, where the engine adds what its build and its graphics device decide.
    [[nodiscard]] static SystemClient::Info toContract(const SystemInfo& value) noexcept;
    [[nodiscard]] static SystemInfo fromContract(const SystemClient::Info& value);

  private:
    std::string_view platformName;
    ReadInfo readDevice;
    Answer answerPointerDevice;
    Answer answerKeyRepeats;
    Answer answerEdgeBack;
    std::once_flag read;
    SystemInfo info;
};

} // namespace haylen::platform
