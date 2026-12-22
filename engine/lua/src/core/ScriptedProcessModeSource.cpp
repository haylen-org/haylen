#include "core/ScriptedProcessModeSource.hpp"

#include <utility>

#include "core/ScriptedScene.hpp"

namespace haylen::lua::core {

ScriptedProcessModeSource::ScriptedProcessModeSource(std::function<haylen::core::ProcessMode()> value) noexcept : follow(std::move(value)) {}

// The receiver owns the lent object from here on and ends it with `release`.
haylen::core::ProcessModeSourceClient ScriptedProcessModeSource::lend(lua_State* L, int owner, haylen::core::ProcessMode mode) {
    if (owner == 0 || mode != haylen::core::ProcessMode::Inherit) {
        return {};
    }

    auto* lent = new ScriptedProcessModeSource(ScriptedScene::followOwnerMode(L, owner));
    return lent->getClient();
}

haylen::core::ProcessMode ScriptedProcessModeSource::getProcessMode() noexcept {
    return follow();
}

void ScriptedProcessModeSource::release() noexcept {
    delete this;
}

} // namespace haylen::lua::core
