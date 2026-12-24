#include "haylen/debug/Stats.hpp"

#include <algorithm>
#include <chrono>
#include <functional>
#include <numeric>
#include <optional>

#include "haylen/assets/Manager.hpp"
#include "haylen/audio/MixerClient.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/FrameClock.hpp"
#include "haylen/debug/DebugPlugin.hpp"
#include "haylen/debug/Profiler.hpp"
#include "haylen/net/SocketsClient.hpp"
#include "haylen/platform/BoundaryGuard.hpp"
#include "haylen/scenes/ScenesClient.hpp"
#include "haylen/timers/TimersClient.hpp"
#include "haylen/tweens/TweensClient.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/Ui.hpp"

namespace haylen::debug {

const ObjectCounter::Snapshot* Stats::findObject(std::string_view name) const noexcept {
    const auto found = std::ranges::find(objects, name, &ObjectCounter::Snapshot::name);
    return found != objects.end() ? &*found : nullptr;
}

// The slowest frames come first, so the one percent low averages the head of the list.
void Stats::measureFrames(core::Engine& engine) {
    const Profiler& profiler = engine.getProfiler();
    const std::optional<double> inputAge = engine.getGraphics().getInputAge();
    frame = {.milliseconds = profiler.getLastFrameMilliseconds(), .fixedSteps = engine.getClock().getFixedStepCount(), .droppedTime = engine.getClock().getDroppedTime() * 1000.0, .inputAge = inputAge ? std::optional<double>(*inputAge * 1000.0) : std::nullopt};
    profiler.readFrameHistory(frameTimes);
    if (frameTimes.empty()) {
        return;
    }

    std::ranges::sort(frameTimes, std::greater<>());
    const std::size_t slowest = std::max<std::size_t>(1, frameTimes.size() / 100);
    frame.average = std::accumulate(frameTimes.begin(), frameTimes.end(), 0.0) / static_cast<double>(frameTimes.size());
    frame.fps = profiler.getFramesPerSecond();
    frame.minimum = frameTimes.back();
    frame.maximum = frameTimes.front();
    frame.onePercentLow = std::accumulate(frameTimes.begin(), frameTimes.begin() + static_cast<std::ptrdiff_t>(slowest), 0.0) / static_cast<double>(slowest);
}

Stats Stats::capture(core::Engine& engine, const Counters& lastFrame) {
    Stats stats;
    stats.update(engine, lastFrame);
    return stats;
}

// Receives one category from the provider of the memory, which may be code of another language.
void Stats::addTracked(void* user, const void* item) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [user, item] {
        auto& tracked = *static_cast<std::vector<core::MemoryClient::Category>*>(user);
        tracked.push_back(core::MemoryClient::Category::fromC(*static_cast<const HaylenCoreMemoryCategory*>(item)));
    });
    // clang-format on
}

// The entries of the frame before keep their names, so a frame whose buses did not change allocates nothing.
void Stats::addBus(void* user, const void* item) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [user, item] {
        auto& stats = *static_cast<Stats*>(user);
        const audio::MixerClient::BusStats bus = audio::MixerClient::BusStats::fromC(*static_cast<const HaylenAudioMixerBusStats*>(item));
        if (stats.busCount == stats.buses.size()) {
            stats.buses.emplace_back();
        }

        Bus& entry = stats.buses[stats.busCount++];
        entry.name.assign(bus.name);
        entry.voices = bus.voices;
        entry.playing = bus.playing;
        entry.paused = bus.paused;
        entry.processing = bus.processing;
    });
    // clang-format on
}

void Stats::update(core::Engine& engine, const Counters& lastFrame) {
    measureFrames(engine);
    const core::Engine::EventLoopPoll& polled = engine.getEventLoopPoll();
    eventLoop = {.budget = std::chrono::duration<double, std::milli>(polled.budget).count(), .ran = polled.ran, .pending = polled.pending, .idle = polled.idleMilliseconds};
    rendering = lastFrame;
    engine.getGraphics().readPools(pools);
    const auto mixer = engine.findClient<audio::MixerClient>();
    busCount = 0;
    if (mixer.isPresent()) {
        mixer.readBuses(HaylenSink{.write = &Stats::addBus, .user = this});
    }

    buses.resize(busCount);
    ObjectCounter::readAll(objects);

    memory.scripts = engine.getService<DebugPlugin>().getScriptMemory();
    // clang-format off
    const auto bytesOf = [this](std::string_view name) {
        const ObjectCounter::Snapshot* found = findObject(name);
        return found != nullptr ? found->bytes : 0;
    };
    const auto aliveOf = [this](std::string_view name) {
        const ObjectCounter::Snapshot* found = findObject(name);
        return found != nullptr ? found->alive : 0;
    };
    // clang-format on

    memory.textures = bytesOf("Texture");
    memory.targets = bytesOf("RenderTarget");
    memory.batches = bytesOf("StaticSpriteBatch");
    memory.meshes = bytesOf("Mesh3D") + bytesOf("MeshPool3D");
    memory.buffers = bytesOf("RendererBuffers");
    memory.sounds = bytesOf("Sound");
    memory.copies = bytesOf("GpuContentCopy");
    memory.gpuSpare = engine.getGraphics().getSpareBytes();
    memory.tracked.clear();
    engine.getClient<core::MemoryClient>().listUsages(HaylenSink{.write = &Stats::addTracked, .user = &memory.tracked});
    std::ranges::sort(memory.tracked, std::ranges::greater{}, &core::MemoryClient::Category::bytes);

    counts.scenes = countScenes(engine);
    counts.tweens = countTweens(engine);
    counts.timers = countTimers(engine);
    counts.voices = mixer.isPresent() ? mixer.getVoiceCount() : 0;
    counts.assetsCached = engine.getAssets().getCachedCount();
    counts.assetsPending = engine.getAssets().getPendingCount();
    counts.sockets = countSockets(engine);
    counts.bodies2d = aliveOf("PhysicsBody2D");
    counts.bodies3d = aliveOf("PhysicsBody3D");
    counts.contacts2d = aliveOf("PhysicsContact2D");
    counts.particles2d = aliveOf("Particle");
    const ui::Ui* ui = engine.findService<ui::Ui>();
    layout = ui != nullptr ? ui->getLastStats().layout : ui::LayoutStats{};
}

std::size_t Stats::countScenes(const core::Engine& engine) {
    const scenes::ScenesClient scenes = engine.findClient<scenes::ScenesClient>();
    return scenes.isPresent() ? scenes.getDepth() : 0;
}

std::size_t Stats::countSockets(const core::Engine& engine) {
    const net::SocketsClient sockets = engine.findClient<net::SocketsClient>();
    return sockets.isPresent() ? static_cast<std::size_t>(sockets.getOpenSocketCount()) : 0;
}

std::size_t Stats::countTweens(const core::Engine& engine) {
    const tweens::TweensClient tweens = engine.findClient<tweens::TweensClient>();
    return tweens.isPresent() ? tweens.getCount() : 0;
}

std::size_t Stats::countTimers(const core::Engine& engine) {
    const timers::TimersClient timers = engine.findClient<timers::TimersClient>();
    return timers.isPresent() ? timers.getCount() : 0;
}

} // namespace haylen::debug
