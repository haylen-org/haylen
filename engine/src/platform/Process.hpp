#pragma once

#include <functional>
#include <optional>
#include <string_view>

#include "haylen/port/Services.hpp"

namespace haylen::platform {

// The start of every process that plays apps, which the entry file of each platform folder and every port run first, in one order: the check of the instructions of the processor, the handlers of native crashes and the services of the platform. The platform runtime then prepares what it needs before the plugins of the process, and runs the launch phases at the points of its platform.
class Process final {
  public:
    // Starts the process and installs the services of its platform, which the function creates once the processor passed its check. Returns the sentence that names the instructions that the processor lacks, which the entry shows the person the way its platform shows a failure before any window, and then ends the process with the status 1. Throws `std::invalid_argument` as `port::Player::installServices` describes.
    [[nodiscard]] static std::optional<std::string_view> start(const std::function<port::Services()>& createServices);
};

} // namespace haylen::platform
