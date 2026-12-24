#include "haylen/core/FailureList.hpp"

#include <cstddef>

#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Log.hpp"

namespace haylen::core {

void FailureList::raise() {
    if (failures.empty()) {
        return;
    }

    const std::vector<std::exception_ptr> raised = take();
    for (std::size_t index = 1; index < raised.size(); ++index) {
        Log::error("{}", JobSystem::describe(raised[index]));
    }

    std::rethrow_exception(raised.front());
}

} // namespace haylen::core
