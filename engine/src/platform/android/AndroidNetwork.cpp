#include "platform/android/AndroidNetwork.hpp"

#include <android/multinetwork.h>
#include <dlfcn.h>

#include "platform/android/JavaBridge.hpp"

namespace haylen::platform {

// Android 17 records why it dropped the packets of a socket, which Local Network Protection does for an app that may not reach the local network. Older systems lack the function, which the library of the app looks up while it runs, since it starts on Android 8.1.
std::string_view AndroidNetwork::explainBlockedSocket(std::int64_t socket) noexcept {
    using ReadBlockedReason = std::int32_t (*)(int socket);
    static const auto readBlockedReason = reinterpret_cast<ReadBlockedReason>(dlsym(RTLD_DEFAULT, "android_getnetworkblockedreason"));
    if (readBlockedReason == nullptr || readBlockedReason(static_cast<int>(socket)) != ANDROID_NETWORK_BLOCKED_REASON_LNP) {
        return {};
    }

    return kLocalNetworkBlocked;
}

std::string_view AndroidNetwork::getRequirement() noexcept {
    if (!requirement) {
        requirement = JavaBridge::getNetworkRequirement();
    }

    return *requirement;
}

} // namespace haylen::platform
