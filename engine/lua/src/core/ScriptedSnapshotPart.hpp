#pragma once

#include <lua.hpp>

#include <cstdint>
#include <string>
#include <string_view>

#include "haylen/core/SnapshotPartProvider.hpp"
#include "haylen/lua/Reference.hpp"

namespace haylen::lua::core {

// A part of the snapshots that a script writes as a table with the methods `save(step)`, which keeps the state of the step and returns its hash as an integer, `restore(step)` and, for a part that keeps states to forget, `discard(before)`, such as a part that keeps the states of a physics world.
class ScriptedSnapshotPart final : public haylen::core::SnapshotPartProvider {
  public:
    // Raises a Lua error unless the table at the index has the methods `save` and `restore`.
    ScriptedSnapshotPart(lua_State* L, int table, std::string_view name);

    [[nodiscard]] std::uint64_t save(std::uint64_t step) override;
    void restore(std::uint64_t step) override;
    void discard(std::uint64_t before) noexcept override;

  private:
    // Pushes the method of the part with the part and the step after it, or nothing when the part has no such method.
    [[nodiscard]] bool pushCall(lua_State* L, const char* method, std::uint64_t step) const;

    lua::Reference table;
    std::string name;
};

} // namespace haylen::lua::core
