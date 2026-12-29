#pragma once

#include <memory>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/OwnedEntries.hpp"
#include "haylen/graphics/Video.hpp"
#include "haylen/graphics/VideosProvider.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::graphics {

class VideoPlugin;

// The provider of `haylen.graphics.Videos`, through which plugins of any language play the videos of the app. It keeps each video until its owner ends or the plugin closes it, and opens every file through the video plugin, so the registry of the decoders stays the only way to one.
class VideosService final : public VideosProvider {
  public:
    VideosService();

    void start(core::Engine& owner, VideoPlugin& videos) noexcept;
    void stop();

    [[nodiscard]] HaylenHandle open(std::string_view path, const VideosClient::Options& options, HaylenCallback listener, HaylenOwner owner) override;
    void play(HaylenHandle video) override;
    void pause(HaylenHandle video) override;
    void setTime(HaylenHandle video, double seconds) override;
    void follow(HaylenHandle video, double seconds) override;
    void setPlayback(HaylenHandle video, const VideosClient::Playback& playback) override;
    [[nodiscard]] VideosClient::State getState(HaylenHandle video) override;
    [[nodiscard]] HaylenHandle getTexture(HaylenHandle video, HaylenOwner owner) override;
    void close(HaylenHandle video) override;

  private:
    // The listener outlives the signals of the video, which leave with the lifetime.
    struct Entry {
        core::ContractCallback listener;
        std::shared_ptr<Video> video;
        core::LifetimeSource lifetime;
    };

    [[nodiscard]] Video::Options readOptions(const VideosClient::Options& options) const;
    static void hear(const std::shared_ptr<Entry>& entry);
    static void tell(const std::weak_ptr<Entry>& entry, const VideosClient::Event& event);

    // The video of a handle, which its caller holds while its listener may close it.
    [[nodiscard]] std::shared_ptr<Video> find(HaylenHandle video) const;

    core::Engine* engine = nullptr;
    VideoPlugin* plugin = nullptr;
    core::OwnedEntries<std::shared_ptr<Entry>> entries;
};

} // namespace haylen::graphics
