#include "core/kernel/ServiceRegistry.hpp"

#include <format>

#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Names.hpp"

namespace haylen::core {

ServiceRegistry::ServiceRegistry(const ServiceRegistry* outer) : parent(outer), kernelInterface{.contractVersion = HAYLEN_CONTRACT_VERSION, .self = this, .intern = &ServiceRegistry::internEntry, .findService = &ServiceRegistry::findServiceEntry} {}

void ServiceRegistry::set(std::string_view service, HaylenObject object) {
    services.insert_or_assign(Names::intern(service), object);
}

void ServiceRegistry::withhold(std::string_view service) {
    withheld.insert(Names::intern(service));
}

std::optional<HaylenObject> ServiceRegistry::find(HaylenName service) const noexcept {
    if (const auto found = services.find(service); found != services.end()) {
        return found->second;
    }

    if (parent == nullptr || withheld.contains(service)) {
        return std::nullopt;
    }

    return parent->find(service);
}

std::optional<HaylenObject> ServiceRegistry::find(std::string_view service) const {
    return find(Names::intern(service));
}

// A name that does not fit in memory has no name to answer, so the plugin receives the empty name.
HaylenName ServiceRegistry::internEntry(void*, HaylenString name) noexcept {
    return ContractGuard::call([name]() noexcept { return internName(name); });
}

// A name that cannot be kept for lack of memory is the empty name, which names no service.
HaylenName ServiceRegistry::internName(HaylenString name) noexcept {
    try {
        return Names::intern(ContractValues::fromC(name));
    } catch (...) {
        return 0;
    }
}

HaylenResult ServiceRegistry::findServiceEntry(void* self, HaylenString service, HaylenObject* found, HaylenError* error) noexcept {
    // clang-format off
    return ContractGuard::run(error, [&] {
        const std::string_view name = ContractValues::fromC(service);
        const std::optional<HaylenObject> object = static_cast<const ServiceRegistry*>(self)->find(name);
        if (!object) {
            throw ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("No plugin provides the service \"{}\". Add a plugin that provides it to the app, or require the service as optional and go on without it.", name));
        }

        *found = *object;
    });
    // clang-format on
}

} // namespace haylen::core
