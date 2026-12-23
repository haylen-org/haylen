#include "platform/LinkRelay.hpp"

#include <utility>

namespace haylen::platform {

void LinkRelay::receive(std::string url) {
    const std::scoped_lock lock(mutex);
    links.push_back(std::move(url));
    arrived = true;
}

bool LinkRelay::hasLinks() {
    const std::scoped_lock lock(mutex);
    return !links.empty();
}

bool LinkRelay::takeArrival() {
    const std::scoped_lock lock(mutex);
    return std::exchange(arrived, false);
}

std::vector<std::string> LinkRelay::take() {
    const std::scoped_lock lock(mutex);
    return std::exchange(links, {});
}

} // namespace haylen::platform
