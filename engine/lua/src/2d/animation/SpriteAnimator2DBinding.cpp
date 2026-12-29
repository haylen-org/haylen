#include "2d/animation/SpriteAnimator2DBinding.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>

#include "animation/AnimationEvents.hpp"
#include "animation/StateGraphBinding.hpp"
#include "haylen/2d/animation/Animation2DPlugin.hpp"
#include "haylen/2d/graphics/AtlasRegion2D.hpp"
#include "haylen/2d/graphics/Graphics2DPlugin.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/2d/TypeConverter2D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/RegisteredObjects.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "nodes/ComponentBinding.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::animation2d {

int SpriteAnimator2DBinding::create(lua_State* L) {
    if (lua::Userdata::test<haylen::nodes::Component>(L, 1) == nullptr) {
        static_cast<void>(lua::Userdata::check<haylen::graphics2d::Sprite2D>(L, 1));
    }

    const auto animator = std::make_shared<haylen::animation2d::SpriteAnimator2D>();
    lua::Runtime::getEngine(L).getService<haylen::animation2d::Animation2DPlugin>().track(animator);
    lua::Userdata::emplace<haylen::animation2d::SpriteAnimator2D>(L, animator);
    lua::Userdata::setField(L, -1, "sprite", 1);
    return 1;
}

haylen::animation2d::SpriteAnimator2D& SpriteAnimator2DBinding::check(lua_State* L) {
    return lua::Userdata::check<haylen::animation2d::SpriteAnimator2D>(L, 1);
}

haylen::graphics2d::Sprite2D SpriteAnimator2DBinding::readSprite(lua_State* L, const haylen::animation2d::SpriteFrame2D& shown) {
    const haylen::animation2d::SpriteAnimator2D& animator = check(L);
    lua::Userdata::pushField(L, 1, "sprite");
    if (lua_isnil(L, -1)) {
        lua_pop(L, 1);
        haylen::graphics2d::Sprite2D sprite;
        haylen::graphics2d::AtlasRegion2D(shown).apply(sprite, animator.getAnimation(animator.getCurrent()).texture, animator.pivot);
        return sprite;
    }

    const haylen::nodes::Component* component = lua::Userdata::test<haylen::nodes::Component>(L, -1);
    const haylen::graphics2d::Sprite2D sprite = component != nullptr ? lua::Runtime::getEngine(L).getService<haylen::graphics2d::Graphics2DPlugin>().getSprite(*component) : lua::Userdata::check<haylen::graphics2d::Sprite2D>(L, -1);
    lua_pop(L, 1);
    return sprite;
}

void SpriteAnimator2DBinding::show(lua_State* L) {
    const haylen::animation2d::SpriteAnimator2D& animator = check(L);
    const haylen::animation2d::SpriteFrame2D* shown = animator.getShownFrame();
    if (shown == nullptr) {
        return;
    }

    const haylen::graphics2d::AtlasRegion2D region(*shown);
    const haylen::graphics::Texture& texture = animator.getAnimation(animator.getCurrent()).texture;
    lua::Userdata::pushField(L, 1, "sprite");
    if (const haylen::nodes::Component* component = lua::Userdata::test<haylen::nodes::Component>(L, -1)) {
        const haylen::graphics2d::Graphics2DPlugin& graphics = lua::Runtime::getEngine(L).getService<haylen::graphics2d::Graphics2DPlugin>();
        haylen::graphics2d::Sprite2D target = graphics.getSprite(*component);
        region.apply(target, texture, animator.pivot);
        graphics.setSprite(*component, target);
    } else if (!lua_isnil(L, -1)) {
        region.apply(lua::Userdata::check<haylen::graphics2d::Sprite2D>(L, -1), texture, animator.pivot);
    }

    lua_pop(L, 1);
}

int SpriteAnimator2DBinding::add(lua_State* L) {
    check(L).add(lua::Stack::read<std::string>(L, 2), lua::Stack::read<haylen::animation2d::SpriteAnimation2D>(L, 3));
    return 0;
}

int SpriteAnimator2DBinding::play(lua_State* L) {
    check(L).play(lua::Stack::read<std::string_view>(L, 2), lua_toboolean(L, 3) != 0);
    show(L);
    return 0;
}

