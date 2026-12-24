#include "content/PackSourcesService.hpp"

#include <format>
#include <memory>

#include "content/ContractPackSource.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/content/ContentManager.hpp"
#include "haylen/core/Lifetime.hpp"

namespace haylen::content {

// A source that leaves disconnects from the manager, which lets it go once no delivery holds it.
PackSourcesService::PackSourcesService(ContentManager& manager, core::JobSystem& system, const core::LifetimesService& owners) : content(manager), jobs(system), lifetimes(owners), entries([](const core::Connection& added) { core::Connection(added).disconnect(); }) {}

HaylenHandle PackSourcesService::add(PackSourceClient source, HaylenOwner owner) {
    const core::Lifetime adding = lifetimes.toLifetime(owner);
    const core::Connection added = content.addPackSource(std::make_shared<ContractPackSource>(source, jobs, lifetime.getLifetime()), {});
    return entries.add(added, adding);
}

void PackSourcesService::remove(HaylenHandle source) {
    entries.remove(source, std::format("The source {} of packs", source));
}

} // namespace haylen::content
