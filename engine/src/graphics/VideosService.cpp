#include "graphics/VideosService.hpp"

#include <cstdint>
#include <format>
#include <string>
#include <utility>

#include "haylen/core/ContractEnums.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/Owners.hpp"
#include "haylen/core/ProcessMode.hpp"
#include "haylen/graphics/ContractTextures.hpp"
#include "haylen/graphics/DeviceCalls.hpp"
#include "haylen/graphics/VideoPlugin.hpp"

namespace haylen::graphics {

// clang-format off
VideosService::VideosService() : entries([this](const std::shared_ptr<Entry>& entry) {
    entry->lifetime.end();
    plugin->release(*entry->video);
}) {}
// clang-format on

void VideosService::start(core::Engine& owner, VideoPlugin& videos) noexcept {
    engine = &owner;
    plugin = &videos;
}

void VideosService::stop() {
    entries.clear();
}

HaylenHandle VideosService::open(std::string_view path, const VideosClient::Options& options, HaylenCallback listener, HaylenOwner owner) {
    const auto entry = std::make_shared<Entry>();
    entry->listener = core::ContractCallback(listener);
    const core::Lifetime lifetime = core::Owners(engine->getKernel()).toLifetime(owner);
    const Video::Options settings = readOptions(options);
    // clang-format off
    entry->video = DeviceCalls::run([&] { return plugin->create(*engine, path, settings); });
    // clang-format on
    hear(entry);
    return entries.add(entry, lifetime);
}

void VideosService::play(HaylenHandle video) {
    find(video)->play();
}

void VideosService::pause(HaylenHandle video) {
    find(video)->pause();
}

void VideosService::setTime(HaylenHandle video, double seconds) {
    const std::shared_ptr<Video> moved = find(video);
    // clang-format off
    DeviceCalls::run([&] { moved->setTime(seconds); });
    // clang-format on
}

void VideosService::follow(HaylenHandle video, double seconds) {
    const std::shared_ptr<Video> moved = find(video);
    // clang-format off
    DeviceCalls::run([&] { moved->follow(seconds); });
    // clang-format on
}

void VideosService::setPlayback(HaylenHandle video, const VideosClient::Playback& playback) {
    const std::shared_ptr<Video> changed = find(video);
    // clang-format off
    DeviceCalls::run([&] {
        // Both values are checked before either changes, so a refused one leaves the video as it is.
        Video::checkSpeed(playback.speed);
        Video::checkVolume(playback.volume);
        changed->setSpeed(playback.speed);
        changed->setVolume(playback.volume);
        changed->setMuted(playback.muted);
        changed->setLoop(playback.loop);
    });
    // clang-format on
}

VideosClient::State VideosService::getState(HaylenHandle video) {
    const std::shared_ptr<Video> shown = find(video);
    const std::optional<core::Failure>& failure = shown->getFailure();
    return {
        .status = core::ContractEnums::convert<VideosClient::Status>(shown->getState(), "status of a video"),
        .playing = shown->isPlaying(),
        .completed = shown->isCompleted(),
        .seeking = shown->isSeeking(),
        .time = shown->getTime(),
        .duration = shown->getDuration(),
        .width = static_cast<std::uint32_t>(shown->getWidth()),
        .height = static_cast<std::uint32_t>(shown->getHeight()),
        .frameCount = shown->getFrameCount(),
        .playback = {.volume = shown->getVolume(), .speed = shown->getSpeed(), .muted = shown->isMuted(), .loop = shown->isLooping()},
        .code = failure ? std::string_view(failure->code) : std::string_view(),
        .message = failure ? std::string_view(failure->message) : std::string_view(),
    };
}

HaylenHandle VideosService::getTexture(HaylenHandle video, HaylenOwner owner) {
    return ContractTextures::share(*engine, find(video)->getTexture(), owner);
}

void VideosService::close(HaylenHandle video) {
    entries.remove(video, std::format("The video {}", video));
}

Video::Options VideosService::readOptions(const VideosClient::Options& options) const {
    const VideosClient::Playback& playback = options.playback;
    Video::Options settings{.volume = playback.volume, .muted = playback.muted, .loop = playback.loop, .speed = playback.speed, .autoplay = options.autoplay, .processMode = core::ContractEnums::check(options.processMode, "process mode")};
    if (!options.bus.empty()) {
        settings.bus = options.bus;
    }

    if (options.target != 0) {
        settings.target = ContractTextures::getTexture(*engine, options.target);
    }

    return settings;
}

void VideosService::hear(const std::shared_ptr<Entry>& entry) {
    using Kind = VideosClient::EventKind;
    Video& video = *entry->video;
    const std::weak_ptr<Entry> heard = entry;
    const core::Lifetime lifetime = entry->lifetime.getLifetime();
    // clang-format off
    video.ready.connect([heard] { tell(heard, {.kind = Kind::Ready}); }, {.owner = lifetime});
    video.completed.connect([heard] { tell(heard, {.kind = Kind::Complete}); }, {.owner = lifetime});
    video.failed.connect([heard](const core::Failure& failure) { tell(heard, {.kind = Kind::Failed, .code = failure.code, .message = failure.message}); }, {.owner = lifetime});
    // clang-format on
}

// The listener may close the video while it runs, so the call holds it.
void VideosService::tell(const std::weak_ptr<Entry>& entry, const VideosClient::Event& event) {
    const std::shared_ptr<Entry> held = entry.lock();
    if (held && held->listener.isPresent()) {
        held->listener.invoke(VideosClient::Event::toC(event).header);
    }
}

std::shared_ptr<Video> VideosService::find(HaylenHandle video) const {
    const std::shared_ptr<Entry>* found = entries.find(video);
    if (found == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The video {} was closed or its owner ended.", video));
    }

    return (*found)->video;
}

} // namespace haylen::graphics
