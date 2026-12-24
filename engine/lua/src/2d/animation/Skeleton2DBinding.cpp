#include "2d/animation/Skeleton2DBinding.hpp"

#include <format>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/2d/animation/Clip2D.hpp"
#include "haylen/lua/2d/TypeConverter2D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/JsonConverter.hpp"
#include "haylen/lua/RegisteredObjects.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::animation2d {

void Skeleton2DBinding::push(lua_State* L, std::shared_ptr<haylen::animation2d::Skeleton2D> skeleton) {
    lua::Userdata::emplace<haylen::animation2d::Skeleton2D>(L, std::move(skeleton));
}

int Skeleton2DBinding::create(lua_State* L) {
    const haylen::core::Json description = lua::JsonConverter::read(L, 1);
    const std::shared_ptr<haylen::animation2d::SpriteAtlas2D>& atlas = lua::Userdata::checkShared<haylen::animation2d::SpriteAtlas2D>(L, 2);
    push(L, std::make_shared<haylen::animation2d::Skeleton2D>(haylen::animation2d::Skeleton2D::parse(description, "animation2d.newSkeleton", atlas)));
    return 1;
}

int Skeleton2DBinding::bones(lua_State* L) {
    pushNames(L, lua::Userdata::check<haylen::animation2d::Skeleton2D>(L, 1).getBones());
    return 1;
}

int Skeleton2DBinding::slots(lua_State* L) {
    pushNames(L, lua::Userdata::check<haylen::animation2d::Skeleton2D>(L, 1).getSlots());
    return 1;
}

int Skeleton2DBinding::skins(lua_State* L) {
    pushNames(L, lua::Userdata::check<haylen::animation2d::Skeleton2D>(L, 1).getSkins());
    return 1;
}

int Skeleton2DBinding::clips(lua_State* L) {
    pushNames(L, lua::Userdata::check<haylen::animation2d::Skeleton2D>(L, 1).getClips());
    return 1;
}

int Skeleton2DBinding::events(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::animation2d::Skeleton2D>(L, 1).getEvents());
    return 1;
}

int Skeleton2DBinding::duration(lua_State* L) {
    const std::string_view name = lua::Stack::read<std::string_view>(L, 2);
    const haylen::animation2d::Clip2D* clip = lua::Userdata::check<haylen::animation2d::Skeleton2D>(L, 1).findClip(name);
    if (clip == nullptr) {
        throw std::runtime_error(std::format("The skeleton has no clip \"{}\".", name));
    }

    lua::Stack::push(L, clip->duration);
    return 1;
}

void Skeleton2DBinding::install(lua_State* L) {
    lua::RegisteredObjects::add<haylen::animation2d::Skeleton2D>(L);
    lua::ClassBuilder<haylen::animation2d::Skeleton2D>(L).property("bones", &lua::Binding::native<&bones>).property("slots", &lua::Binding::native<&slots>).property("skins", &lua::Binding::native<&skins>).property("clips", &lua::Binding::native<&clips>).property("events", &lua::Binding::native<&events>).function("duration", &lua::Binding::native<&duration>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<haylen::animation2d::Skeleton2D>>).install();
}

} // namespace haylen::lua::animation2d
