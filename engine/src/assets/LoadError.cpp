#include "haylen/assets/LoadError.hpp"

namespace haylen::assets {

LoadError::LoadError(Problem reason, const std::string& message) : std::runtime_error(message), problem(reason) {}

} // namespace haylen::assets
