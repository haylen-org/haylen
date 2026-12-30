#pragma once

#include <stdexcept>
#include <string_view>

#include "haylen/core/Failure.hpp"
#include "haylen/core/FailureSource.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/storage/SharedContainerClient.hpp"

namespace haylen::storage {

// The failure of an app that opens an app group while its project lacks what the platform asks for it, such as a Mac app that no development team signed. Its code is `unsupported`, and its data lists what is missing under `missing`, each with its `kind`, its `name`, the `file` that adds it and the `snippet` that the file takes.
class SharedStorageError final : public std::runtime_error, public core::FailureSource {
  public:
    static constexpr std::string_view kCode = "unsupported";

    // Takes the answer of `haylen.storage.SharedContainer` for the group.
    explicit SharedStorageError(const platform::Answer& answer);

    [[nodiscard]] core::Failure getFailure() const override;

  private:
    core::Json missing;
};

} // namespace haylen::storage
