#include "core/StagesBinding.hpp"

#include <lua.hpp>

#include <memory>
#include <optional>
#include <string>
#include <string_view>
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

    std::vector<HaylenString> beforeIds;
    for (const std::string& id : before) {
        beforeIds.push_back(haylen::core::ContractValues::toC(id));
    }

    std::vector<HaylenString> afterIds;
    for (const std::string& id : after) {
        afterIds.push_back(haylen::core::ContractValues::toC(id));
    }

    haylen::core::Engine& engine = Runtime::getEngine(L);
    const haylen::core::StageHooksClient hooks(engine.findObject(haylen::core::Names::intern(haylen::core::StageHooksClient::kName)));
    const std::shared_ptr<ScriptedStageHook> hook = std::make_shared<ScriptedStageHook>(L, listener.function, hooks);
    const haylen::core::StageHooksClient::Placement placement{.plugin = kPlugin, .before = beforeIds, .after = afterIds, .next = nullptr};
    hook->attach(hooks.add(stage, placement, hook->getClient(), 0));
    engine.getService<ScriptPlugin>().getModule<modules::StagesModule>().add(hook);
    Owners::pushConnection(L, listener, haylen::core::Connection(hook));
    return 1;
}

int StagesBinding::open(lua_State* L) {
    const luaL_Reg functions[] = {
        {"add", &Binding::native<&add>},
        {nullptr, nullptr},
    };
    Binding::newModule(L, functions);
    return 1;
}

void StagesBinding::install(lua_State* L) {
    Binding::preload(L, "haylen.stages", &open);
}

} // namespace haylen::lua::core
