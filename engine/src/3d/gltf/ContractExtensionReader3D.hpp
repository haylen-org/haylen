#pragma once

#include <memory>
#include <optional>

#include "haylen/3d/gltf/ExtensionReader3D.hpp"
#include "haylen/3d/gltf/ExtensionReader3DClient.hpp"
#include "haylen/core/PluginCalls.hpp"

namespace haylen::gltf {

// The reader of an extension that a plugin adds through `haylen.gltf.Extensions3D`, which the reads of files call like any other.
class ContractExtensionReader3D final : public ExtensionReader3D {
  public:
    explicit ContractExtensionReader3D(ExtensionReader3DClient reader) noexcept : client(reader) {}

    [[nodiscard]] std::optional<core::Json> read(const Use& use, ExtensionDocument3D& document) const override;

    // The calls of the workers inside the plugin, which its registry closes as the entry leaves.
    [[nodiscard]] const std::shared_ptr<core::PluginCalls>& getCalls() const noexcept {
        return calls;
    }

  private:
    ExtensionReader3DClient client;
    std::shared_ptr<core::PluginCalls> calls = std::make_shared<core::PluginCalls>("The reader of a glTF extension of a plugin");
};

} // namespace haylen::gltf
