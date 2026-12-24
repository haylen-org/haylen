#include "core/StagesBinding.hpp"

#include <lua.hpp>

#include <array>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/ScriptedStageHook.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/StageHooksClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "haylen/lua/Stack.hpp"
#include "modules/StagesModule.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::core {

// Adds the function `fn` to a stage with `add(stage, fn, {before, after, owner})` and returns its `Connection`. The hooks of scripts belong to the plugin `haylen.lua`, so `before` and `after` name the plugins whose hooks run after and before the function.
int StagesBinding::add(lua_State* L) {
    const std::string stage(Stack::read<std::string_view>(L, 1));
    luaL_checktype(L, 2, LUA_TFUNCTION);
    const std::optional<Options> fields = Options::find(L, 3, {kAddFields});
    std::vector<std::string> before;
    std::vector<std::string> after;
    if (fields) {
        fields->read("before", before);
        fields->read("after", after);
    }

    Owners::Listener listener = Owners::readOwner(L, fields);
    listener.function = std::make_shared<Owners::Function>(L, 2, listener.owner);
    haylen::core::Connection connection = addHook(L, stage, {.plugin = kPlugin, .before = before, .after = after}, listener.function);
    Owners::pushConnection(L, listener, std::move(connection));
    return 1;
}

haylen::core::Connection StagesBinding::addHook(lua_State* L, std::string_view stage, const Order& order, std::shared_ptr<Owners::Function> function) {
    std::vector<HaylenString> beforeIds;
    for (const std::string& id : order.before) {
        beforeIds.push_back(haylen::core::ContractValues::toC(id));
    }

    std::vector<HaylenString> afterIds;
    for (const std::string& id : order.after) {
        afterIds.push_back(haylen::core::ContractValues::toC(id));
    }

    haylen::core::Engine& engine = Runtime::getEngine(L);
    const haylen::core::StageHooksClient hooks(engine.findObject(haylen::core::Names::intern(haylen::core::StageHooksClient::kName)));
    const std::shared_ptr<ScriptedStageHook> hook = std::make_shared<ScriptedStageHook>(L, std::move(function), hooks);
    const haylen::core::StageHooksClient::Placement placement{.plugin = order.plugin, .before = beforeIds, .after = afterIds, .next = nullptr};
    ScriptPlugin& scripts = engine.getService<ScriptPlugin>();
    hook->attach(hooks.add(stage, placement, hook->getClient(), scripts.getScripts()));
    scripts.getModule<modules::StagesModule>().add(hook);
    return haylen::core::Connection(hook);
}

int StagesBinding::open(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"add", &Binding::native<&add>},
        {nullptr, nullptr},
    });
    Binding::newModule(L, functions.data());
    return 1;
}

void StagesBinding::install(lua_State* L) {
    Binding::preload(L, "haylen.stages", &lua::Binding::native<&open>);
}

} // namespace haylen::lua::core
