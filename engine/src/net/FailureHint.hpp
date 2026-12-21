#pragma once

#include <string>
#include <string_view>

namespace haylen::net {

// Ends the failure of a connection with the hint that its options name, such as what the project of the app lacks for network access.
class FailureHint final {
  public:
    FailureHint() = delete;

    // The messages of the transports may end without a period, and the hint follows as a sentence of its own.
    [[nodiscard]] static std::string append(const std::string& message, std::string_view hint);
};

} // namespace haylen::net
