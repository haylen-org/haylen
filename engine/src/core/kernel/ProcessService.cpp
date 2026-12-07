#include "core/kernel/ProcessService.hpp"

#include "haylen/core/Kernel.hpp"

namespace haylen::core {

void ProcessService::exit(std::int32_t status, std::string_view reason) {
    kernel.exit(status, reason);
}

} // namespace haylen::core
