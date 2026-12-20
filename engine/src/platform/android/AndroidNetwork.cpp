#include "platform/android/AndroidNetwork.hpp"

#include "platform/android/JavaBridge.hpp"

namespace haylen::platform {

std::string_view AndroidNetwork::getRequirement() noexcept {
    if (!requirement) {
        requirement = JavaBridge::getNetworkRequirement();
    }

    return *requirement;
}

} // namespace haylen::platform
