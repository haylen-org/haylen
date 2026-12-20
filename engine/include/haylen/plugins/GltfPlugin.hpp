#pragma once

#include <string_view>

#include "haylen/3d/gltf/Extensions.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"

namespace haylen::plugins {

// Owns what the engine shares about glTF files: the extensions that the code of the app and its plugins read themselves, which every read of a document through the engine accepts.
class GltfPlugin final : public core::Plugin {
  public:
    static constexpr std::string_view kService = "haylen.gltf.Gltf";

    void define(core::PluginDefinition& definition) override;

    [[nodiscard]] gltf::Extensions& getExtensions() noexcept {
        return extensions;
    }

  private:
    gltf::Extensions extensions;
};

} // namespace haylen::plugins
