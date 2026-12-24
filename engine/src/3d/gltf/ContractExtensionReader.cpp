#include "3d/gltf/ContractExtensionReader.hpp"

#include <utility>

#include "3d/gltf/ContractExtensionDocument.hpp"
#include "core/VariantJson.hpp"

namespace haylen::gltf {

std::optional<core::Json> ContractExtensionReader::read(const Use& use, ExtensionDocument& document) const {
    ContractExtensionDocument lent(document);
    client.read({.extension = use.extension, .pointer = use.pointer, .data = core::VariantJson::fromJson(use.data)}, lent.getClient());
    return std::move(lent.getData());
}

} // namespace haylen::gltf
