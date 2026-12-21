#include "haylen/plugins/VideoPlugin.hpp"

#include <algorithm>
#include <utility>

#include "haylen/assets/Manager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/FrameClock.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/graphics/ExternalTextures.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/plugins/AudioPlugin.hpp"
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

void VideoPlugin::start(core::Engine& engine) {
    decoders = platform::VideoDecodersClient(decodersObject);

    // clang-format off
    reloads = core::ScopedConnection(engine.getEvents().on<assets::Manager::AssetReloaded>([this, &engine](const assets::Manager::AssetReloaded& reloaded, core::EventBus::Event&) {
        if (reloaded.type == "video") {
            reopen(engine, reloaded.path);
        }
    }));
    // clang-format on
}

void VideoPlugin::stop(core::Engine&) {
    for (const std::shared_ptr<graphics::Video>& video : videos) {
        video->close();
    }

    reloads.disconnect();
    loading.clear();
    videos.clear();
    updating.clear();
}

// A video plays on real time, so the time scale never changes its speed, while its process mode decides whether the pause of the game holds it. Signals of a video may release videos, so the frame walks a copy.
void VideoPlugin::beginFrame(core::Engine& engine, const core::Plugin::StageContext&) {
    std::erase_if(loading, [](const Loading& entry) { return isSettled(entry); });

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

std::shared_ptr<graphics::Video> VideoPlugin::create(core::Engine& engine, std::shared_ptr<graphics::VideoFile> file, const graphics::Video::Options& options) {
    auto video = std::make_shared<graphics::Video>(engine.getJobs(), engine.getGraphics(), engine.getService<graphics::ExternalTextures>(), engine.getService<haylen::plugins::AudioPlugin>().getMixer(), options);
    videos.push_back(video);
    graphics::Video::Opener opener = makeOpener(engine, file->getPath());
    video->load(std::move(file), std::move(opener));
    return video;
}

// The load settles on the frame thread, and its entry leaves at the start of a later frame, once the video took its file or its failure, since the handle that settles it is the one the entry holds.
std::shared_ptr<graphics::Video> VideoPlugin::create(core::Engine& engine, std::string_view path, const graphics::Video::Options& options) {
    auto video = std::make_shared<graphics::Video>(engine.getJobs(), engine.getGraphics(), engine.getService<graphics::ExternalTextures>(), engine.getService<haylen::plugins::AudioPlugin>().getMixer(), options);
    assets::Handle<std::shared_ptr<graphics::VideoFile>> file = engine.getAssets().loadAsync<std::shared_ptr<graphics::VideoFile>>("video", path);
    videos.push_back(video);

    // clang-format off
    core::Connection done = file.onDone([this, &engine, weak = std::weak_ptr<graphics::Video>(video)](const assets::Handle<std::shared_ptr<graphics::VideoFile>>& loaded) {
        const std::shared_ptr<graphics::Video> alive = weak.lock();
        if (!alive) {
            return;
        }

        if (const assets::LoadError* error = loaded.getError()) {
            alive->refuse(error->what());
            return;
        }

        const std::shared_ptr<graphics::VideoFile>& source = loaded.get();
        alive->load(source, makeOpener(engine, source->getPath()));
    }, getLifetime());
    // clang-format on
    loading.push_back({.video = video, .file = std::move(file), .done = core::ScopedConnection(std::move(done))});
    return video;
}

bool VideoPlugin::isSettled(const Loading& entry) {
    const std::shared_ptr<graphics::Video> video = entry.video.lock();
    return video == nullptr || video->getFile() != nullptr || video->getState() == graphics::Video::State::Failed;
}

graphics::Video::Opener VideoPlugin::makeOpener(core::Engine& engine, const std::string& path) const {
    // clang-format off
    return [target = decoders, &package = engine.getPackage(), path] {
        // A platform without decoders answers before the file opens, so no lent reader waits for a release.
        if (!target.isPresent()) {
            return target.open({}, path);
        }

        return target.open(io::LentPackageReader::lend(package.openAssetReader(path)), path);
    };
    // clang-format on
}

// Opening a video runs no code of the app, so the videos of the file reopen in place.
void VideoPlugin::reopen(core::Engine& engine, const std::string& path) {
    for (const std::shared_ptr<graphics::Video>& video : videos) {
        const std::shared_ptr<graphics::VideoFile>& file = video->getFile();
        if (file && file->getPath() == path) {
            video->reopen(makeOpener(engine, path));
        }
    }
}

void VideoPlugin::release(graphics::Video& video) {
    video.close();
    std::erase_if(loading, [&video](const Loading& entry) { return entry.video.lock().get() == &video; });
    std::erase_if(videos, [&video](const std::shared_ptr<graphics::Video>& entry) { return entry.get() == &video; });
}

} // namespace haylen::plugins
