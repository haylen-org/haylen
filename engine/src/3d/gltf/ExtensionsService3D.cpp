#include "3d/gltf/ExtensionsService3D.hpp"

#include <format>
#include <memory>
#include <stdexcept>
#include <string>

#include "3d/gltf/ContractExtensionReader3D.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"

namespace haylen::gltf {

void ExtensionsService3D::stop() noexcept {
    entries.clear();
    lifetimes = nullptr;
}

HaylenHandle ExtensionsService3D::add(std::string_view name, ExtensionReader3DClient reader, HaylenOwner owner) {
    const core::Lifetime lifetime = lifetimes->toLifetime(owner);
    const auto contracted = reader.isPresent() ? std::make_shared<const ContractExtensionReader3D>(reader) : nullptr;
    try {
        return entries.add(extensions.add(std::string(name), lifetime, contracted), contracted ? contracted->getCalls() : nullptr, lifetime);
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }
}

void ExtensionsService3D::remove(HaylenHandle extension) {
    entries.remove(extension, std::format("The glTF extension {}", extension));
}

} // namespace haylen::gltf
