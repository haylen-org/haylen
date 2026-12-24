#pragma once

#include <string_view>
#include <unordered_map>

#include "haylen/3d/gltf/Extensions.hpp"
#include "haylen/3d/gltf/ExtensionsProvider.hpp"
#include "haylen/core/Connection.hpp"

namespace haylen::core {
class LifetimesService;
}

namespace haylen::gltf {

// The provider of `haylen.gltf.Extensions`, which adds the extensions of plugins of any language to those of the glTF plugin.
class ExtensionsService final : public ExtensionsProvider {
  public:
    explicit ExtensionsService(Extensions& value) noexcept : extensions(value) {}

    // Takes the owners of the kernel, which turn the owners of the extensions into their lifetimes, once the engine starts the plugin.
    void start(core::LifetimesService& owners) noexcept {
        lifetimes = &owners;
    }

    // Removes the extensions that plugins added once the plugin stops.
    void stop() noexcept;

    [[nodiscard]] HaylenHandle add(std::string_view name, ExtensionReaderClient reader, HaylenOwner owner) override;
    void remove(HaylenHandle extension) override;

  private:
    Extensions& extensions;
    core::LifetimesService* lifetimes = nullptr;
    std::unordered_map<HaylenHandle, core::Connection> added;
    HaylenHandle next = 1;
};

} // namespace haylen::gltf
