#include "2d/animation/AnimatedBatch2DBinding.hpp"

#include <format>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "2d/graphics/SpriteBatch2DBinding.hpp"
#include "animation/StateGraphBinding.hpp"
#include "core/FloatBufferBinding.hpp"
#include "haylen/2d/animation/Animation2DPlugin.hpp"
#include "haylen/2d/animation/BatchAnimator2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/lua/2d/TypeConverter2D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/RegisteredObjects.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::animation2d {

haylen::graphics2d::AnimatedBatch2D& AnimatedBatch2DBinding::check(lua_State* L) {
    return lua::Userdata::check<haylen::graphics2d::AnimatedBatch2D>(L, 1);
}

std::size_t AnimatedBatch2DBinding::checkIndex(lua_State* L, int index, const haylen::graphics2d::AnimatedBatch2D& batch) {
    const lua_Integer value = luaL_checkinteger(L, index);
    luaL_argcheck(L, value >= 1 && static_cast<std::size_t>(value) <= batch.size(), index, "sprite index out of range");
    return static_cast<std::size_t>(value - 1);
}

int AnimatedBatch2DBinding::create(lua_State* L) {
    auto batch = std::make_shared<haylen::graphics2d::AnimatedBatch2D>(lua::Stack::read<haylen::graphics::Texture>(L, 1));
    luaL_checktype(L, 2, LUA_TTABLE);
    lua_pushnil(L);
    while (lua_next(L, 2) != 0) {
        batch->addAnimation(lua::Stack::read<std::string>(L, -2), lua::Stack::read<haylen::animation2d::SpriteAnimation2D>(L, -1));
        lua_pop(L, 1);
    }

    lua::Runtime::getEngine(L).getService<haylen::animation2d::Animation2DPlugin>().track(std::shared_ptr<haylen::animation2d::BatchAnimator2D>(batch, &batch->getAnimator()));
    lua::Userdata::emplace<haylen::graphics2d::AnimatedBatch2D>(L, std::move(batch));
    return 1;
}

void AnimatedBatch2DBinding::readAnimation(lua_State* L, int table, Animation& animation) {
    const lua::Options fields = lua::Options::unchecked(L, table);
    fields.read("animation", animation.name);
    fields.read("speed", animation.speed);
    fields.read("scaleX", animation.scale.x);
    fields.read("scaleY", animation.scale.y);
    if (lua_getfield(L, table, "partColors") != LUA_TNIL) {
        animation.partColors = lua::Stack::read<haylen::graphics2d::PartColors2D>(L, -1);
    }

    lua_pop(L, 1);
}

void AnimatedBatch2DBinding::applyAnimation(haylen::graphics2d::AnimatedBatch2D& batch, std::size_t index, const Animation& animation) {
    batch.getAnimator().play(index, animation.name);
    batch.getAnimator().setSpeed(index, animation.speed);
    batch.setScale(index, animation.scale);
    if (animation.partColors) {
        batch.setPartColors(index, *animation.partColors);
    }
}

// A sprite starts with the animation its table names, or with the first animation of the batch by name. The whole table is read first, so a table that fails adds no sprite.
int AnimatedBatch2DBinding::add(lua_State* L) {
    haylen::graphics2d::AnimatedBatch2D& batch = check(L);
    const haylen::graphics2d::SpriteInstance2D sprite = lua::TypeConverter2D::readSpriteInstance(L, 2, batch.getTexture(), {}, {kAnimationFields});
    Animation animation;
    readAnimation(L, 2, animation);
    if (animation.name.empty()) {
        const std::vector<std::string> names = batch.getAnimator().getAnimationNames();
        if (names.empty()) {
            throw std::runtime_error("The animated batch has no animation to play.");
        }

        animation.name = names.front();
    }

    const std::size_t index = batch.add(sprite, animation.name);
    applyAnimation(batch, index, animation);
    lua::Stack::push(L, index + 1);
    return 1;
}

