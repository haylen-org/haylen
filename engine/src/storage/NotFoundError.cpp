#include "haylen/storage/NotFoundError.hpp"

#include <format>
#include <string>

namespace haylen::storage {

NotFoundError::NotFoundError(std::string_view path) : std::runtime_error(std::format("The storage file \"{}\" was not found.", path)) {}

core::Failure NotFoundError::getFailure() const {
    return {.code = std::string(kCode), .message = what()};
}

} // namespace haylen::storage
