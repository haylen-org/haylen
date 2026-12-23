#include "3d/particles/HeightField3DBinding.hpp"

#include <optional>

#include "3d/physics/CollisionShape3DBinding.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::particles3d {

using haylen::particles3d::HeightField3D;

int HeightField3DBinding::newHeightField(lua_State* L) {
    lua::Userdata::emplace<HeightField3D>(L, std::make_shared<HeightField3D>(lua::physics3d::CollisionShape3DBinding::readHeightField(L, {})));
    return 1;
}

int HeightField3DBinding::ground(lua_State* L) {
    const HeightField3D& field = lua::Userdata::check<HeightField3D>(L, 1);
    const std::optional<HeightField3D::Ground> found = field.findGround({lua::Stack::read<float>(L, 2), 0.0F, lua::Stack::read<float>(L, 3)});
    if (!found) {
        return 0;
    }

    lua::Stack::push(L, found->height);
    lua::Stack::push(L, found->normal);
    return 2;
}

void HeightField3DBinding::install(lua_State* L) {
    lua::ClassBuilder<HeightField3D>(L).accessor<&HeightField3D::getOffset, &HeightField3D::setOffset>("offset").function("ground", &lua::Binding::native<&ground>).install();
}

} // namespace haylen::lua::particles3d
