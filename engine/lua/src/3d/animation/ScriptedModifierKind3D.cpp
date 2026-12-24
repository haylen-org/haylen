#include "3d/animation/ScriptedModifierKind3D.hpp"

#include <exception>
#include <utility>

#include "3d/animation/ModifierPose3DBinding.hpp"
#include "3d/animation/ScriptedModifier3D.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::animation3d {

// One pose that the kind lends its functions serves every modifier, since a function of one modifier never runs inside another.
ScriptedModifierKind3D::ScriptedModifierKind3D(lua_State* L, std::string kindName, std::shared_ptr<lua::Owners::Function> factory) : tables(L, std::move(kindName), std::move(factory)) {
    lent = &lua::Userdata::emplace<ScriptedModifierPose3D>(L);
    poseValue = lua::Reference(L, -1);
    lua_pop(L, 1);
}

std::shared_ptr<haylen::animation3d::SkeletonModifier3D> ScriptedModifierKind3D::make(const haylen::core::JsonReader& description) {
    const lua_Integer table = tables.make(description);
    return std::make_shared<ScriptedModifier3D>(weak_from_this(), table);
}

// The pose leaves the script as the call ends, also when the call fails, so a pose that the script keeps refuses every use.
void ScriptedModifierKind3D::apply(lua_Integer modifier, const haylen::animation3d::SkeletonModifier3D& owner, haylen::animation3d::ModifierPose3D& pose) {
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

} // namespace haylen::lua::animation3d
