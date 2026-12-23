#include "3d/procedural/MeshBooleans3DBinding.hpp"

#include <cstdint>
#include <optional>
#include <stdexcept>
#include <utility>

#include "3d/graphics/MeshData3DBinding.hpp"
#include "3d/procedural/Procedural3DBinding.hpp"
#include "haylen/3d/procedural/Booleans3DClient.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/AsyncJob.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/lua/ValueCheck.hpp"

namespace haylen::lua::procedural3d {

using haylen::graphics3d::MeshBooleans3D;
using haylen::graphics3d::MeshData3D;
using haylen::procedural3d::Boolean3DClient;
using haylen::procedural3d::Booleans3DClient;

MeshBooleans3D::Options MeshBooleans3DBinding::readOptions(lua_State* L, int index, std::span<const std::string_view> extra) {
    MeshBooleans3D::Options options;
    const std::optional<lua::Options> fields = lua::Options::find(L, index, {kFields, extra});
    if (!fields) {
        return options;
    }

    fields->read("operation", options.operation);
    fields->read("transform", options.transform);
    if (fields->push("material")) {
        const auto material = lua::ValueCheck::inField("material", [L] { return lua::Stack::read<std::uint32_t>(L, -1); });
        lua_pop(L, 1);
        if (material == 0) {
            throw std::invalid_argument("The option \"material\" counts the material slots of the mesh from 1.");
        }

        options.material = material - 1;
    }

    return options;
}

Boolean3DClient MeshBooleans3DBinding::findBoolean(lua_State* L) {
    return lua::Runtime::getEngine(L).getClient<Booleans3DClient>().getLatest();
}

std::shared_ptr<MeshData3D> MeshBooleans3DBinding::run(const MeshData3D& first, const MeshData3D& second, const MeshBooleans3D::Options& options, Boolean3DClient boolean) {
    MeshData3D combined = MeshBooleans3D::combine(first, second, options, boolean);
    return combined.positions.empty() ? nullptr : std::make_shared<MeshData3D>(std::move(combined));
}

int MeshBooleans3DBinding::combine(lua_State* L) {
    const MeshData3D& first = lua::Userdata::check<MeshData3D>(L, 1);
    const MeshData3D& second = lua::Userdata::check<MeshData3D>(L, 2);
    Procedural3DBinding::pushMesh(L, run(first, second, readOptions(L, 3, {}), findBoolean(L)));
    return 1;
}

int MeshBooleans3DBinding::combineAsync(lua_State* L) {
    Work work{.first = lua::Userdata::check<MeshData3D>(L, 1), .second = lua::Userdata::check<MeshData3D>(L, 2), .options = readOptions(L, 3, lua::Promise::kTieOptions), .boolean = findBoolean(L)};
    return lua::AsyncJob::run(L, 3, "procedural3d.combineAsync", [work = std::move(work)] { return run(work.first, work.second, work.options, work.boolean); }, &Procedural3DBinding::pushMesh);
}

void MeshBooleans3DBinding::addFunctions(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"combine", &lua::Binding::native<&combine>},
        {"combineAsync", &lua::Binding::native<&combineAsync>},
        {nullptr, nullptr},
    });
    luaL_setfuncs(L, functions.data(), 0);
}

} // namespace haylen::lua::procedural3d
