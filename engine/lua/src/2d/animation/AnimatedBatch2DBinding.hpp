#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include "haylen/2d/graphics/AnimatedBatch2D.hpp"
#include "haylen/2d/graphics/PartColors2D.hpp"
#include "haylen/animation/StateGraphPlayer.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/math/Vec2.hpp"
#include "runtime/Owners.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics2d::AnimatedBatch2D> {
    static constexpr const char* kName = "haylen.AnimatedBatch2D";
    using Storage = std::shared_ptr<haylen::graphics2d::AnimatedBatch2D>;
};

} // namespace haylen::lua

namespace haylen::lua::animation2d {

// Installs the `AnimatedBatch2D` class of `haylen.animation2d`, whose sprites are numbered from one.
class AnimatedBatch2DBinding final {
  public:
    // What `batch:on` listens to.
    enum class Event : std::uint8_t {
        Complete,
    };

    static void install(lua_State* L);

    // Creates a batch with `animation2d.newAnimatedBatch(texture, animations)`, where `animations` maps names to animations.
    static int create(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 5> kAnimationFields{"animation", "speed", "scaleX", "scaleY", "partColors"};
    static constexpr std::array<std::string_view, 1> kTargetFields{"sprite"};

    // The state of the Lua call that advances a batch, where its complete listeners run.
    inline static lua_State* advancing = nullptr;

    [[nodiscard]] static haylen::graphics2d::AnimatedBatch2D& check(lua_State* L);
    [[nodiscard]] static std::size_t checkIndex(lua_State* L, int index, const haylen::graphics2d::AnimatedBatch2D& batch);

    // What the animation keys of a sprite table give a sprite.
    struct Animation {
        std::string name{};
        float speed = 1.0F;
        haylen::math::Vec2 scale{1.0F, 1.0F};
        std::optional<haylen::graphics2d::PartColors2D> partColors{};
    };

    // Reads the animation keys that a sprite table holds and leaves the others as they are.
    static void readAnimation(lua_State* L, int table, Animation& animation);
    static void applyAnimation(haylen::graphics2d::AnimatedBatch2D& batch, std::size_t index, const Animation& animation);
    template <typename Advance> static void advance(lua_State* L, Advance&& body);
    static void notifyEnded(const lua::Owners::Function& function, lua_State* main, std::span<const std::size_t> ended);
    static void callEnded(const lua::Owners::Function& function, lua_State* state, std::span<const std::size_t> ended, bool reported);

    // Pushes the list of the numbers that scripts know the sprites by, which count from 1.
    static void pushSprites(lua_State* L, std::span<const std::size_t> sprites);

    static int add(lua_State* L);
    static int set(lua_State* L);
    static int get(lua_State* L);
    static int play(lua_State* L);
    static int seek(lua_State* L);
    static int animationOf(lua_State* L);
    static int frameOf(lua_State* L);
    static int remove(lua_State* L);
    static int clear(lua_State* L);
    static int reserve(lua_State* L);
    static int size(lua_State* L);
    static int animationNames(lua_State* L);
    static int addAnimation(lua_State* L);
    static int writeFields(lua_State* L);
    static int readFields(lua_State* L);
    static int update(lua_State* L);
    static int step(lua_State* L);
    static int finished(lua_State* L);
    static int draw(lua_State* L);
    static int on(lua_State* L);
    static int texture(lua_State* L);
    [[nodiscard]] static std::shared_ptr<haylen::animation::StateGraphPlayer::Target> makeTarget(lua_State* L, int object, int options);
};

} // namespace haylen::lua::animation2d

namespace haylen::core {

template <> struct EnumNames<haylen::lua::animation2d::AnimatedBatch2DBinding::Event> : EnumTable<haylen::lua::animation2d::AnimatedBatch2DBinding::Event> {
    static constexpr std::array<Entry, 1> kNames{{{"complete", Value::Complete}}};
};

} // namespace haylen::core
