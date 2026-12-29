#include "platform/ContractDisplays.hpp"

#include <string>
#include <utility>

namespace haylen::platform {

std::vector<Display> ContractDisplays::read(const SystemDisplaysClient& client) {
    const SystemDisplaysClient::List list = client.getDisplays();
    std::vector<Display> displays;
    displays.reserve(list.displays.size());
    for (const HaylenPlatformSystemDisplaysDisplay& entry : list.displays) {
        const SystemDisplaysClient::Display described = SystemDisplaysClient::Display::fromC(entry);
        Display display{.id = std::string(described.id), .name = std::string(described.name), .bounds = described.bounds, .workArea = described.workArea, .pixelDensity = described.pixelDensity, .refreshRate = described.refreshRate, .headroom = described.headroom, .primary = described.primary};
        display.modes.reserve(described.modes.size());
        for (const HaylenPlatformSystemDisplaysMode& mode : described.modes) {
            const SystemDisplaysClient::Mode converted = SystemDisplaysClient::Mode::fromC(mode);
            display.modes.push_back({.width = static_cast<int>(converted.width), .height = static_cast<int>(converted.height), .refreshRate = converted.refreshRate, .pixelDensity = converted.pixelDensity});
        }

        displays.push_back(std::move(display));
    }

    return displays;
}

} // namespace haylen::platform