int AnimatedBatch2DBinding::set(lua_State* L) {
    haylen::graphics2d::AnimatedBatch2D& batch = check(L);
    const std::size_t index = checkIndex(L, 2, batch);
    const haylen::graphics2d::SpriteInstance2D sprite = lua::TypeConverter2D::readSpriteInstance(L, 3, batch.getTexture(), batch.get(index), {kAnimationFields});
    const haylen::animation2d::BatchAnimator2D& animator = batch.getAnimator();
    Animation animation{.name = animator.getAnimation(index), .speed = animator.getSpeed(index), .scale = batch.getScale(index)};
    readAnimation(L, 3, animation);
    applyAnimation(batch, index, animation);
    batch.set(index, sprite);
    return 0;
}

int AnimatedBatch2DBinding::get(lua_State* L) {
    const haylen::graphics2d::AnimatedBatch2D& batch = check(L);
    const std::size_t index = checkIndex(L, 2, batch);
    lua::graphics2d::SpriteBatch2DBinding::pushSpriteInstance(L, batch.get(index), batch.getPartColors(index), batch.getData(index));
    const haylen::animation2d::BatchAnimator2D& animator = batch.getAnimator();
    lua::Stack::push(L, animator.getAnimation(index));
    lua_setfield(L, -2, "animation");
    lua::Stack::push(L, animator.getSpeed(index));
    lua_setfield(L, -2, "speed");
    lua::Stack::push(L, batch.getScale(index).x);
    lua_setfield(L, -2, "scaleX");
    lua::Stack::push(L, batch.getScale(index).y);
    lua_setfield(L, -2, "scaleY");
    lua::Stack::push(L, animator.getFrame(index) + 1);
    lua_setfield(L, -2, "frame");
    lua::Stack::push(L, animator.getTime(index));
    lua_setfield(L, -2, "time");
    return 1;
}

int AnimatedBatch2DBinding::play(lua_State* L) {
    haylen::graphics2d::AnimatedBatch2D& batch = check(L);
    batch.getAnimator().play(checkIndex(L, 2, batch), lua::Stack::read<std::string_view>(L, 3), lua_toboolean(L, 4) != 0);
    return 0;
}

// Moves a sprite to a time of its animation with `batch:seek(index, time)` and shows its frame there.
int AnimatedBatch2DBinding::seek(lua_State* L) {
    haylen::graphics2d::AnimatedBatch2D& batch = check(L);
    batch.getAnimator().seek(checkIndex(L, 2, batch), lua::Stack::read<double>(L, 3));
    return 0;
}

int AnimatedBatch2DBinding::animationOf(lua_State* L) {
    const haylen::graphics2d::AnimatedBatch2D& batch = check(L);
    lua::Stack::push(L, batch.getAnimator().getAnimation(checkIndex(L, 2, batch)));
    return 1;
}

int AnimatedBatch2DBinding::frameOf(lua_State* L) {
    const haylen::graphics2d::AnimatedBatch2D& batch = check(L);
    lua::Stack::push(L, batch.getAnimator().getFrame(checkIndex(L, 2, batch)) + 1);
    return 1;
}

int AnimatedBatch2DBinding::remove(lua_State* L) {
    haylen::graphics2d::AnimatedBatch2D& batch = check(L);
    batch.remove(lua::graphics2d::SpriteBatch2DBinding::readRemoved(L, 2, batch.size()));
    return 0;
}

int AnimatedBatch2DBinding::clear(lua_State* L) {
    check(L).clear();
    return 0;
}

int AnimatedBatch2DBinding::reserve(lua_State* L) {
    check(L).reserve(lua::Stack::read<std::size_t>(L, 2));
    return 0;
}

int AnimatedBatch2DBinding::size(lua_State* L) {
    lua::Stack::push(L, check(L).size());
    return 1;
}

int AnimatedBatch2DBinding::animationNames(lua_State* L) {
    lua::Stack::push(L, check(L).getAnimator().getAnimationNames());
    return 1;
}

int AnimatedBatch2DBinding::addAnimation(lua_State* L) {
    check(L).addAnimation(lua::Stack::read<std::string>(L, 2), lua::Stack::read<haylen::animation2d::SpriteAnimation2D>(L, 3));
    return 0;
}

