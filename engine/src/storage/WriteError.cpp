#include "haylen/storage/WriteError.hpp"

#include <format>
#include <string>

namespace haylen::storage {

WriteError::WriteError(Reason cause, std::string_view path) : std::runtime_error(std::format("The storage file \"{}\" could not be written{}", path, explain(cause))), reason(cause) {}

std::string_view WriteError::explain(Reason cause) noexcept {
    switch (cause) {
    case Reason::DiskFull:
        return ", because the device is full. Free some space on it and write the file again.";
    case Reason::PermissionDenied:
        return ", because the system does not let the app write there. Check the rights of its folder and that no other program holds the file open.";
    case Reason::FolderNotFound:
        return ", because its folder is gone or its path leads through a file. Check the path and that the drive of the folder is still there.";
    case Reason::Failed:
        break;
    }

    return ".";
}

core::Failure WriteError::getFailure() const {
    return {.code = std::string(core::EnumNames<Reason>::name(reason)), .message = what()};
}

} // namespace haylen::storage
