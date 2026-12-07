#pragma once

#include "haylen/core/PluginsProvider.hpp"

namespace haylen::core {

class PluginScope;

// The provider of `haylen.core.Plugins` for one scope, which describes its plugins in the order they start.
class PluginsService final : public PluginsProvider {
  public:
    void setScope(const PluginScope* value) noexcept {
        scope = value;
    }

    [[nodiscard]] std::uint32_t getCount() noexcept override;
    [[nodiscard]] PluginsClient::Info describe(std::uint32_t index) override;

  private:
    const PluginScope* scope = nullptr;
};

} // namespace haylen::core
