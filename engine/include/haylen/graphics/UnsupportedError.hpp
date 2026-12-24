#pragma once

#include <stdexcept>

#include "haylen/core/Failure.hpp"
#include "haylen/core/FailureSource.hpp"

namespace haylen::graphics {

// A texture, a render target, a buffer or a frame that the graphics API or the GPU of this device cannot make, such as a format that it does not sample or a size beyond its limit, while any other `std::invalid_argument` refuses arguments that no device takes. Its message says what the device lacks, so an app falls back to something else.
class UnsupportedError final : public std::invalid_argument, public core::FailureSource {
  public:
    using std::invalid_argument::invalid_argument;

    [[nodiscard]] core::Failure getFailure() const override {
        return {.code = "unsupported", .message = what()};
    }
};

} // namespace haylen::graphics
