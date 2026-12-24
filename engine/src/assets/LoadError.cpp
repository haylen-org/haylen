#include "haylen/assets/LoadError.hpp"

#include "haylen/core/Failure.hpp"

namespace haylen::assets {

LoadError::LoadError(Problem reason, const std::string& message) : std::runtime_error(message), problem(reason) {}

core::Failure LoadError::getFailure() const {
    return {.code = std::string(core::EnumNames<Problem>::name(problem)), .message = what()};
}

} // namespace haylen::assets
