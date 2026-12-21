#include "platform/CoversService.hpp"

#include <algorithm>
#include <utility>

namespace haylen::platform {

CoverClient CoversService::cover() noexcept {
    auto made = std::make_unique<Cover>(*this);
    const CoverClient client = made->getClient();
    {
        const std::scoped_lock lock(mutex);
        covers.push_back(std::move(made));
    }

    nativeOverlays.coverApp();
    return client;
}

void CoversService::Cover::release() noexcept {
    service.end(*this);
}

void CoversService::end(const Cover& cover) noexcept {
    nativeOverlays.uncoverApp();
    std::unique_ptr<Cover> ended;
    const std::scoped_lock lock(mutex);
    const auto found = std::ranges::find(covers, &cover, &std::unique_ptr<Cover>::get);
    ended = std::move(*found);
    covers.erase(found);
}

} // namespace haylen::platform
