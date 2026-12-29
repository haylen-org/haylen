#include "2d/animation/Pose2DBinding.hpp"

#include <format>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include "2d/animation/Skeleton2DBinding.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/SkeletonRenderer2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/2d/TypeConverter2D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/math/Math.hpp"
#include "modules/Animation2DModule.hpp"

namespace haylen::lua::animation2d {

int Pose2DBinding::create(lua_State* L) {
    auto pose = std::make_shared<haylen::animation2d::Pose2D>(lua::Userdata::checkShared<haylen::animation2d::Skeleton2D>(L, 1));
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        const lua::Options fields(L, 2, {kPoseFields});
        std::string skin;
        fields.read("skin", skin);

        if (!skin.empty()) {
            pose->setSkin(skin);
        }

        fields.read("x", pose->position.x);
        fields.read("y", pose->position.y);
        fields.read("rotation", pose->rotation);
        fields.read("scaleX", pose->scale.x);
        fields.read("scaleY", pose->scale.y);
        fields.read("color", pose->color);
        pose->computeWorldTransforms();
    }

    lua::Userdata::emplace<haylen::animation2d::Pose2D>(L, std::move(pose));
    return 1;
}

haylen::graphics2d::SkeletonRenderer2D& Pose2DBinding::getRenderer(lua_State* L) {
    return lua::Runtime::getEngine(L).getService<lua::ScriptPlugin>().getModule<lua::modules::Animation2DModule>().getSkeletonRenderer();
}

haylen::animation2d::Pose2D& Pose2DBinding::check(lua_State* L) {
    return lua::Userdata::check<haylen::animation2d::Pose2D>(L, 1);
}

int Pose2DBinding::skeleton(lua_State* L) {
    Skeleton2DBinding::push(L, std::const_pointer_cast<haylen::animation2d::Skeleton2D>(check(L).getSkeletonPointer()));
    return 1;
}

int Pose2DBinding::getSkin(lua_State* L) {
    lua::Stack::push(L, check(L).getSkin());
    return 1;
}

int Pose2DBinding::setSkin(lua_State* L) {
    check(L).setSkin(lua::Stack::read<std::string_view>(L, 3));
    return 0;
}

int Pose2DBinding::setAttachment(lua_State* L) {
    check(L).setAttachment(lua::Stack::read<std::string_view>(L, 2), lua_isnoneornil(L, 3) ? std::string_view() : lua::Stack::read<std::string_view>(L, 3));
    return 0;
}

// Returns the value of a target of a track of a plugin with `channel(track, target)`, as a `Vec4`.
int Pose2DBinding::channel(lua_State* L) {
    lua::Stack::push(L, check(L).getChannel(lua::Stack::read<std::string_view>(L, 2), lua::Stack::read<std::string_view>(L, 3)));
    return 1;
}

int Pose2DBinding::setChannelRest(lua_State* L) {
    check(L).setChannelRest(lua::Stack::read<std::string_view>(L, 2), lua::Stack::read<std::string_view>(L, 3), lua::Stack::read<haylen::math::Vec4>(L, 4));
    return 0;
}

// Describes a bone with its length in the skeleton, its local pose and its place, rotation and scale in the world, as of the last world transforms.
int Pose2DBinding::bone(lua_State* L) {
    const haylen::animation2d::Pose2D& pose = check(L);
    const std::string_view name = lua::Stack::read<std::string_view>(L, 2);
    const std::optional<std::size_t> found = pose.findBone(name);
    if (!found) {
        throw std::runtime_error(std::format("The skeleton has no bone \"{}\".", name));
    }

    const haylen::math::Transform2D& world = pose.getBoneWorld(*found);
    const haylen::animation2d::Pose2D::BonePose& local = pose.getBonePose(*found);
    lua_createtable(L, 0, 10);
    const std::array<std::pair<const char*, float>, 10> fields{{
        {"length", pose.getSkeleton().getBones()[*found].length},
        {"x", local.position.x},
        {"y", local.position.y},
        {"rotation", local.rotation},
        {"scaleX", local.scale.x},
        {"scaleY", local.scale.y},
        {"worldX", world.tx},
        {"worldY", world.ty},
        {"worldRotation", math::Math::atan2(world.b, world.a)},
        {"worldScaleX", haylen::math::Vec2{world.a, world.b}.getLength()},
    }};

    for (const auto& [key, value] : fields) {
        lua::Stack::push(L, value);
        lua_setfield(L, -2, key);
    }

    return 1;
}

int Pose2DBinding::setIkTarget(lua_State* L) {
    check(L).setIkTarget(lua::Stack::read<std::string_view>(L, 2), {lua::Stack::read<float>(L, 3), lua::Stack::read<float>(L, 4)});
    return 0;
}

int Pose2DBinding::clearIkTarget(lua_State* L) {
    check(L).clearIkTarget(lua::Stack::read<std::string_view>(L, 2));
    return 0;
}

int Pose2DBinding::setIkMix(lua_State* L) {
    check(L).setIkMix(lua::Stack::read<std::string_view>(L, 2), lua::Stack::read<float>(L, 3));
    return 0;
}

int Pose2DBinding::setRest(lua_State* L) {
    check(L).setRest();
    return 0;
}

int Pose2DBinding::computeWorldTransforms(lua_State* L) {
    check(L).computeWorldTransforms();
    return 0;
}

int Pose2DBinding::point(lua_State* L) {
    const std::optional<haylen::math::Vec2> found = check(L).getPoint(lua::Stack::read<std::string_view>(L, 2));
    if (!found) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, found->x);
    lua::Stack::push(L, found->y);
    return 2;
}

int Pose2DBinding::bounds(lua_State* L) {
    lua::Stack::push(L, getRenderer(L).getBounds(check(L)));
    return 1;
}

int Pose2DBinding::draw(lua_State* L) {
    haylen::graphics2d::Renderer2D& renderer = lua::Runtime::getEngine(L).getService<haylen::graphics2d::Renderer2D>();
    getRenderer(L).draw(renderer, check(L), lua::TypeConverter2D::readDrawOrder(L, 2));
    return 0;
}

void Pose2DBinding::install(lua_State* L) {
    using Pose = haylen::animation2d::Pose2D;
    lua::ClassBuilder<Pose>(L).nestedField<&Pose::position, &haylen::math::Vec2::x>("x").nestedField<&Pose::position, &haylen::math::Vec2::y>("y").field<&Pose::rotation>("rotation").nestedField<&Pose::scale, &haylen::math::Vec2::x>("scaleX").nestedField<&Pose::scale, &haylen::math::Vec2::y>("scaleY").field<&Pose::color>("color").property("skin", &lua::Binding::native<&getSkin>, &lua::Binding::native<&setSkin>).property("skeleton", &lua::Binding::native<&skeleton>).function("setAttachment", &lua::Binding::native<&setAttachment>).function("bone", &lua::Binding::native<&bone>).function("setIkTarget", &lua::Binding::native<&setIkTarget>).function("clearIkTarget", &lua::Binding::native<&clearIkTarget>).function("setIkMix", &lua::Binding::native<&setIkMix>).function("setRest", &lua::Binding::native<&setRest>).function("computeWorldTransforms", &lua::Binding::native<&computeWorldTransforms>).function("point", &lua::Binding::native<&point>).function("channel", &lua::Binding::native<&channel>).function("setChannelRest", &lua::Binding::native<&setChannelRest>).function("bounds", &lua::Binding::native<&bounds>).function("draw", &lua::Binding::native<&draw>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<Pose>>).install();
}

} // namespace haylen::lua::animation2d
