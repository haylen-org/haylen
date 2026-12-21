#include "runtime/android/Network.hpp"

#include <utility>

namespace haylen::platform::android {

Network::Network(std::shared_ptr<Jni> value) : jni(std::move(value)) {
    const jclass network = jni->findClass("dev/haylen/HaylenNetwork");
    requirementMethod = jni->findMethod(network, "requirement", "()[B");
    localNetworkAllowedMethod = jni->findMethod(network, "isLocalNetworkAllowed", "()Z");
}

std::string_view Network::getRequirement() noexcept {
    if (!requirement) {
        requirement = jni->callText(requirementMethod).value_or(std::string());
    }

    return *requirement;
}

bool Network::isLocalNetworkAllowed() {
    return jni->callBoolean(localNetworkAllowedMethod).value_or(true);
}

} // namespace haylen::platform::android
