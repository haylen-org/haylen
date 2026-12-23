#pragma once

#include <lua.hpp>

#include <cstddef>

#include "haylen/core/Variant.hpp"
#include "haylen/net/StateReplicator.hpp"
#include "haylen/net/StateSchema.hpp"
#include "net/StateTables.hpp"

namespace haylen::lua::net {

// A table of a script that holds the fields of an object of a state replicator under their names, which C++ reads and writes raw, so no Lua runs for each object of a step.
class ScriptedStateSubject final : public haylen::net::StateReplicator::Subject {
  public:
    // Keeps the table at the index, which holds the fields of the type.
    ScriptedStateSubject(StateTables& owner, const haylen::net::StateSchema::Type& definition, int index) : tables(owner), type(definition), key(owner.add(index)) {}
    ~ScriptedStateSubject() override {
        tables.release(key);
    }
    ScriptedStateSubject(const ScriptedStateSubject&) = delete;
    ScriptedStateSubject& operator=(const ScriptedStateSubject&) = delete;
    ScriptedStateSubject(ScriptedStateSubject&&) = delete;
    ScriptedStateSubject& operator=(ScriptedStateSubject&&) = delete;

    [[nodiscard]] haylen::core::Variant read(std::size_t field) override;
    void write(std::size_t field, const haylen::core::Variant& value) override;

    // Reads the Lua value at the index as a value of the field.
    [[nodiscard]] static haylen::core::Variant readValue(lua_State* L, int index, const haylen::net::StateSchema::Field& field);

  private:
    StateTables& tables;
    const haylen::net::StateSchema::Type& type;
    lua_Integer key;
};

} // namespace haylen::lua::net
