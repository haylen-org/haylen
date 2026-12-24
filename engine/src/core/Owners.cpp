#include "haylen/core/Owners.hpp"

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/Kernel.hpp"

namespace haylen::core {

Owners::Owners(Kernel& kernel) noexcept : lifetimes(&kernel.getLifetimes()) {}

Lifetime Owners::toLifetime(HaylenOwner owner) const {
    return lifetimes->toLifetime(owner);
}

HaylenOwner Owners::follow(const Lifetime& lifetime) const {
    return lifetimes->follow(lifetime);
}

} // namespace haylen::core
