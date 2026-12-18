#pragma once

#include <memory>
#include <string_view>

#include "haylen/port/Services.hpp"

namespace haylen::io {
class Package;
} // namespace haylen::io

namespace haylen::platform {

// The services of the platform as the player reaches them. Every platform runtime, of the engine or of a port, installs the services of its platform by capability once, and each capability that the platform does not provide answers through the absent client of its service of the contract. The services live as long as the process, since other threads may still use them while it exits.
class Services final {
  public:
    // Throws `std::invalid_argument` when the platform, the displays, the system or the user data are missing, or when services were installed already.
    static void install(port::Services value);

    // Hands the provisions of the installed services to the runtime plugin of the process, which owns them from then on.
    [[nodiscard]] static std::vector<port::Provision> takeProvisions() noexcept;

    static void initialize();
    static void shutdown() noexcept;
    [[nodiscard]] static std::shared_ptr<io::Package> openBundledPackage();

  private:
    // Throws `std::logic_error` before the runtime installed the services, which no runtime of the engine or of a port reaches.
    [[nodiscard]] static const port::Services& getInstalled();
    [[nodiscard]] static bool provides(const port::Services& services, std::string_view service) noexcept;

    static port::Services& installed;
};

} // namespace haylen::platform
