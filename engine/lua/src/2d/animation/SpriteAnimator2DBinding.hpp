#pragma once

#include <memory>

#include "haylen/2d/animation/SpriteAnimator2D.hpp"
#include "haylen/2d/animation/SpriteFrame2D.hpp"
#include "haylen/2d/graphics/Sprite2D.hpp"
#include "haylen/animation/StateGraphPlayer.hpp"

struct lua_State;

namespace haylen::lua::animation2d {

// Installs the `SpriteAnimator2D` class of `haylen.animation2d`, which plays sprite animations on the sprite, or the `sprite2d` component of a node, that it shows its frames on. Frames count from one in Lua.
class SpriteAnimator2DBinding final {
  public:
    static void install(lua_State* L);

    // Creates an animator with `animation2d.newSpriteAnimator(sprite)`, which shows the frame it plays on the sprite, or on the sprite of a `sprite2d` component, after every update, step and seek.
    static int create(lua_State* L);

  private:
    [[nodiscard]] static haylen::animation2d::SpriteAnimator2D& check(lua_State* L);

    // Returns the sprite the animator at index 1 shows its frames on, a copy for a `sprite2d` component, or one at the origin that shows the frame for an animator that a plugin made, which has no sprite of its own.
    [[nodiscard]] static haylen::graphics2d::Sprite2D readSprite(lua_State* L, const haylen::animation2d::SpriteFrame2D& shown);

    // Shows the frame the animator at index 1 plays on its sprite.
    static void show(lua_State* L);

    static int add(lua_State* L);
    static int play(lua_State* L);
    static int queue(lua_State* L);
    static int clearQueue(lua_State* L);
    static int queuedCount(lua_State* L);
    static int paused(lua_State* L);
    static int setPaused(lua_State* L);
    static int setTime(lua_State* L);
    static int has(lua_State* L);
    static int animation(lua_State* L);
    static int update(lua_State* L);
    static int step(lua_State* L);
    static int box(lua_State* L);
    static int point(lua_State* L);
    static int sprite(lua_State* L);
    static int current(lua_State* L);
    static int frame(lua_State* L);
    static int time(lua_State* L);
    static int playing(lua_State* L);
    static int finished(lua_State* L);
    static int on(lua_State* L);
    [[nodiscard]] static std::shared_ptr<haylen::animation::StateGraphPlayer::Target> makeTarget(lua_State* L, int object, int options);
};

} // namespace haylen::lua::animation2d