int SpriteAnimator2DBinding::queue(lua_State* L) {
    check(L).queue(lua::Stack::read<std::string_view>(L, 2));
    return 0;
}

int SpriteAnimator2DBinding::clearQueue(lua_State* L) {
    check(L).clearQueue();
    return 0;
}

int SpriteAnimator2DBinding::queuedCount(lua_State* L) {
    lua::Stack::push(L, check(L).getQueuedCount());
    return 1;
}

int SpriteAnimator2DBinding::paused(lua_State* L) {
    lua::Stack::push(L, check(L).isPaused());
    return 1;
}

int SpriteAnimator2DBinding::setPaused(lua_State* L) {
    check(L).setPaused(lua::Stack::read<bool>(L, 3));
    return 0;
}

// Moves the current animation to a time and shows its frame there, without events.
int SpriteAnimator2DBinding::setTime(lua_State* L) {
    check(L).setTime(lua::Stack::read<double>(L, 3));
    show(L);
    return 0;
}

int SpriteAnimator2DBinding::has(lua_State* L) {
    lua::Stack::push(L, check(L).has(lua::Stack::read<std::string_view>(L, 2)));
    return 1;
}

int SpriteAnimator2DBinding::animation(lua_State* L) {
    lua::Userdata::emplace<haylen::animation2d::SpriteAnimation2D>(L, check(L).getAnimation(lua::Stack::read<std::string_view>(L, 2)));
    return 1;
}

int SpriteAnimator2DBinding::update(lua_State* L) {
    const float delta = lua::Stack::read<float>(L, 2);
    {
        const lua::animation::AnimationEvents::UpdateScope scope(L);
        check(L).update(delta);
    }

    show(L);
    return 0;
}

int SpriteAnimator2DBinding::step(lua_State* L) {
    const lua_Integer ticks = lua_isnoneornil(L, 2) ? 1 : luaL_checkinteger(L, 2);
    luaL_argcheck(L, ticks >= 0, 2, "ticks must not be negative");
    {
        const lua::animation::AnimationEvents::UpdateScope scope(L);
        check(L).step(static_cast<std::uint32_t>(ticks));
    }

    show(L);
    return 0;
}

// Returns the box of the frame shown with `box(name)`, placed by the sprite as it flips, turns and scales, or nil.
int SpriteAnimator2DBinding::box(lua_State* L) {
    const haylen::animation2d::SpriteFrame2D* shown = check(L).getShownFrame();
    const std::optional<haylen::math::Rect2D> found = shown != nullptr ? haylen::graphics2d::AtlasRegion2D(*shown).getBox(lua::Stack::read<std::string_view>(L, 2), readSprite(L, *shown)) : std::nullopt;
    if (!found) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, *found);
    return 1;
}

int SpriteAnimator2DBinding::point(lua_State* L) {
    const haylen::animation2d::SpriteFrame2D* shown = check(L).getShownFrame();
    const std::optional<haylen::math::Vec2> found = shown != nullptr ? haylen::graphics2d::AtlasRegion2D(*shown).getPoint(lua::Stack::read<std::string_view>(L, 2), readSprite(L, *shown)) : std::nullopt;
    if (!found) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, found->x);
    lua::Stack::push(L, found->y);
    return 2;
}

int SpriteAnimator2DBinding::sprite(lua_State* L) {
    static_cast<void>(check(L));
    lua::Userdata::pushField(L, 1, "sprite");
    return 1;
}

int SpriteAnimator2DBinding::current(lua_State* L) {
    const std::string& playing = check(L).getCurrent();
    if (playing.empty()) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, playing);
    return 1;
}

int SpriteAnimator2DBinding::frame(lua_State* L) {
    lua::Stack::push(L, check(L).getFrame() + 1);
    return 1;
}

int SpriteAnimator2DBinding::time(lua_State* L) {
    lua::Stack::push(L, check(L).getTime());
    return 1;
}

int SpriteAnimator2DBinding::playing(lua_State* L) {
    lua::Stack::push(L, check(L).isPlaying());
    return 1;
}

int SpriteAnimator2DBinding::finished(lua_State* L) {
    lua::Stack::push(L, check(L).isFinished());
    return 1;
}

