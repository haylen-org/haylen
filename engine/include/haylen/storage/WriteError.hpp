#pragma once

#include <array>
#include <cstdint>
#include <stdexcept>
#include <string_view>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/core/FailureSource.hpp"

namespace haylen::storage {

// Why a file of the user storage was not written, which left its previous content: the reason that code acts on, such as a game that asks the player to free some space, and a sentence for the person that names the file and says what to do.
class WriteError final : public std::runtime_error, public core::FailureSource {
  public:
    enum class Reason : std::uint8_t {
        // The device has no room for the file, or the person no more of the share that the system gives them.
        DiskFull,
        // The system keeps the app from writing there, such as in a folder without the right to it or over a file that another program holds open.
        PermissionDenied,
        // The folder of the file is gone, or the path leads through a file.
        FolderNotFound,
        // Every other failure of the system.
        Failed,
    };

    WriteError(Reason cause, std::string_view path);

    [[nodiscard]] Reason getReason() const noexcept {
        return reason;
    }

    // The failure whose code is the name of the reason, such as `diskFull`.
    [[nodiscard]] core::Failure getFailure() const override;

  private:
    [[nodiscard]] static std::string_view explain(Reason cause) noexcept;

    Reason reason;
};

} // namespace haylen::storage

namespace haylen::core {

template <> struct EnumNames<haylen::storage::WriteError::Reason> : EnumTable<haylen::storage::WriteError::Reason> {
    static constexpr std::array<Entry, 4> kNames{{{"diskFull", Value::DiskFull}, {"permissionDenied", Value::PermissionDenied}, {"folderNotFound", Value::FolderNotFound}, {"failed", Value::Failed}}};
};

} // namespace haylen::core
