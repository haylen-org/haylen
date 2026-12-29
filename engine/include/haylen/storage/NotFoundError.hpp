#pragma once

#include <stdexcept>
#include <string_view>

#include "haylen/core/Failure.hpp"
#include "haylen/core/FailureSource.hpp"

namespace haylen::storage {

// The failure of a read of a file that the user storage does not hold, so an app that reads a file for the first time tells it from a file that did not read.
class NotFoundError final : public std::runtime_error, public core::FailureSource {
  public:
    static constexpr std::string_view kCode = "notFound";

    explicit NotFoundError(std::string_view path);

    [[nodiscard]] core::Failure getFailure() const override;
};

} // namespace haylen::storage
