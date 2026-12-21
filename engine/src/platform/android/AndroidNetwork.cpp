#include "platform/android/AndroidNetwork.hpp"

#include <utility>

namespace haylen::platform {

AndroidNetwork::AndroidNetwork(std::shared_ptr<AndroidJni> value) : jni(std::move(value)) {
    const jclass network = jni->findClass("dev/haylen/HaylenNetwork");
    requirementMethod = jni->findMethod(network, "requirement", "()[B");
    localNetworkAllowedMethod = jni->findMethod(network, "isLocalNetworkAllowed", "()Z");
}

std::string_view AndroidNetwork::getRequirement() noexcept {
    if (!requirement) {
        requirement = jni->callText(requirementMethod).value_or(std::string());
    }

    return *requirement;
}

bool AndroidNetwork::isLocalNetworkAllowed() {
    return jni->callBoolean(localNetworkAllowedMethod).value_or(true);
}

} // namespace haylen::platform
