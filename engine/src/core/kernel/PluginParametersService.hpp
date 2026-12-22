#pragma once

#include <functional>
#include <map>
#include <mutex>
#include <string>
#include <string_view>

#include "haylen/core/Kernel.hpp"
#include "haylen/core/PluginParametersProvider.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::core {

// The provider of `haylen.core.PluginParameters`, which reads the values of the parameters of each plugin from its entry in the program of the process the first time a plugin asks, from any thread, and keeps them while the process runs.
class PluginParametersService final : public PluginParametersProvider {
  public:
    explicit PluginParametersService(const Kernel::Program& source) noexcept : program(source) {}

    [[nodiscard]] const Variant& get(std::string_view plugin) override;

  private:
    [[nodiscard]] const AppPlugins::Entry* find(std::string_view plugin) const noexcept;

    const Kernel::Program& program;
    std::mutex mutex;
    std::map<std::string, Variant, std::less<>> values;
};

} // namespace haylen::core
