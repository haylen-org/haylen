#pragma once

#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/port/Services.hpp"

namespace haylen::port {

// The process of a port, which starts the way the process of every platform starts and then reaches the engine only through the services of the plugin contract. The runtime of the port drives the player through `haylen.core.Embedding`, which runs the launch phases of the process, creates the player for the command line, starts the app, plays its frames, suspends and resumes it, ends it and the process and reports when an app starts, fails to start, stops or finishes a frame. It hands the events of its window and its system to `haylen.platform.EventQueue` and reports what its system tells through `haylen.platform.SystemState`.
class Process final {
  public:
    // Starts the process as every platform does, with the check of the processor and the handlers of native crashes, and installs the services of the platform for the rest of the process. Throws `std::runtime_error` with the sentence that names the instructions that the processor lacks, and `std::invalid_argument` when the platform or the displays are missing or the services were installed already.
    static void start(Services services);

    // Finds a service of the plugin contract, such as `core::EmbeddingClient`, which the process provides from its start, and `platform::EventQueueClient`. A service that no plugin provides, or that the plugins of the process have not started yet, has an absent client.
    template <typename Client> [[nodiscard]] static Client findService() {
        return Client(findService(Client::kName));
    }

    // Finds the object of a service by its name, or an empty object when no plugin provides it.
    [[nodiscard]] static HaylenObject findService(std::string_view name);
};

} // namespace haylen::port
