#include "modules/UiModule.hpp"

#include <limits>
#include <memory>

#include "haylen/core/Engine.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/modules/AssetsModule.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/Ui.hpp"
#include "ui/UiBinding.hpp"

namespace haylen::lua::modules {

// The handlers run on the main thread of the state, since the coroutine that installed them may be gone by the time an event arrives.
void UiModule::install(haylen::core::Engine& engine, lua_State* L) {
    lua::ui::UiBinding::install(L);

    // A theme that a script loads as an asset reaches it as its name, which `ui.setTheme` takes.
    // clang-format off
    AssetsModule& assets = engine.getService<ScriptPlugin>().getModule<AssetsModule>();
    assets.addPusher<std::shared_ptr<const haylen::ui::Theme>>("theme", [](lua_State* state, const std::shared_ptr<const haylen::ui::Theme>& theme) {
        lua::Stack::push(state, theme->getName());
    });
    // clang-format on

    haylen::ui::Ui& plugin = engine.getService<haylen::ui::Ui>();
    handlers = haylen::core::ScopedConnection(plugin.events.connect([L](haylen::ui::Gui& gui, const haylen::ui::NodeEvent& event) { lua::ui::UiBinding::deliverEvent(L, gui, event); }, {.priority = std::numeric_limits<int>::min()}));
    unmounted = haylen::core::ScopedConnection(plugin.guiUnmounted.connect([L](const haylen::ui::Gui& gui) { lua::ui::UiBinding::forgetGui(L, gui); }));
}

} // namespace haylen::lua::modules
