#pragma once

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "haylen/core/Lifetime.hpp"
#include "haylen/gpu/Api.hpp"
#include "haylen/gpu/DeviceRequest.hpp"
#include "haylen/gpu/DeviceRequesterClient.hpp"

namespace haylen::gpu {

// The requesters of the process, which ask the GPU device for what they need before it starts, such as a plugin of an upscaler that needs extensions of Vulkan or one that loads a library that hooks the graphics API. The platform asks every requester, in the order they were added, before it creates the device of each graphics API that it tries, and tells each one how the device started. Plugins of every language add theirs through `haylen.gpu.DeviceRequests`. Every function runs on the frame thread.
class DeviceRequests final {
  public:
    // Asks the device of each graphics API for what its owner needs.
    class Requester {
      public:
        // How the device of a graphics API started with a request, in the words of the contract.
        using Outcome = DeviceRequesterClient::Outcome;

        Requester() = default;
        Requester(const Requester&) = delete;
        Requester& operator=(const Requester&) = delete;
        virtual ~Requester() = default;

        // The request for the device of the API, or nothing when the requester asks nothing of it. Throws with a clear sentence when the requester fails, which the platform logs before it goes on without it.
        [[nodiscard]] virtual std::optional<DeviceRequest> request(Api api) = 0;

        // Hears how the device of the API that the requester asked something of started, with the sentence that says why when it started without the request or did not start.
        virtual void answer(Api api, Outcome outcome, const std::string& reason) = 0;
    };

    // Adds the requester after the ones added before it, until the owner ends or it is removed.
    static void add(std::shared_ptr<Requester> requester, core::Lifetime owner);

    static void remove(const Requester& requester);

    // The requesters whose owners last, in the order they were added.
    [[nodiscard]] static std::vector<std::shared_ptr<Requester>> getRequesters();

  private:
    struct Entry {
        std::shared_ptr<Requester> requester;
        core::Lifetime owner;
    };

    [[nodiscard]] static std::vector<Entry>& getEntries();
};

} // namespace haylen::gpu
