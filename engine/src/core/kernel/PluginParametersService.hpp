#pragma once

#include <map>
#include <mutex>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/core/Kernel.hpp"
#include "haylen/core/PluginParametersProvider.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::core {

// The provider of `haylen.core.PluginParameters`, which reads the values of the parameters of each plugin from its entry in the program of the process the first time a plugin asks, from any thread, and keeps them while the process runs. A plugin that takes other values for a later app, as a project of a web editor gives it, reads them from its new entry, while the map that it received before stays.
class PluginParametersService final : public PluginParametersProvider {
  public:
    explicit PluginParametersService(const Kernel::Program& source) noexcept : program(source) {}

    [[nodiscard]] const Variant& get(std::string_view plugin) override;

  private:
    [[nodiscard]] const AppPlugins::Entry* find(std::string_view plugin) const noexcept;

    const Kernel::Program& program;
    std::mutex mutex;

    // The values by the id of the plugin and the text that they parse from.
    std::map<std::pair<std::string, std::string>, Variant> values;
};

} // namespace haylen::core
