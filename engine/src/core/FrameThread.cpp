#include "haylen/core/FrameThread.hpp"

#include <format>
#include <stdexcept>

namespace haylen::core {

std::string FrameThread::describeRefusal(std::string_view change) {
    return std::format("{} only on the frame thread, and this call came from another thread. Finish the work of that thread first and make the change once its result is back on the frame thread.", change);
}

void FrameThread::refuse(std::string_view change) {
    throw std::logic_error(describeRefusal(change));
}

} // namespace haylen::core
