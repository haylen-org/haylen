#include "platform/Services.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>
#include <vector>

#include "haylen/io/Package.hpp"
#include "haylen/platform/SystemClient.hpp"
#include "haylen/platform/SystemDisplaysClient.hpp"
#include "haylen/platform/UserDataClient.hpp"

namespace haylen::platform {

port::Services& Services::installed = *new port::Services();

void Services::install(port::Services value) {
    if (value.platform == nullptr) {
        throw std::invalid_argument("The services of a platform need its platform. Register it in \"port::Services\".");
    }

    if (!provides(value, SystemClient::kName) || !provides(value, UserDataClient::kName) || !provides(value, SystemDisplaysClient::kName)) {
        throw std::invalid_argument("The services of a platform need its system, the folders of its user data and its displays. Provide \"haylen.platform.System\", \"haylen.platform.UserData\" and \"haylen.platform.SystemDisplays\" among the provisions of \"port::Services\".");
    }

    if (installed.platform != nullptr) {
        throw std::invalid_argument("The services of the platform were installed already. Install them once, before the first player of the process.");
    }

    installed = std::move(value);
}

std::vector<port::Provision> Services::takeProvisions() noexcept {
    return std::exchange(installed.provisions, {});
}

bool Services::provides(const port::Services& services, std::string_view service) noexcept {
    return std::ranges::any_of(services.provisions, [service](const port::Provision& provision) { return provision.service == service; });
}

const port::Services& Services::getInstalled() {
    if (installed.platform == nullptr) {
        throw std::logic_error("The runtime of the platform installed no services. Install them before the player starts.");
    }

    return installed;
}

void Services::initialize() {
    getInstalled().platform->initialize();
}

void Services::shutdown() noexcept {
    installed.platform->shutdown();
}

std::shared_ptr<io::Package> Services::openBundledPackage() {
    return getInstalled().platform->openBundledPackage();
}

} // namespace haylen::platform
