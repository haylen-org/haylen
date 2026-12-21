#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/lua/Reference.hpp"
#include "runtime/Owners.hpp"

namespace haylen::core {
class MessagePackWriter;
}

namespace haylen::lua::net {

// The extensions of MessagePack that the app adds with `net.addMessagePackExtension`, each a type from -128 to 127 with a function that decodes the bytes of the type into a value, a function that encodes the values of a metatable into bytes, or both. An extension ends with its connection or its owner, and the module of the network lets go of every extension when the app stops, while the Lua state is still open.
class MessagePackExtensions final {
  public:
    // The functions of an extension, either of which may be empty, and the index of the metatable of the values it encodes, which is 0 without an encoder.
    struct Functions {
        std::shared_ptr<const lua::Owners::Function> decode;
        std::shared_ptr<const lua::Owners::Function> encode;
        int metatable = 0;
    };

    MessagePackExtensions() = default;
    ~MessagePackExtensions();

    MessagePackExtensions(const MessagePackExtensions&) = delete;
    MessagePackExtensions& operator=(const MessagePackExtensions&) = delete;

    // Throws `std::invalid_argument` when another extension already decodes the type or encodes the metatable.
    [[nodiscard]] haylen::core::Connection add(lua_State* L, std::int8_t type, Functions functions);

    // Pushes the value that the extension of the type decodes from the bytes and returns `true`, or pushes nothing and returns `false` when no extension decodes the type.
    [[nodiscard]] bool pushDecoded(lua_State* L, std::int8_t type, std::span<const std::byte> bytes) const;

    // Writes the value at index as the extension that encodes the values of its metatable and returns `true`, or writes nothing and returns `false` when no extension encodes it.
    [[nodiscard]] bool write(lua_State* L, int index, haylen::core::MessagePackWriter& writer) const;

    void clear() noexcept;

  private:
    class Extension final : public haylen::core::Connection::Link {
      public:
        Extension(lua_State* L, std::int8_t value, Functions functions);

        void disconnect() override;
        [[nodiscard]] bool isConnected() const noexcept override {
            return connected;
        }
        void setBlocked(bool value) override {
            blocked = value;
        }
        [[nodiscard]] bool isBlocked() const noexcept override {
            return blocked;
        }

        [[nodiscard]] bool isActive() const noexcept {
            return connected && !blocked;
        }

        std::int8_t type = 0;
        std::shared_ptr<const lua::Owners::Function> decode;
        std::shared_ptr<const lua::Owners::Function> encode;
        lua::Reference metatable;

      private:
        bool connected = true;
        bool blocked = false;
    };

    [[nodiscard]] const Extension* findDecoder(std::int8_t type) const noexcept;
    [[nodiscard]] const Extension* findEncoder(lua_State* L, int metatable) const;

    std::vector<std::shared_ptr<Extension>> extensions;
};

} // namespace haylen::lua::net
