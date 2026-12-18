#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Plugin.hpp"
#include "haylen/port/Provision.hpp"

namespace haylen::platform {

// The plugin of the process `haylen.platform.<runtime>`, through which the runtime of a platform provides the `haylen.platform` services of the capabilities that it has, such as the reports of native crashes. A capability that the runtime lacks has no provider, so its client answers `unsupported` with the sentence of its description.
class RuntimePlugin final : public core::Plugin {
  public:
    explicit RuntimePlugin(std::string_view runtime);

    void define(core::PluginDefinition& definition) override;

    void provide(port::Provision provision);

    // Provides the service of a provider of the contract that lives as long as the process by itself.
    template <typename T> void provide(T& provider) {
        provide(port::Provision{.service = decltype(provider.getClient())::kName, .object = provider.getObject(), .provider = nullptr});
    }

  private:
    std::string id;
    std::vector<port::Provision> provisions;
};

} // namespace haylen::platform
