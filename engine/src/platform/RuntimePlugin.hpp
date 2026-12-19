#pragma once

#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Plugin.hpp"
#include "haylen/port/Provision.hpp"

namespace haylen::platform {

// The plugin of the process `haylen.platform.<runtime>`, through which the runtime of a platform provides the `haylen.platform` services of the capabilities that it has, such as the reports of native crashes. A capability that the runtime lacks has no provider, so its client answers `unsupported` with the sentence of its description. As the provider of `haylen.platform.System`, it follows the system from the launch phase `haylen.launch.platform`, once the platform can tell its theme, its battery and its languages, until the process stops.
class RuntimePlugin final : public core::Plugin {
  public:
    // How the runtime follows the system, which it reports through `haylen.platform.SystemState`, and stops following it.
    struct Following {
        std::function<void()> start;
        std::function<void()> stop;
    };

    explicit RuntimePlugin(std::string_view runtime);

    void define(core::PluginDefinition& definition) override;
    void stopProcess(core::Kernel& kernel) override;

    void provide(port::Provision provision);

    // Provides the service of a provider of the contract that lives as long as the process by itself.
    template <typename T> void provide(T& provider) {
        provide(port::Provision{.service = decltype(provider.getClient())::kName, .object = provider.getObject(), .provider = nullptr});
    }

    [[nodiscard]] bool provides(std::string_view service) const noexcept;

    void setFollowing(Following value) {
        following = std::move(value);
    }

  private:
    void follow(core::Kernel& kernel);

    std::string id;
    std::vector<port::Provision> provisions;
    Following following;
    bool followed = false;
};

} // namespace haylen::platform
