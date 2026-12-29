#include "haylen/graphics/VideoPlugin.hpp"
#include "haylen/core/Owners.hpp"

#include <algorithm>
#include <utility>

#include "graphics/VideoDecodersService.hpp"
#include "graphics/VideosService.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/audio/MixerClient.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/FrameClock.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/graphics/ExternalTextures.hpp"
#include "haylen/graphics/VideosClient.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/platform/SystemVideoDecodersClient.hpp"
#include "io/LentPackageReader.hpp"

namespace haylen::graphics {

VideoPlugin::VideoPlugin() : service(std::make_unique<VideosService>()) {}

VideoPlugin::~VideoPlugin() = default;

void VideoPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.video");
    definition.setName("Video");
    decoders = std::make_shared<VideoDecodersService>();
    definition.provide(*this);
    definition.provide(VideoDecodersClient::kName, decoders->getObject());
    definition.provide(VideosClient::kName, service->getObject());
    definition.require(ExternalTextures::kService, externalTexturesObject);
    definition.require(audio::MixerClient::kName, mixerObject, core::PluginDefinition::Need::Optional);
    definition.require(platform::SystemVideoDecodersClient::kName, systemDecodersObject, core::PluginDefinition::Need::Optional);
    definition.hook<&VideoPlugin::requestFrames>(core::Stages::kPlatform);
    definition.hook<&VideoPlugin::beginFrame>(core::Stages::kPreUpdate, {.before = {"haylen.graphics"}, .after = {}});
}

void VideoPlugin::start(core::Engine& engine) {
    decoders->start(core::Owners(engine.getKernel()), platform::SystemVideoDecodersClient(systemDecodersObject));
    service->start(engine, *this);

    // clang-format off
    reloads = core::ScopedConnection(engine.getEvents().on<assets::Manager::AssetReloaded>([this, &engine](const assets::Manager::AssetReloaded& reloaded, core::EventBus::Event&) {
        if (reloaded.type == "video") {
            reopen(engine, reloaded.path);
        }
    }));
    // clang-format on
}

void VideoPlugin::stop(core::Engine&) {
    service->stop();
    for (const std::shared_ptr<Video>& video : videos) {
        video->release();
    }

    reloads.disconnect();
    decoders->stop();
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
    for (const std::shared_ptr<Video>& video : updating) {
        const core::ProcessMode mode = video->getProcessMode() == core::ProcessMode::Inherit ? core::ProcessMode::Pausable : video->getProcessMode();
        const bool running = clock.canProcess(mode);
        video->update(clock.getUnscaledDelta(), running);
        animating = animating || video->getState() == Video::State::Loading || (video->getState() == Video::State::Ready && video->isSeeking()) || (video->isPlaying() && running);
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

std::shared_ptr<Video> VideoPlugin::create(core::Engine& engine, std::shared_ptr<VideoFile> file, const Video::Options& options) {
    auto video = std::make_shared<Video>(engine.getJobs(), engine.getGraphics(), engine.getService<ExternalTextures>(), engine.findClient<audio::MixerClient>(), options);
    videos.push_back(video);
    Video::Opener opener = makeOpener(engine, *file);
    video->load(std::move(file), std::move(opener));
    return video;
}

// The load settles on the frame thread, and its entry leaves at the start of a later frame, once the video took its file or its failure, since the handle that settles it is the one the entry holds.
std::shared_ptr<Video> VideoPlugin::create(core::Engine& engine, std::string_view path, const Video::Options& options) {
    auto video = std::make_shared<Video>(engine.getJobs(), engine.getGraphics(), engine.getService<ExternalTextures>(), engine.findClient<audio::MixerClient>(), options);
    assets::Handle<std::shared_ptr<VideoFile>> file = engine.getAssets().loadAsync<std::shared_ptr<VideoFile>>("video", path);
    videos.push_back(video);

    // clang-format off
    core::Connection done = file.onDone([this, &engine, weak = std::weak_ptr<Video>(video)](const assets::Handle<std::shared_ptr<VideoFile>>& loaded) {
        const std::shared_ptr<Video> alive = weak.lock();
        if (!alive) {
            return;
        }

        if (const assets::LoadError* error = loaded.getError()) {
            alive->refuse(core::Failure::from(*error));
            return;
        }

        const std::shared_ptr<VideoFile>& source = loaded.get();
        alive->load(source, makeOpener(engine, *source));
    }, getLifetime());
    // clang-format on
    loading.push_back({.video = video, .file = std::move(file), .done = core::ScopedConnection(std::move(done))});
    return video;
}

bool VideoPlugin::isSettled(const Loading& entry) {
    const std::shared_ptr<Video> video = entry.video.lock();
    return video == nullptr || video->getFile() != nullptr || video->getState() == Video::State::Failed;
}

Video::Opener VideoPlugin::makeOpener(core::Engine& engine, const VideoFile& file) const {
    // clang-format off
    return [target = decoders, &package = engine.getPackage(), path = file.getPath(), reader = file.getReader()] {
        return target->getClient().open(io::LentPackageReader::lend(reader ? reader : package.openAssetReader(path)), path);
    };
    // clang-format on
}

// Opening a video runs no code of the app, so the videos of the file reopen in place, while a video from bytes names no file of the package.
void VideoPlugin::reopen(core::Engine& engine, const std::string& path) {
    for (const std::shared_ptr<Video>& video : videos) {
        const std::shared_ptr<VideoFile>& file = video->getFile();
        if (file && (!file->getReader() || file->isConverted()) && file->getPath() == path) {
            video->reopen(makeOpener(engine, *file));
        }
    }
}

void VideoPlugin::release(Video& video) {
    video.release();
    std::erase_if(loading, [&video](const Loading& entry) { return entry.video.lock().get() == &video; });
    std::erase_if(videos, [&video](const std::shared_ptr<Video>& entry) { return entry.get() == &video; });
}

} // namespace haylen::graphics
