#include "3d/graphics/ModelExport3DBinding.hpp"

#include <lua.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <variant>

#include "3d/nodes/Nodes3DBinding.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/lua/Cancellation.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/lua/ValueCheck.hpp"
#include "haylen/storage/UserStorage.hpp"
#include "nodes/NodeBinding.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::ModelExport3D;
using haylen::nodes3d::Node3D;

int ModelExport3DBinding::encodeAsync(lua_State* L) {
    const std::vector<Node3D> nodes = readNodes(L, 1);
    const ModelExport3D options = readOptions(L, 2);
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const lua::Promise promise(engine);
    const auto cancellation = std::make_shared<haylen::core::LifetimeSource>();
    // clang-format off
    engine.getService<haylen::graphics3d::Graphics3DPlugin>().encodeModel(engine, nodes, options, [promise](std::optional<std::vector<std::uint8_t>> file, const std::string& error) {
        if (!file) {
            promise.reject(error);
            return;
        }

        const auto bytes = std::make_shared<std::vector<std::uint8_t>>(std::move(*file));
        promise.resolveWith([bytes](lua_State* state) { lua_pushlstring(state, reinterpret_cast<const char*>(bytes->data()), bytes->size()); });
    }, cancellation->getLifetime());
    // clang-format on
    promise.tie(L, 2, "graphics3d.encodeModelAsync", [cancellation] { cancellation->end(); });
    promise.push(L);
    return 1;
}

int ModelExport3DBinding::writeAsync(lua_State* L) {
    const std::vector<Node3D> nodes = readNodes(L, 1);
    std::string path = lua::Stack::read<std::string>(L, 2);
    const ModelExport3D options = readOptions(L, 3);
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
    engine.getService<haylen::graphics3d::Graphics3DPlugin>().encodeModel(engine, nodes, options, [&files = engine.getStorage(), path = std::move(path), promise, finish, lifetime](std::optional<std::vector<std::uint8_t>> file, const std::string& error) {
        if (!file) {
            promise.reject(error);
            return;
        }

        static_cast<void>(files.writeAsync(path, std::move(*file), finish, lifetime));
    }, lifetime);
    // clang-format on
    promise.tie(L, 3, "graphics3d.writeModelAsync", [cancellation] { cancellation->end(); });
    promise.push(L);
    return 1;
}

std::vector<Node3D> ModelExport3DBinding::readNodes(lua_State* L, int index) {
    std::vector<Node3D> nodes;
    if (lua_istable(L, index)) {
        const auto count = static_cast<std::size_t>(lua_rawlen(L, index));
        nodes.reserve(count);
        for (std::size_t item = 1; item <= count; ++item) {
            lua_rawgeti(L, index, static_cast<lua_Integer>(item));
            nodes.push_back(lua::ValueCheck::inItem(item, [L]() -> const Node3D& { return lua::Userdata::check<Node3D>(L, -1); }));
            lua_pop(L, 1);
        }
    } else {
        nodes.push_back(lua::Userdata::check<Node3D>(L, index));
    }

    for (const Node3D& node : nodes) {
        if (node.isValid()) {
            lua::nodes::NodeBinding::storeData(L, node);
        }
    }

    return nodes;
}

ModelExport3D ModelExport3DBinding::readOptions(lua_State* L, int index) {
    ModelExport3D options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, index, {kFields, lua::Promise::kTieOptions})) {
        fields->read("images", options.images);
        fields->read("quality", options.quality);
        fields->read("animations", options.animations);
        fields->read("quantize", options.quantize);
        fields->read("compress", options.compress);
        lua::Cancellation::check(L, index);
    }

    return options;
}

} // namespace haylen::lua::graphics3d
