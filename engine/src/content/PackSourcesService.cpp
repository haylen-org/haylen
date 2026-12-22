#include "content/PackSourcesService.hpp"

#include <format>
#include <memory>

#include "content/ContractPackSource.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/content/ContentManager.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Lifetime.hpp"

namespace haylen::content {

// A source that leaves disconnects from the manager, which lets it go once no delivery holds it.
PackSourcesService::PackSourcesService(ContentManager& manager, const core::LifetimesService& owners) : content(manager), lifetimes(owners), entries([](const core::Connection& added) { core::Connection(added).disconnect(); }) {}

HaylenHandle PackSourcesService::add(PackSourceClient source, HaylenOwner owner) {
    if (!source.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A source of packs needs the object that delivers its packs.");
    }

    const core::Lifetime lifetime = lifetimes.toLifetime(owner);
    const core::Connection added = content.addPackSource(std::make_shared<ContractPackSource>(source), {});
    return entries.add(added, lifetime);
}

void PackSourcesService::remove(HaylenHandle source) {
    entries.remove(source, std::format("The source {} of packs", source));
}

} // namespace haylen::content
