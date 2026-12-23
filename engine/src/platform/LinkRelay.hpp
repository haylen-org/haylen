#pragma once

#include <mutex>
#include <string>
#include <vector>

namespace haylen::platform {

// Carries the links that open the app, such as one of a URL scheme that its plugins declare, from the platform to the engine, which publishes each one as `linkOpened`. Links belong to the process, so the link that launched the app, or one that arrives while no app runs, waits for the next app, and one that arrives while a launched app plays waits for the app that launched it. Platforms report links from any thread.
class LinkRelay final {
  public:
    void receive(std::string url);

    [[nodiscard]] bool hasLinks();

    // Tells whether a link arrived since the last call, for the platform that brings its window forward for one, whether or not the app took the link yet.
    [[nodiscard]] bool takeArrival();

    // Hands over the links that arrived since the last call, in order, which the engine does on the frame thread.
    [[nodiscard]] std::vector<std::string> take();

  private:
    std::mutex mutex;
    std::vector<std::string> links;
    bool arrived = false;
};

} // namespace haylen::platform
