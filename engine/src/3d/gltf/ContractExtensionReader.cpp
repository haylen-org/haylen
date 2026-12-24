#include "3d/gltf/ContractExtensionReader.hpp"

#include <utility>

#include "3d/gltf/ContractExtensionDocument.hpp"
#include "core/VariantJson.hpp"

namespace haylen::gltf {

std::optional<core::Json> ContractExtensionReader::read(const Use& use, ExtensionDocument& document) const {
    ContractExtensionDocument lent(document);
    const ExtensionReaderClient::Use asked{.extension = use.extension, .pointer = use.pointer, .data = core::VariantJson::fromJson(use.data)};
    calls->run([&] { client.read(asked, lent.getClient()); });
    return std::move(lent.getData());
}

} // namespace haylen::gltf
