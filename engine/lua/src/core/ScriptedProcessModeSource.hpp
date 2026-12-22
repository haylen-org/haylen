#pragma once

#include <functional>

#include "haylen/core/ProcessMode.hpp"
#include "haylen/core/ProcessModeSourceClient.hpp"
#include "haylen/core/ProcessModeSourceProvider.hpp"

struct lua_State;

namespace haylen::lua::core {

// The mode of an owner of scripts, such as a scene, that a timer or a tween of the mode `inherit` follows through `haylen.core.ProcessModeSource`.
class ScriptedProcessModeSource final : public haylen::core::ProcessModeSourceProvider {
  public:
    // Lends the source of the mode of the owner at index, which the receiver releases once, or returns an empty client for an index of 0 or a mode other than `inherit`.
    [[nodiscard]] static haylen::core::ProcessModeSourceClient lend(lua_State* L, int owner, haylen::core::ProcessMode mode);

    [[nodiscard]] haylen::core::ProcessMode getProcessMode() noexcept override;
    void release() noexcept override;

  private:
    explicit ScriptedProcessModeSource(std::function<haylen::core::ProcessMode()> value) noexcept;

    std::function<haylen::core::ProcessMode()> follow;
};

} // namespace haylen::lua::core
