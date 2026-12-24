#include "2d/animation/ScriptedModifierKind2D.hpp"

#include <exception>
#include <utility>

#include "2d/animation/ModifierPose2DBinding.hpp"
#include "2d/animation/ScriptedModifier2D.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::animation2d {

// One pose that the kind lends its functions serves every modifier, since a function of one modifier never runs inside another.
ScriptedModifierKind2D::ScriptedModifierKind2D(lua_State* L, std::string kindName, std::shared_ptr<lua::Owners::Function> factory) : tables(L, std::move(kindName), std::move(factory)) {
    lent = &lua::Userdata::emplace<ScriptedModifierPose2D>(L);
    poseValue = lua::Reference(L, -1);
    lua_pop(L, 1);
}

std::shared_ptr<haylen::animation2d::SkeletonModifier2D> ScriptedModifierKind2D::make(const haylen::core::JsonReader& description) {
    const lua_Integer table = tables.make(description);
    return std::make_shared<ScriptedModifier2D>(weak_from_this(), table);
}

// The pose leaves the script as the call ends, also when the call fails, so a pose that the script keeps refuses every use.
void ScriptedModifierKind2D::apply(lua_Integer modifier, const haylen::animation2d::SkeletonModifier2D& owner, haylen::animation2d::ModifierPose2D& pose) {
    lent->pose = &pose;
    lent->modifier = &owner;
    try {
        tables.apply(modifier, poseValue);
    } catch (const std::exception&) {
        *lent = {};
        throw;
    }

    *lent = {};
}

} // namespace haylen::lua::animation2d
