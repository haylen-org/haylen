#include "haylen/plugins/VideoPlugin.hpp"

#include <algorithm>
#include <optional>
#include <stdexcept>
#include <utility>

#include "haylen/content/ContentManager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/FrameClock.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/graphics/ExternalTextures.hpp"
#include "haylen/io/Package.hpp"
#include "io/LentPackageReader.hpp"

namespace haylen::plugins {

void VideoPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.video");
    definition.setName("Video");
    definition.provide(*this);
    definition.require(platform::VideoDecodersClient::kName, decodersObject, core::PluginDefinition::Need::Optional);
    definition.hook<&VideoPlugin::requestFrames>(core::Stages::kPlatform);
    definition.hook<&VideoPlugin::beginFrame>(core::Stages::kPreUpdate, {.before = {"haylen.graphics"}});
}

void VideoPlugin::start(core::Engine&) {
    decoders = platform::VideoDecodersClient(decodersObject);
}

void VideoPlugin::stop(core::Engine&) {
    for (const std::shared_ptr<graphics::Video>& video : videos) {
        video->close();
    }

    videos.clear();
    updating.clear();
}

// A video plays on real time, so the time scale never changes its speed, while its process mode decides whether the pause of the game holds it. Signals of a video may release videos, so the frame walks a copy.
void VideoPlugin::beginFrame(core::Engine& engine, const core::Plugin::StageContext&) {
    const core::FrameClock& clock = engine.getClock();
    updating.assign(videos.begin(), videos.end());
    animating = false;
    for (const std::shared_ptr<graphics::Video>& video : updating) {
        const core::ProcessMode mode = video->getProcessMode() == core::ProcessMode::Inherit ? core::ProcessMode::Pausable : video->getProcessMode();
        const bool running = clock.canProcess(mode);
        video->update(clock.getUnscaledDelta(), running);
        animating = animating || video->getState() == graphics::Video::State::Loading || (video->isPlaying() && running);
    }

    updating.clear();
}

void VideoPlugin::requestFrames(core::Engine& engine, const core::Plugin::StageContext&) {
    if (isMoving()) {
        engine.getFrames().requestFrame(getLifetime());
    }
}

bool VideoPlugin::isMoving() const {
    return animating;
}

std::shared_ptr<graphics::Video> VideoPlugin::create(core::Engine& engine, const std::string& path, const graphics::Video::Options& options) {
    if (!engine.getPackage().assetExists(path)) {
        throw std::invalid_argument("The video \"" + path + "\" does not exist.");
    }

    auto video = std::make_shared<graphics::Video>(engine.getJobs(), engine.getGraphics(), engine.getService<graphics::ExternalTextures>(), engine.getAudio(), options);
    videos.push_back(video);

    // clang-format off
    graphics::Video::Opener opener = [target = decoders, &package = engine.getPackage(), path] {
        // A platform without decoders answers before the file opens, so no lent reader waits for a release.
        if (!target.isPresent()) {
            return target.open({}, path);
        }

        return target.open(io::LentPackageReader::lend(package.openAssetReader(path)), path);
    };
    // clang-format on
    content::ContentManager& content = engine.getContent();
    if (content.isLocal(path)) {
        video->load(std::move(opener));
        return video;
    }

    // clang-format off
    content.acquire({path}, {}, [weak = std::weak_ptr<graphics::Video>(video), opener = std::move(opener)](std::optional<content::Error> error) mutable {
        const std::shared_ptr<graphics::Video> alive = weak.lock();
        if (!alive) {
            return;
        }

        if (error) {
            alive->load([message = std::string(error->what())]() -> platform::VideoDecoderClient { throw std::runtime_error(message); });
            return;
        }

        alive->load(std::move(opener));
    });
    // clang-format on
    return video;
}

void VideoPlugin::release(graphics::Video& video) {
    video.close();
    std::erase_if(videos, [&video](const std::shared_ptr<graphics::Video>& entry) { return entry.get() == &video; });
}

} // namespace haylen::plugins
