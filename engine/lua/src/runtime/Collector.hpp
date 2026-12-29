#pragma once

#include <chrono>
#include <cstdint>

struct lua_State;

namespace haylen::lua {

// Frees what no script reaches anymore a little at the end of each frame, through the incremental mode of the collector of Lua. A cycle starts once the heap of Lua or the memory that the objects of the engine hold grew by a share, since a texture weighs a few bytes to Lua however large it is, and it takes more time in each frame the closer the heap comes to twice its size. The automatic steps of Lua stay on behind it, for a script that makes much garbage inside one frame.
class Collector final {
  public:
    using Duration = std::chrono::duration<double>;

    explicit Collector(lua_State* L);

    // Goes on with the cycle that runs, or starts one that is due. The time that the frame has left bounds the step, which a frame that is late keeps at its least. A script that stopped the collector keeps it stopped.
    void step(Duration left);

    // Frees everything at once that no script reaches, at a moment when a short pause shows least.
    void collect();

    [[nodiscard]] bool isRunning() const noexcept {
        return running;
    }

    // The time that a step takes at most with that much time left in the frame, where the pressure goes from 0 at the start of a cycle to 1 once the heap reaches twice its size.
    [[nodiscard]] static Duration getBound(Duration left, double pressure) noexcept;

  private:
    // The share that the heap grows by before a cycle starts, and the one at which a step takes its longest.
    static constexpr double kGrowth = 0.5;
    static constexpr double kMostGrowth = 1.0;

    // The bytes that the objects of the engine grow by before a cycle starts, which is also a share of what the last cycle left where that is more.
    static constexpr std::int64_t kNativeGrowth = std::int64_t{64} * 1024 * 1024;
    static constexpr double kNativeShare = 0.5;

    // The least and the most time of a step, and the most that it takes of the time that a frame has left while no pressure asks for more.
    static constexpr Duration kLeastStep = std::chrono::microseconds(500);
    static constexpr Duration kCalmStep = std::chrono::milliseconds(2);
    static constexpr Duration kMostStep = std::chrono::milliseconds(4);
    static constexpr double kShareOfLeft = 0.25;

    // The growth of the heap in percent at which the automatic steps of Lua start a cycle by themselves.
    static constexpr int kAutomaticPause = 200;

    [[nodiscard]] static std::int64_t countHeap(lua_State* L);
    [[nodiscard]] double getPressure(std::int64_t heap) const noexcept;
    [[nodiscard]] bool isDue(std::int64_t heap) const noexcept;
    void finishCycle();

    lua_State* state;
    bool running = false;

    // What the heap of Lua and the objects of the engine held as the last cycle ended.
    std::int64_t keptHeap = 0;
    std::int64_t keptNative = 0;
};

} // namespace haylen::lua
