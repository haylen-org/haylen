#pragma once

#include <memory>
#include <string_view>

#include "haylen/3d/gltf/GltfExtensions3D.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"

namespace haylen::gltf {

class ExtensionsService3D;

// Owns what the engine shares about glTF files: the extensions that the code of the app and its plugins read themselves, which every read of a document through the engine accepts.
class Gltf3DPlugin final : public core::Plugin {
  public:
    static constexpr std::string_view kService = "haylen.gltf.Gltf";

    Gltf3DPlugin();
    ~Gltf3DPlugin() override;

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;

    [[nodiscard]] GltfExtensions3D& getExtensions() noexcept {
        return extensions;
    }

  private:
    GltfExtensions3D extensions;
    std::unique_ptr<ExtensionsService3D> service;
};

} // namespace haylen::gltf