int AnimatedBatch2DBinding::writeFields(lua_State* L) {
    haylen::graphics2d::AnimatedBatch2D& batch = check(L);
    const haylen::core::FloatBuffer& buffer = lua::Userdata::check<haylen::core::FloatBuffer>(L, 2);
    const lua_Integer first = luaL_optinteger(L, 4, 1);
    luaL_argcheck(L, first >= 1, 4, "sprites are numbered from one");
    batch.writeFields(buffer.getValues(), lua::graphics2d::SpriteBatch2DBinding::readLayout(L, 3), static_cast<std::size_t>(first - 1));
    return 0;
}

int AnimatedBatch2DBinding::readFields(lua_State* L) {
    const haylen::graphics2d::AnimatedBatch2D& batch = check(L);
    haylen::core::FloatBuffer& buffer = lua::Userdata::check<haylen::core::FloatBuffer>(L, 2);
    const lua_Integer first = luaL_optinteger(L, 4, 1);
    luaL_argcheck(L, first >= 1, 4, "sprites are numbered from one");
    batch.readFields(buffer.getValues(), lua::graphics2d::SpriteBatch2DBinding::readLayout(L, 3), static_cast<std::size_t>(first - 1));
    return 0;
}

// The complete listeners of the batch run in the state of the call that advances it.
template <typename Advance> void AnimatedBatch2DBinding::advance(lua_State* L, Advance&& body) {
    haylen::graphics2d::AnimatedBatch2D& batch = check(L);
    lua_State* previous = advancing;
    advancing = L;
    struct Restore {
        lua_State* previous;
        ~Restore() {
            advancing = previous;
        }
    } restore{previous};
    body(batch, lua::Runtime::getEngine(L).getJobs());
}

int AnimatedBatch2DBinding::update(lua_State* L) {
    const float delta = lua::Stack::read<float>(L, 2);
    advance(L, [delta](haylen::graphics2d::AnimatedBatch2D& batch, haylen::core::JobSystem& jobs) { batch.getAnimator().update(delta, &jobs); });
    return 0;
}

int AnimatedBatch2DBinding::step(lua_State* L) {
    const lua_Integer ticks = lua_isnoneornil(L, 2) ? 1 : luaL_checkinteger(L, 2);
    luaL_argcheck(L, ticks >= 0, 2, "ticks must not be negative");
    advance(L, [ticks](haylen::graphics2d::AnimatedBatch2D& batch, haylen::core::JobSystem& jobs) { batch.getAnimator().step(static_cast<std::uint32_t>(ticks), &jobs); });
    return 0;
}

int AnimatedBatch2DBinding::finished(lua_State* L) {
    const std::span<const std::size_t> ended = check(L).getAnimator().getFinished();
    lua_createtable(L, static_cast<int>(ended.size()), 0);
    for (std::size_t place = 0; place < ended.size(); ++place) {
        lua_pushinteger(L, static_cast<lua_Integer>(ended[place] + 1));
        lua_rawseti(L, -2, static_cast<lua_Integer>(place + 1));
    }

    return 1;
}

int AnimatedBatch2DBinding::draw(lua_State* L) {
    check(L).draw(lua::Runtime::getEngine(L).getService<haylen::graphics2d::Renderer2D>(), lua::TypeConverter2D::readDrawOrder(L, 2));
    return 0;
}

int AnimatedBatch2DBinding::texture(lua_State* L) {
    lua::Stack::push(L, check(L).getTexture());
    return 1;
}

// A batch that ends sprites while Lua advances it calls the listener on that call, so an error reaches its caller, and otherwise the main thread reports the error.
void AnimatedBatch2DBinding::notifyEnded(const lua::Owners::Function& function, lua_State* main, std::span<const std::size_t> ended) {
    if (advancing != nullptr) {
        callEnded(function, advancing, ended, false);
        return;
    }

    lua::Runtime::runReporting(main, [&] { callEnded(function, main, ended, true); });
}

void AnimatedBatch2DBinding::callEnded(const lua::Owners::Function& function, lua_State* state, std::span<const std::size_t> ended, bool reported) {
    if (!function.push(state)) {
        return;
    }

    lua_createtable(state, static_cast<int>(ended.size()), 0);
    for (std::size_t place = 0; place < ended.size(); ++place) {
        lua_pushinteger(state, static_cast<lua_Integer>(ended[place] + 1));
        lua_rawseti(state, -2, static_cast<lua_Integer>(place + 1));
    }

    if (reported) {
        lua::Runtime::protectedCall(state, 1, 0);
        return;
    }

    lua_call(state, 1, 0);
}

