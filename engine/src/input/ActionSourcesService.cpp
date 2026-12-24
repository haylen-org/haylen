#include "input/ActionSourcesService.hpp"

#include <format>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/input/ActionSources.hpp"

namespace haylen::input {

HaylenHandle ActionSourcesService::add(const input::ActionSourcesClient::Description& description, input::ActionSourceClient source, HaylenOwner owner) {
    std::vector<std::string> layouts;
    layouts.reserve(description.layouts.size());
    for (const HaylenString layout : description.layouts) {
        layouts.emplace_back(core::ContractValues::fromC(layout));
    }

    std::uint64_t id = 0;
    try {
        id = sources.add(std::string(description.action), std::move(layouts), engine->getKernel().getLifetimes().toLifetime(owner));
    } catch (const std::invalid_argument& exception) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, exception.what());
    }

    std::erase_if(added, [this](const auto& entry) { return !sources.contains(entry.second.id); });
    const HaylenHandle handle = next++;
    added.emplace(handle, Added{.id = id, .source = source});
    return handle;
}

void ActionSourcesService::remove(HaylenHandle source) {
    const auto found = added.find(source);
    if (found == added.end() || !sources.contains(found->second.id)) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The source of an action {} was removed or its owner ended.", source));
    }

    sources.remove(found->second.id);
    added.erase(found);
}

// A source that was removed or whose owner ended is never read, also when another source of the same read removed it, so no call reaches the object of a plugin that is gone.
void ActionSourcesService::read() {
    std::erase_if(added, [this](const auto& entry) { return !sources.contains(entry.second.id); });
    reading.clear();
    for (const auto& [handle, entry] : added) {
        reading.push_back(entry);
    }

    for (const Added& entry : reading) {
        if (sources.contains(entry.id)) {
            const input::ActionSourceClient::Reading read = entry.source.read();
            sources.update(entry.id, read.value, read.vector);
        }
    }
}

} // namespace haylen::input
