#pragma once

#include <array>
#include <string_view>

#include "haylen/2d/animation/SpriteFrame2D.hpp"
#include "haylen/math/Vec2.hpp"

struct lua_State;

namespace haylen::lua {
class Options;
} // namespace haylen::lua

namespace haylen::lua::animation2d {

// Installs `haylen.animation2d` with the `SpriteAnimation2D` and `SpriteAtlas2D` classes and the classes of sprite animators, animated batches, skeletons, poses, the handles of the animators of 2D nodes, clip players, atlas builders and chains. Frames count from one in Lua.
class Animation2DBinding final {
  public:
    static void install(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 8> kGridFields{"frameWidth", "frameHeight", "cells", "framesPerSecond", "loop", "margin", "spacing", "ticksPerFrame"};
    static constexpr std::array<std::string_view, 2> kTimingFields{"framesPerSecond", "loop"};
    static constexpr std::array<std::string_view, 9> kFrameFields{"source", "offset", "originalSize", "pivot", "duration", "ticks", "boxes", "points", "events"};
    static constexpr std::array<std::string_view, 5> kBoxFields{"name", "x", "y", "width", "height"};
    static constexpr std::array<std::string_view, 3> kPointFields{"name", "x", "y"};
    // The pivot of `atlas:apply` for the frames without a pivot of their own, the center of the untrimmed frame.
    static constexpr haylen::math::Vec2 kCenterPivot{0.5F, 0.5F};

    [[nodiscard]] static float readFramesPerSecond(lua_State* L, const lua::Options& fields, int index);

    // Reads a frame of `fromFrames`, a source rectangle or a table with its source and its data.
    [[nodiscard]] static haylen::animation2d::SpriteFrame2D readFrame(lua_State* L, int index, float duration);
    static void pushFrame(lua_State* L, const haylen::animation2d::SpriteFrame2D& frame);

    static int fromGrid(lua_State* L);
    static int fromFrames(lua_State* L);

    static int animationDuration(lua_State* L);
    static int animationCycleDuration(lua_State* L);
    static int animationFrameCount(lua_State* L);
    static int animationTexture(lua_State* L);
    static int animationFrame(lua_State* L);
    static int animationFrameAt(lua_State* L);
    static int animationFrameData(lua_State* L);
    static int animationAddEvent(lua_State* L);
    static int animationCountsTicks(lua_State* L);

    static int atlasTexture(lua_State* L);
    static int atlasFrameNames(lua_State* L);
    static int atlasAnimationNames(lua_State* L);
    static int atlasSliceNames(lua_State* L);
    static int atlasHasFrame(lua_State* L);
    static int atlasHasAnimation(lua_State* L);
    static int atlasHasSlice(lua_State* L);
    static int atlasFrame(lua_State* L);
    static int atlasAnimation(lua_State* L);
    static int atlasSlice(lua_State* L);
    static int atlasSource(lua_State* L);
    static int atlasApply(lua_State* L);
    static int atlasAnimationFromFrames(lua_State* L);
    static int atlasSubset(lua_State* L);

    static int open(lua_State* L);
};

} // namespace haylen::lua::animation2d
