#include "3d/particles/MeshShape3DBinding.hpp"

#include <optional>

#include "3d/animation/Skeleton3DBinding.hpp"
#include "3d/animation/Skin3DBinding.hpp"
#include "3d/graphics/MeshData3DBinding.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::particles3d {

using haylen::particles3d::MeshShape3D;

int MeshShape3DBinding::newMeshShape(lua_State* L) {
    const haylen::graphics3d::MeshData3D& mesh = lua::Userdata::check<haylen::graphics3d::MeshData3D>(L, 1);
    MeshShape3D::Options options;
    std::shared_ptr<haylen::animation3d::SkinWeights3D> weights;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kFields})) {
        fields->read("volumeSegments", options.volumeSegments);
        fields->read("edgeAngle", options.edgeAngle);
        fields->read("skinWeights", weights);
    }

    lua::Userdata::emplace<MeshShape3D>(L, std::make_shared<MeshShape3D>(mesh, options, weights.get()));
    return 1;
}

int MeshShape3DBinding::setPose(lua_State* L) {
    MeshShape3D& shape = lua::Userdata::check<MeshShape3D>(L, 1);
    shape.setPose(lua::Userdata::check<haylen::animation3d::Skin3D>(L, 2), lua::Userdata::check<lua::animation3d::ScriptedPose3D>(L, 3).pose);
    return 0;
}

void MeshShape3DBinding::install(lua_State* L) {
    // clang-format off
    lua::ClassBuilder<MeshShape3D>(L)
        .function("setPose", &lua::Binding::native<&setPose>)
        .property("skinned", &lua::Binding::method<&MeshShape3D::isSkinned>)
        .property("hasVolume", &lua::Binding::method<&MeshShape3D::hasVolume>)
        .property("hasEdges", &lua::Binding::method<&MeshShape3D::hasEdges>)
        .property("reach", &lua::Binding::method<&MeshShape3D::getReach>)
        .install();
    // clang-format on
}

} // namespace haylen::lua::particles3d
