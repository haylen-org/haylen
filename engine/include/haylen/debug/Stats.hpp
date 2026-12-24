#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/MemoryClient.hpp"
#include "haylen/debug/Counters.hpp"
#include "haylen/debug/ObjectCounter.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/ui/layout/LayoutStats.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::debug {

// A snapshot of what the engine is doing, which the debug overlay shows and `haylen.debug.stats` returns.
class Stats final {
  public:
    // What a bus of the mixer plays right now. The counts cover the voices that play through the bus itself, and `processing` tells whether its process mode runs in the current pause state.
    struct Bus {
        std::string name;
        std::size_t voices = 0;
        std::size_t playing = 0;
        std::size_t paused = 0;
        bool processing = true;
    };

    // Frame times in milliseconds over the recent frames, where the one percent low is the average of the slowest one percent of them, the fixed steps of the current frame with the milliseconds of game time it dropped beyond the most steps a frame runs, and the age of the input of the last frame that the window showed, where the GPU device reports it.
    struct Frame {
        double fps = 0.0;
        double milliseconds = 0.0;
        double average = 0.0;
        double minimum = 0.0;
        double maximum = 0.0;
        double onePercentLow = 0.0;
        std::uint32_t fixedSteps = 0;
        double droppedTime = 0.0;
        std::optional<double> inputAge;
    };

    // Bytes of the memory of the scripts of the app, whichever language runs them, and estimated bytes of GPU and audio memory, where `batches` holds the instance buffers of static sprite batches, `meshes` the vertices, indices, skins and morph targets of 3D meshes and their pools, `buffers` the vertex, index and instance buffers the renderer streams its batches through every frame, `copies` the compressed content that brings textures, buffers and meshes back after a lost GPU device, and the memory that plugins count by category through `haylen.core.Memory`, the largest first.
    struct Memory {
        std::size_t scripts = 0;
        std::int64_t textures = 0;
        std::int64_t targets = 0;
        std::int64_t batches = 0;
        std::int64_t meshes = 0;
        std::int64_t buffers = 0;
        std::int64_t sounds = 0;
        std::int64_t copies = 0;
        std::size_t gpuSpare = 0;
        std::vector<core::MemoryClient::Category> tracked;
    };

    // The last poll of the event loop of Varn: the milliseconds it could take, whether anything ran, whether work remains and the milliseconds the loop can wait before it has work of its own, which is -1 when only work from outside can bring any.
    struct EventLoop {
        double budget = 0.0;
        bool ran = false;
        bool pending = false;
        long long idle = -1;
    };

    struct Counts {
        std::size_t scenes = 0;
        std::size_t tweens = 0;
        std::size_t timers = 0;
        std::size_t voices = 0;
        std::size_t assetsCached = 0;
        std::size_t assetsPending = 0;
        std::size_t sockets = 0;
        std::uint64_t bodies2d = 0;
        std::uint64_t bodies3d = 0;
        std::uint64_t contacts2d = 0;
        std::uint64_t particles2d = 0;
    };

    // Counts the scenes, the tweens and the timers through the services of the contract that the app chose, and 0 of a service that no plugin provides.
    [[nodiscard]] static std::size_t countScenes(const core::Engine& engine);
    [[nodiscard]] static std::size_t countSockets(const core::Engine& engine);
    [[nodiscard]] static std::size_t countTweens(const core::Engine& engine);
    [[nodiscard]] static std::size_t countTimers(const core::Engine& engine);

    // Takes the snapshot with the counters of the rendering of the last frame the frame composer finished.
    [[nodiscard]] static Stats capture(core::Engine& engine, const Counters& lastFrame);

    // Takes the snapshot again into this one, in the storage that its lists hold, so a reader that keeps it allocates nothing once its lists grew.
    void update(core::Engine& engine, const Counters& lastFrame);

    Frame frame;
    EventLoop eventLoop;
    Counters rendering;
    Memory memory;
    Counts counts;

    // What the layout of the UI measured, arranged and laid out again in the last frame.
    ui::LayoutStats layout;
    std::vector<graphics::Device::Pool> pools;
    std::vector<Bus> buses;
    std::vector<ObjectCounter::Snapshot> objects;

  private:
    void measureFrames(core::Engine& engine);
    static void addTracked(void* user, const void* item);
    static void addBus(void* user, const void* item);
    [[nodiscard]] const ObjectCounter::Snapshot* findObject(std::string_view name) const noexcept;

    // The frame times of the history, slowest first, which the measure of the frames sorts.
    std::vector<float> frameTimes;

    // The buses that the mixer reported in this frame, which `addBus` writes over the entries of the frame before.
    std::size_t busCount = 0;
};

} // namespace haylen::debug
