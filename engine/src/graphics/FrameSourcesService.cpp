#include "graphics/FrameSourcesService.hpp"

#include <format>
#include <optional>
#include <stdexcept>
#include <utility>

#include "haylen/core/ContractError.hpp"
#include "haylen/graphics/FrameComposer.hpp"

namespace haylen::graphics {

void FrameSourcesService::start(core::LifetimesClient lifetimes, FrameComposer& frames) {
    registry = std::make_unique<core::ContractRegistry<FrameSourceClient>>(kService, lifetimes);
    registry->setLeaving([this](HaylenHandle source) { leave(source); });
    composer = &frames;
}

void FrameSourcesService::stop() noexcept {
    registry.reset();
    for (const auto& [handle, source] : sources) {
        composer->removeSource(*source);
    }

    sources.clear();
    retired.clear();
    composer = nullptr;
}

void FrameSourcesService::releaseRetired() noexcept {
    retired.clear();
}

HaylenHandle FrameSourcesService::add(FrameSourceClient source, HaylenOwner owner) {
    auto added = std::make_unique<ContractFrameSource>(source);
    ContractFrameSource& joined = *added;
    const HaylenHandle handle = require().add(source, owner);
    sources.emplace(handle, std::move(added));
    composer->addSource(joined);
    return handle;
}

void FrameSourcesService::remove(HaylenHandle source) {
    require().remove(source);
}

// The composer refuses an entry once the frame renders, which a plugin hears as a value that does not fit the call.
std::uint64_t FrameSourcesService::addEntry(HaylenHandle source, std::uint64_t entry, std::int32_t order) {
    ContractFrameSource& found = find(source);
    try {
        return composer->addEntry(found, sizeOf(entry), order);
    } catch (const std::logic_error& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }
}

void FrameSourcesService::addOffscreenEntry(HaylenHandle source, std::uint64_t entry) {
    ContractFrameSource& found = find(source);
    try {
        composer->addEntry(found, sizeOf(entry), std::nullopt);
    } catch (const std::logic_error& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }
}

core::ContractRegistry<FrameSourceClient>& FrameSourcesService::require() const {
    if (!registry) {
        throw std::logic_error("The graphics plugin has not started.");
    }

    return *registry;
}

ContractFrameSource& FrameSourcesService::find(HaylenHandle source) const {
    const auto found = sources.find(source);
    if (found == sources.end()) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The frame source {} left, or the service never added it.", source));
    }

    return *found->second;
}

// The composer counts the entries of a source in the size type of the platform, which has 32 bits on the web.
std::size_t FrameSourcesService::sizeOf(std::uint64_t entry) {
    if (!std::in_range<std::size_t>(entry)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The entry {} of a frame source is larger than this platform counts. Number the entries from 0.", entry));
    }

    return static_cast<std::size_t>(entry);
}

void FrameSourcesService::leave(HaylenHandle source) {
    auto left = sources.extract(source);
    composer->removeSource(*left.mapped());
    retired.push_back(std::move(left.mapped()));
}

} // namespace haylen::graphics
