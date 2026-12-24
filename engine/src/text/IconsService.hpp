#pragma once

#include <string_view>

#include "core/ConnectionHandles.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/graphics/Texture.hpp"
#include "haylen/text/IconsClient.hpp"
#include "haylen/text/IconsProvider.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::text {

class RichTextRegistry;

// The provider of `haylen.text.Icons`, which adds the icons of plugins of any language, of their textures or of the images that it loads, to the registry of rich text.
class IconsService final : public IconsProvider {
  public:
    // Takes the engine, whose kernel turns the owners of the icons into their lifetimes and whose assets and textures give their pictures, and the registry that keeps the icons, once the engine starts the plugin.
    void start(core::Engine& owner, RichTextRegistry& icons) noexcept {
        engine = &owner;
        registry = &icons;
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, const IconsClient::Icon& icon, HaylenOwner owner) override;
    void remove(HaylenHandle icon) override;

  private:
    // The picture of an icon, from its handle or from the file of its path.
    [[nodiscard]] graphics::Texture getPicture(std::string_view name, const IconsClient::Icon& icon) const;

    core::Engine* engine = nullptr;
    RichTextRegistry* registry = nullptr;
    core::ConnectionHandles handles;
};

} // namespace haylen::text
