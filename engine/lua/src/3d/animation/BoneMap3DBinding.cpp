#include "3d/animation/BoneMap3DBinding.hpp"

#include <lua.hpp>

#include <format>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "3d/animation/Skeleton3DBinding.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::animation3d {

using haylen::animation3d::BoneMap3D;
using haylen::animation3d::Humanoid3D;

const BoneMap3D& BoneMap3DBinding::check(lua_State* L, int index) {
    return *lua::Userdata::checkShared<BoneMap3D>(L, index);
}

int BoneMap3DBinding::create(lua_State* L) {
    std::shared_ptr<const haylen::animation3d::Skeleton3D> skeleton = Skeleton3DBinding::checkSkeleton(L, 1);
    if (lua_isnoneornil(L, 2)) {
        lua::Userdata::emplace<BoneMap3D>(L, std::make_shared<BoneMap3D>(BoneMap3D::byStandardNames(std::move(skeleton))));
        return 1;
    }

    luaL_checktype(L, 2, LUA_TTABLE);
    std::vector<BoneMap3D::Entry> entries;
    lua_pushnil(L);
    while (lua_next(L, 2) != 0) {
        if (lua_type(L, -2) != LUA_TSTRING || lua_type(L, -1) != LUA_TSTRING) {
            throw std::invalid_argument("The bones of a bone map pair the name of a bone of the profile, such as \"leftHand\", with the name of a bone of the skeleton.");
        }

        const std::string_view name = lua::Stack::read<std::string_view>(L, -2);
        const std::optional<Humanoid3D::Bone> humanoid = core::EnumNames<Humanoid3D::Bone>::fromName(name);
        if (!humanoid) {
            throw std::invalid_argument(std::format("The bones of a bone map name \"{}\", which is not a bone of the humanoid profile.", name));
        }

        entries.push_back({.humanoid = *humanoid, .bone = lua::Stack::read<std::string>(L, -1)});
        lua_pop(L, 1);
    }

    lua::Userdata::emplace<BoneMap3D>(L, std::make_shared<BoneMap3D>(std::move(skeleton), entries));
    return 1;
}

int BoneMap3DBinding::skeleton(lua_State* L) {
    Skeleton3DBinding::push(L, lua::Userdata::checkShared<BoneMap3D>(L, 1)->getSkeletonPointer());
    return 1;
}

int BoneMap3DBinding::bones(lua_State* L) {
    const BoneMap3D& map = check(L, 1);
    lua_createtable(L, 0, static_cast<int>(map.getEntries().size()));
    for (const BoneMap3D::Entry& entry : map.getEntries()) {
        lua::Stack::push(L, entry.bone);
        lua_setfield(L, -2, std::string(core::EnumNames<Humanoid3D::Bone>::name(entry.humanoid)).c_str());
    }

    return 1;
}

void BoneMap3DBinding::pushHumanoidBones(lua_State* L) {
    using Names = core::EnumNames<Humanoid3D::Bone>;
    lua_createtable(L, static_cast<int>(Humanoid3D::kBoneCount), 0);
    lua_Integer place = 1;
    for (const Humanoid3D::Bone humanoid : Names::values()) {
        lua_createtable(L, 0, 3);
        lua::Stack::push(L, Names::name(humanoid));
        lua_setfield(L, -2, "name");
        const std::optional<Humanoid3D::Bone> parent = Humanoid3D::getParent(humanoid);
        if (parent) {
            lua::Stack::push(L, Names::name(*parent));
            lua_setfield(L, -2, "parent");
        }

        lua_pushboolean(L, Humanoid3D::isRequired(humanoid) ? 1 : 0);
        lua_setfield(L, -2, "required");
        lua_rawseti(L, -2, place);
        ++place;
    }
}

void BoneMap3DBinding::install(lua_State* L) {
    lua::ClassBuilder<BoneMap3D>(L).property("skeleton", &lua::Binding::native<&skeleton>).property("bones", &lua::Binding::native<&bones>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<BoneMap3D>>).install();
}

} // namespace haylen::lua::animation3d