// Listens with `on(event, listener[, {owner}])` to `frame`, called with `{name, time, frame}` for every frame the time enters, `event`, called with `{name, time, frame}` for every event of such a frame, and `complete`, called with `{name, time}` once an animation that plays once ends, where `name` is the animation, or the event for `event`. A listener ends with its owner, and without one it takes the default owner, or else the object itself.
int SpriteAnimator2DBinding::on(lua_State* L) {
    using Kind = lua::animation::AnimationEvents::Kind;
    haylen::animation2d::SpriteAnimator2D& animator = check(L);
    static constexpr std::array<Kind, 3> kKinds{Kind::Frame, Kind::Event, Kind::Complete};
    const Kind kind = lua::animation::AnimationEvents::readKind(L, "sprite animator", kKinds);
    const lua::Owners::Listener listener = lua::Owners::readListener(L, 3, 4, 1);
    lua_State* main = lua::Runtime::getMainThread(L);
    haylen::core::Connection connection;

    // clang-format off
    if (kind == Kind::Frame) {
        connection = animator.frameEntered.connect([function = listener.function, main](const haylen::animation2d::SpriteAnimator2D::Moment& moment) {
            lua::animation::AnimationEvents::notify(*function, main, {.name = moment.animation, .time = moment.time, .frame = moment.frame});
        }, {.owner = listener.lifetime});
    } else if (kind == Kind::Event) {
        connection = animator.eventFired.connect([function = listener.function, main](const haylen::animation2d::SpriteAnimator2D::Moment& moment) {
            lua::animation::AnimationEvents::notify(*function, main, {.name = moment.event, .time = moment.time, .frame = moment.frame});
        }, {.owner = listener.lifetime});
    } else {
        connection = animator.completed.connect([function = listener.function, main](const haylen::animation2d::SpriteAnimator2D::Moment& moment) {
            lua::animation::AnimationEvents::notify(*function, main, {.name = moment.animation, .time = moment.time});
        }, {.owner = listener.lifetime});
    }
    // clang-format on

    lua::Owners::pushConnection(L, listener, std::move(connection));
    return 1;
}

std::shared_ptr<haylen::animation::StateGraphPlayer::Target> SpriteAnimator2DBinding::makeTarget(lua_State* L, int object, int) {
    return std::make_shared<haylen::animation2d::SpriteAnimator2D::StateGraphTarget>(lua::Userdata::checkShared<haylen::animation2d::SpriteAnimator2D>(L, object));
}

void SpriteAnimator2DBinding::install(lua_State* L) {
    using Animator = haylen::animation2d::SpriteAnimator2D;
    lua::ClassBuilder<Animator>(L).function("add", &lua::Binding::native<&add>).function("play", &lua::Binding::native<&play>).function("queue", &lua::Binding::native<&queue>).function("clearQueue", &lua::Binding::native<&clearQueue>).property("queuedCount", &lua::Binding::native<&queuedCount>).function("has", &lua::Binding::native<&has>).function("animation", &lua::Binding::native<&animation>).function("update", &lua::Binding::native<&update>).function("step", &lua::Binding::native<&step>).function("box", &lua::Binding::native<&box>).function("point", &lua::Binding::native<&point>).property("sprite", &lua::Binding::native<&sprite>).property("current", &lua::Binding::native<&current>).property("frame", &lua::Binding::native<&frame>).property("time", &lua::Binding::native<&time>, &lua::Binding::native<&setTime>).property("paused", &lua::Binding::native<&paused>, &lua::Binding::native<&setPaused>).property("playing", &lua::Binding::native<&playing>).property("finished", &lua::Binding::native<&finished>).field<&Animator::speed>("speed").nestedField<&Animator::pivot, &haylen::math::Vec2::x>("pivotX").nestedField<&Animator::pivot, &haylen::math::Vec2::y>("pivotY").function("on", &lua::Binding::native<&on>).install();
    lua::RegisteredObjects::add<Animator>(L);
    lua::animation::StateGraphBinding::addTarget(L, lua::Type<Animator>::kName, &makeTarget);
}

} // namespace haylen::lua::animation2d
