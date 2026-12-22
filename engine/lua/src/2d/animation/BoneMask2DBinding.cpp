#include "2d/animation/BoneMask2DBinding.hpp"

#include <memory>
#include <string_view>

#include "2d/animation/Skeleton2DBinding.hpp"
#include "animation/BoneWeights.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::animation2d {

int BoneMask2DBinding::create(lua_State* L) {
    const std::shared_ptr<haylen::animation2d::Skeleton2D>& skeleton = lua::Userdata::checkShared<haylen::animation2d::Skeleton2D>(L, 1);
    lua::Userdata::emplace<haylen::animation2d::BoneMask2D>(L, haylen::animation2d::BoneMask2D(skeleton, lua::animation::BoneWeights::read(L, 2)));
    return 1;
}

int BoneMask2DBinding::skeleton(lua_State* L) {
    const haylen::animation2d::BoneMask2D& mask = lua::Userdata::check<haylen::animation2d::BoneMask2D>(L, 1);
    Skeleton2DBinding::push(L, std::const_pointer_cast<haylen::animation2d::Skeleton2D>(mask.getSkeleton()));
    return 1;
}

int BoneMask2DBinding::weight(lua_State* L) {
    const haylen::animation2d::BoneMask2D& mask = lua::Userdata::check<haylen::animation2d::BoneMask2D>(L, 1);
    lua::Stack::push(L, mask.getWeight(lua::Stack::read<std::string_view>(L, 2)));
    return 1;
}

void BoneMask2DBinding::install(lua_State* L) {
    lua::ClassBuilder<haylen::animation2d::BoneMask2D>(L).property("skeleton", &lua::Binding::native<&skeleton>).function("weight", &lua::Binding::native<&weight>).install();
}

} // namespace haylen::lua::animation2d
