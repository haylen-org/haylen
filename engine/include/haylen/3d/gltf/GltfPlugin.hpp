#pragma once

#include <memory>
#include <string_view>

#include "haylen/3d/gltf/Extensions.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"

namespace haylen::gltf {

class ExtensionsService;

// Owns what the engine shares about glTF files: the extensions that the code of the app and its plugins read themselves, which every read of a document through the engine accepts.
class GltfPlugin final : public core::Plugin {
  public:
    static constexpr std::string_view kService = "haylen.gltf.Gltf";

    GltfPlugin();
    ~GltfPlugin() override;

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;

    [[nodiscard]] Extensions& getExtensions() noexcept {
        return extensions;
    }

  private:
    Extensions extensions;
    std::unique_ptr<ExtensionsService> service;
};

} // namespace haylen::gltf
