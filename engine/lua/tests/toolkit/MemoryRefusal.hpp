#pragma once

#include <lua.hpp>

#include <cstddef>

namespace haylen::lua {

// The allocator of a state for as long as it lives, which refuses every growth from a call of `begin` until `end`, as a device without memory does.
class MemoryRefusal final {
  public:
    explicit MemoryRefusal(lua_State* L) : state(L), allocator(lua_getallocf(L, &data)) {
        lua_setallocf(state, &allocate, this);
    }
    ~MemoryRefusal() {
        lua_setallocf(state, allocator, data);
    }

    MemoryRefusal(const MemoryRefusal&) = delete;
    MemoryRefusal& operator=(const MemoryRefusal&) = delete;

    static void begin(lua_State* L) {
        void* refusal = nullptr;
        lua_getallocf(L, &refusal);
        auto& self = *static_cast<MemoryRefusal*>(refusal);
        self.refusing = true;
        self.refused = 0;
    }

    // Returns how many growths the state asked for in vain since the last `begin`.
    std::size_t end() noexcept {
        refusing = false;
        return refused;
    }

  private:
    // Lua passes the kind of a new object in place of its old size.
    static void* allocate(void* refusal, void* block, std::size_t oldSize, std::size_t newSize) {
        auto& self = *static_cast<MemoryRefusal*>(refusal);
        const bool grows = newSize > (block != nullptr ? oldSize : 0);
        if (self.refusing && grows) {
            ++self.refused;
            return nullptr;
        }

        return self.allocator(self.data, block, oldSize, newSize);
    }

    lua_State* state;
    void* data = nullptr;
    lua_Alloc allocator;
    bool refusing = false;
    std::size_t refused = 0;
};

} // namespace haylen::lua
