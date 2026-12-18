#pragma once

#include <memory>

namespace haylen::io {
class Package;
}

namespace haylen::port {

// What every platform does for the player: following the system and opening the package that ships with the app. Every port registers it, next to the services `haylen.platform.System` and `haylen.platform.UserData` of its provisions.
class PlatformService {
  public:
    PlatformService() = default;
    PlatformService(const PlatformService&) = delete;
    PlatformService& operator=(const PlatformService&) = delete;
    virtual ~PlatformService() = default;

    // Starts following the system as the first player of the process starts, such as its theme, its battery and its languages, which it reports through `haylen.platform.SystemState`, and stops as the player ends.
    virtual void initialize() = 0;
    virtual void shutdown() noexcept = 0;

    // Opens the package that ships with the app, which plays when the command line names none, with the local content store of a protected release apart from the user data and in a place the system does not back up. Throws `std::runtime_error` with a sentence that says where it looked.
    [[nodiscard]] virtual std::shared_ptr<io::Package> openBundledPackage() = 0;
};

} // namespace haylen::port