// Listens with `on('complete', function, {owner = owner})`, called with the list of the sprites whose one-shot animation ended in an update. A listener ends with its owner, and without one it takes the default owner, or else the batch itself.
int AnimatedBatch2DBinding::on(lua_State* L) {
    haylen::graphics2d::AnimatedBatch2D& batch = check(L);
    const std::string_view name = lua::Stack::read<std::string_view>(L, 2);
    if (!haylen::core::EnumNames<Event>::fromName(name)) {
        throw std::runtime_error(std::format("The animated batch has no event \"{}\". Its only event is \"complete\".", name));
    }

    const lua::Owners::Listener listener = lua::Owners::readListener(L, 3, 4, 1);
    lua_State* main = lua::Runtime::getMainThread(L);

    // clang-format off
    haylen::core::Connection connection = batch.getAnimator().completed.connect([function = listener.function, main](std::span<const std::size_t> ended) {
        notifyEnded(*function, main, ended);
    }, {.owner = listener.lifetime});
    // clang-format on
    lua::Owners::pushConnection(L, listener, std::move(connection));
    return 1;
}

// Plays a state graph on the sprite of the batch that `{sprite = index}` names. The target keeps the batch alive through its animator, which the batch holds.
std::shared_ptr<haylen::animation::StateGraphPlayer::Target> AnimatedBatch2DBinding::makeTarget(lua_State* L, int object, int options) {
    const std::shared_ptr<haylen::graphics2d::AnimatedBatch2D>& batch = lua::Userdata::checkShared<haylen::graphics2d::AnimatedBatch2D>(L, object);
    lua_Integer sprite = 0;
    if (!lua_isnoneornil(L, options)) {
        luaL_checktype(L, options, LUA_TTABLE);
        const lua::Options fields(L, options, {kTargetFields});
        fields.read("sprite", sprite);
    }

    if (sprite < 1 || static_cast<std::size_t>(sprite) > batch->size()) {
        throw std::invalid_argument("A state graph player of an animated batch needs the number of one of its sprites in \"sprite\".");
    }

    std::shared_ptr<haylen::animation2d::BatchAnimator2D> animator(batch, &batch->getAnimator());
    return std::make_shared<haylen::animation2d::BatchAnimator2D::StateGraphTarget>(std::move(animator), static_cast<std::size_t>(sprite - 1));
}

void AnimatedBatch2DBinding::install(lua_State* L) {
    lua::ClassBuilder<haylen::graphics2d::AnimatedBatch2D>(L).function("add", &lua::Binding::native<&add>).function("set", &lua::Binding::native<&set>).function("get", &lua::Binding::native<&get>).function("play", &lua::Binding::native<&play>).function("seek", &lua::Binding::native<&seek>).function("animation", &lua::Binding::native<&animationOf>).function("frame", &lua::Binding::native<&frameOf>).function("remove", &lua::Binding::native<&remove>).function("clear", &lua::Binding::native<&clear>).function("reserve", &lua::Binding::native<&reserve>).function("animationNames", &lua::Binding::native<&animationNames>).function("addAnimation", &lua::Binding::native<&addAnimation>).function("writeFields", &lua::Binding::native<&writeFields>).function("readFields", &lua::Binding::native<&readFields>).function("update", &lua::Binding::native<&update>).function("step", &lua::Binding::native<&step>).function("draw", &lua::Binding::native<&draw>).function("on", &lua::Binding::native<&on>).property("size", &lua::Binding::native<&size>).property("finished", &lua::Binding::native<&finished>).property("texture", &lua::Binding::native<&texture>).install();
    lua::RegisteredObjects::add<haylen::graphics2d::AnimatedBatch2D>(L);
    lua::animation::StateGraphBinding::addTarget(L, lua::Type<haylen::graphics2d::AnimatedBatch2D>::kName, &makeTarget);
}

} // namespace haylen::lua::animation2d
