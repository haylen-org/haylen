#pragma once

#include <optional>

#include "haylen/3d/gltf/ExtensionReader.hpp"
#include "haylen/3d/gltf/ExtensionReaderClient.hpp"

namespace haylen::gltf {

// The reader of an extension that a plugin adds through `haylen.gltf.Extensions`, which the reads of files call like any other.
class ContractExtensionReader final : public ExtensionReader {
  public:
    explicit ContractExtensionReader(ExtensionReaderClient reader) noexcept : client(reader) {}

    [[nodiscard]] std::optional<core::Json> read(const Use& use, ExtensionDocument& document) const override;

  private:
    ExtensionReaderClient client;
};

} // namespace haylen::gltf
