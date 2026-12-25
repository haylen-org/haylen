#pragma once

#include <optional>
#include <string_view>

#include "core/ConnectionHandles.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Owners.hpp"
#include "haylen/text/EffectClient.hpp"
#include "haylen/text/EffectsProvider.hpp"

namespace haylen::text {

class RichTextRegistry;

// The provider of `haylen.text.Effects`, which adds the effects of plugins of any language to the registry of rich text.
class EffectsService final : public EffectsProvider {
  public:
    // Takes the owners of the kernel, which turn the owners of the effects into their lifetimes, and the registry that keeps the effects, once the engine starts the plugin.
    void start(const core::Owners& value, RichTextRegistry& effects) noexcept {
        owners = value;
        registry = &effects;
    }

    HaylenHandle add(std::string_view name, EffectClient effect, HaylenOwner owner) override;
    void remove(HaylenHandle effect) override;

  private:
    std::optional<core::Owners> owners;
    RichTextRegistry* registry = nullptr;
    core::ConnectionHandles handles;
};

} // namespace haylen::text
