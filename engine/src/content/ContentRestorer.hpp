#pragma once

#include <functional>
#include <memory>
#include <vector>

#include "content/Downloader.hpp"
#include "content/LostChunks.hpp"
#include "haylen/content/Error.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Result.hpp"

namespace haylen::content {

// Brings back what the open readers of the content found gone from the device, such as the files of the textures and the sounds that load in parts. A request that fails for want of the network or of room waits until `resume` tells that the content is within reach again. It runs on the frame thread.
class ContentRestorer final {
  public:
    ContentRestorer(core::JobSystem& system, Downloader& contentDownloader, std::shared_ptr<LostChunks> lostChunks, Downloader::Locator locator, std::function<void(const Error&)> failureListener);
    ~ContentRestorer();

    ContentRestorer(const ContentRestorer&) = delete;
    ContentRestorer& operator=(const ContentRestorer&) = delete;

    // Tries the requests that failed again, once the network or the app came back or other content arrived.
    void resume();

  private:
    void bring(LostChunks::Request request);
    void finish(LostChunks::Request request, const core::Result<void, Error>& brought);

    core::JobSystem& jobs;
    Downloader& downloader;
    std::shared_ptr<LostChunks> lost;
    Downloader::Locator locate;

    // Hears of each failure that may pass, so its owner calls `resume` later.
    std::function<void(const Error&)> onFailure;
    std::vector<LostChunks::Request> failed;
    core::LifetimeSource lifetime;
};

} // namespace haylen::content
