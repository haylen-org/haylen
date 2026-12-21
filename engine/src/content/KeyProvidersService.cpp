#include "content/KeyProvidersService.hpp"

#include <format>
#include <utility>

#include "content/ContractKeyProvider.hpp"
#include "content/ProcessKeyProviders.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Lifetime.hpp"

namespace haylen::content {

KeyProvidersService::KeyProvidersService(const core::LifetimesService& owners) : lifetimes(owners), entries([](const std::shared_ptr<const KeyProvider>& provider) { ProcessKeyProviders::getShared()->remove(*provider); }) {}

HaylenHandle KeyProvidersService::add(KeyProviderClient keys, HaylenOwner owner) {
    if (!keys.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A provider of content keys needs the object that gives its keys.");
    }

    const core::Lifetime lifetime = lifetimes.toLifetime(owner);
    auto provider = std::make_shared<const ContractKeyProvider>(keys);
    ProcessKeyProviders::getShared()->add(provider);
    return entries.add(std::move(provider), lifetime);
}

void KeyProvidersService::remove(HaylenHandle provider) {
    entries.remove(provider, std::format("The provider {} of content keys", provider));
}

} // namespace haylen::content
