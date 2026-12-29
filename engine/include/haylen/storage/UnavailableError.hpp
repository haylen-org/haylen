#pragma once

#include <stdexcept>
#include <string_view>

#include "haylen/core/Failure.hpp"
#include "haylen/core/FailureSource.hpp"

namespace haylen::storage {

// The failure of a call that needs the user data while the platform keeps it from the app, such as a write in a web page whose user data another tab of the site holds. Its sentence is the one of the platform, and its code tells an app to go on without saves.
class UnavailableError final : public std::runtime_error, public core::FailureSource {
  public:
    static constexpr std::string_view kCode = "unavailable";

    using std::runtime_error::runtime_error;

    [[nodiscard]] core::Failure getFailure() const override;
};

} // namespace haylen::storage
