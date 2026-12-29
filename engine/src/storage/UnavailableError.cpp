#include "haylen/storage/UnavailableError.hpp"

#include <string>

namespace haylen::storage {

core::Failure UnavailableError::getFailure() const {
    return {.code = std::string(kCode), .message = what()};
}

} // namespace haylen::storage
