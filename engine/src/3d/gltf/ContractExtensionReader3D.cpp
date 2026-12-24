#include "3d/gltf/ContractExtensionReader3D.hpp"

#include <exception>
#include <utility>

#include "3d/gltf/ContractExtensionDocument3D.hpp"
#include "core/VariantJson.hpp"

namespace haylen::gltf {

std::optional<core::Json> ContractExtensionReader3D::read(const Use& use, ExtensionDocument3D& document) const {
    ContractExtensionDocument3D lent(document);
    const ExtensionReader3DClient::Use asked{.extension = use.extension, .pointer = use.pointer, .data = core::VariantJson::fromJson(use.data)};
    try {
        calls->run([&] { client.read(asked, lent.getClient()); });
    } catch (const std::exception&) {
        lent.raiseRefusal();
        throw;
    }

    return std::move(lent.getData());
}

} // namespace haylen::gltf
