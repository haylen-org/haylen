#pragma once

#include <string_view>

#include "core/PluginEntries.hpp"
#include "haylen/3d/gltf/Extensions3DProvider.hpp"
#include "haylen/3d/gltf/GltfExtensions3D.hpp"

namespace haylen::core {
class LifetimesService;
}

namespace haylen::gltf {

// The provider of `haylen.gltf.Extensions3D`, which adds the extensions of plugins of any language to those of the glTF plugin.
class ExtensionsService3D final : public Extensions3DProvider {
  public:
    explicit ExtensionsService3D(GltfExtensions3D& value) noexcept : extensions(value) {}

    // Takes the owners of the kernel, which turn the owners of the extensions into their lifetimes, once the engine starts the plugin.
    void start(core::LifetimesService& owners) noexcept {
        lifetimes = &owners;
    }

    // Removes the extensions that plugins added once the plugin stops.
    void stop() noexcept;

    [[nodiscard]] HaylenHandle add(std::string_view name, ExtensionReader3DClient reader, HaylenOwner owner) override;
    void remove(HaylenHandle extension) override;

  private:
    GltfExtensions3D& extensions;
    core::LifetimesService* lifetimes = nullptr;
    core::PluginEntries entries;
};

} // namespace haylen::gltf
