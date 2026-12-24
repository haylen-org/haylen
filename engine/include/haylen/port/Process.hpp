#pragma once

#include <functional>
#include <memory>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/port/Provision.hpp"

namespace haylen::io {
class Package;
}

namespace haylen::port {

// The process of a port, which starts the way the process of every platform starts and then reaches the engine only through the services of the plugin contract. The runtime of the port drives the player through `haylen.core.Embedding`, which runs the launch phases of the process, creates the player for the command line, starts the app, plays its frames, suspends and resumes it, ends it and the process and reports when an app starts, fails to start, stops or finishes a frame. It hands the events of its window and its system to `haylen.platform.EventQueue` and reports what its system tells through `haylen.platform.SystemState`. A port that follows its system, such as its theme or its languages, does so in a plugin of the process, which starts and stops with the process.
class Process final {
  public:
    // What the runtime of a port hands its process: the services of the plugin contract of the capabilities that the port has, which must hold `haylen.platform.System`, `haylen.platform.UserData` and `haylen.platform.SystemDisplays`, the function that opens the package that ships with the app and the one that opens the notices of what it ships. A capability that the port lacks has no provider, so its client answers `unsupported` with the sentence of its description.
    struct Runtime {
        std::vector<Provision> provisions;

        // Opens the package that ships with the app, which plays when the command line names none. Throws `std::runtime_error` with a sentence that says where it looked.
        std::function<std::shared_ptr<io::Package>()> openBundledPackage;

        // Opens the folder `licenses` of the product, where the backend of the port places the notices of the engine, of the libraries of the port and of the plugins, which `platform::System::readLicenses` reads. A worker calls it when the app reads them first. A port without it answers `unsupported`. Throws `std::runtime_error` with a sentence that says what is missing.
        std::function<std::shared_ptr<io::Package>()> openNotices{};
    };

    // Starts the process as every platform does, with the check of the processor and the handlers of native crashes, with the services of the runtime for the rest of the process. Throws `std::runtime_error` with the sentence that names the instructions that the processor lacks, and `std::invalid_argument` when a service that every platform provides or the bundled package is missing, or when the runtime provides a service twice or one that the engine provides.
    static void start(Runtime runtime);

    // Finds a service of the plugin contract, such as `core::EmbeddingClient`, which the process provides from its start, and `platform::EventQueueClient`. A service that no plugin provides, or that the plugins of the process have not started yet, has an absent client.
    template <typename Client> [[nodiscard]] static Client findService() {
        return Client(findService(Client::kName));
    }

    // Finds the object of a service by its name, or an empty object when no plugin provides it.
    [[nodiscard]] static HaylenObject findService(std::string_view name);
};

} // namespace haylen::port
