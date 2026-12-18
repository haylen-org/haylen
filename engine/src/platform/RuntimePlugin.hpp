#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Plugin.hpp"

namespace haylen::platform {

// The plugin of the process `haylen.platform.<runtime>`, through which the runtime of a platform provides the `haylen.platform` services of the capabilities that it has, such as the reports of native crashes. A capability that the runtime lacks has no provider, so its client answers `unsupported` with the sentence of its description.
class RuntimePlugin final : public core::Plugin {
  public:
    explicit RuntimePlugin(std::string_view runtime);

    void define(core::PluginDefinition& definition) override;

    // Provides the service of a provider of the contract, which lives as long as the process.
    template <typename T> void provide(T& provider) {
        provisions.push_back({.service = decltype(provider.getClient())::kName, .object = provider.getObject()});
    }

  private:
    struct Provision {
        std::string_view service;
        HaylenObject object{};
    };

    std::string id;
    std::vector<Provision> provisions;
};

} // namespace haylen::platform
