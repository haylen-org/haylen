#include "3d/graphics/SvgExport3DBinding.hpp"

#include <lua.hpp>

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "3d/graphics/Camera3DBinding.hpp"
#include "3d/graphics/RenderWorld3DBinding.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/lua/Cancellation.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/storage/UserStorage.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::Camera3D;
using haylen::graphics3d::Graphics3DPlugin;
using haylen::graphics3d::RenderWorld3D;
using haylen::graphics3d::SvgExport3D;

int SvgExport3DBinding::encodeAsync(lua_State* L) {
    const std::shared_ptr<RenderWorld3D>& world = lua::Userdata::checkShared<RenderWorld3D>(L, 1);
    const Camera3D& camera = lua::Userdata::check<Camera3D>(L, 2);
    const SvgExport3D options = readOptions(L, 3);
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const lua::Promise promise(engine);
    const auto cancellation = std::make_shared<haylen::core::LifetimeSource>();
    // clang-format off
    engine.getService<Graphics3DPlugin>().encodeSvg(engine, *world, camera, options, [promise](std::optional<std::string> image, const std::string& error) {
        if (!image) {
            promise.reject(error);
            return;
        }

        promise.resolve(std::move(*image));
    }, cancellation->getLifetime());
    // clang-format on
    promise.tie(L, 3, "graphics3d.encodeSvgAsync", [cancellation] { cancellation->end(); });
    promise.push(L);
    return 1;
}

int SvgExport3DBinding::writeAsync(lua_State* L) {
    const std::shared_ptr<RenderWorld3D>& world = lua::Userdata::checkShared<RenderWorld3D>(L, 1);
    const Camera3D& camera = lua::Userdata::check<Camera3D>(L, 2);
    std::string path = lua::Stack::read<std::string>(L, 3);
    const SvgExport3D options = readOptions(L, 4);
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const lua::Promise promise(engine);
    const auto cancellation = std::make_shared<haylen::core::LifetimeSource>();
    const haylen::core::Lifetime lifetime = cancellation->getLifetime();
    // clang-format off
    const auto finish = [promise](haylen::core::JobSystem::Result<std::monostate> result) {
        if (!result.isOk()) {
            promise.reject(std::move(result.error));
            return;
        }

        promise.resolve(true);
    };
    engine.getService<Graphics3DPlugin>().encodeSvg(engine, *world, camera, options, [&files = engine.getStorage(), path = std::move(path), promise, finish, lifetime](std::optional<std::string> image, const std::string& error) {
        if (!image) {
            promise.reject(error);
            return;
        }

        static_cast<void>(files.writeAsync(path, std::vector<std::uint8_t>(image->begin(), image->end()), finish, lifetime));
    }, lifetime);
    // clang-format on
    promise.tie(L, 4, "graphics3d.writeSvgAsync", [cancellation] { cancellation->end(); });
    promise.push(L);
    return 1;
}

SvgExport3D SvgExport3DBinding::readOptions(lua_State* L, int index) {
    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kFields, lua::Promise::kTieOptions});
    SvgExport3D options;
    fields.read("width", options.width);
    fields.read("height", options.height);
    fields.read("background", options.background);
    fields.read("shading", options.shading);
    fields.read("edgeWidth", options.edgeWidth);
    fields.read("edgeColor", options.edgeColor);
    fields.read("edgeAngle", options.edgeAngle);
    lua::Cancellation::check(L, index);
    return options;
}

} // namespace haylen::lua::graphics3d
